"""领航 · strategic option policy, using only per-seat observations and legal queries."""
from collections import Counter
from math import dist, exp, cos, sin, pi
from Phoenix import Bot as Phoenix, Legacy, gap, hp, heading, nearest, between
from operations import Operations, can_damage, direction
from botkit import sites, data
import helm_net as net
import recon
import gridstrike
import helm_profile
from littoral import Expedition, sea_tile, approach_shore
from spearhead import Front
from survival import Reserve
from options8 import Allocation
from campaign import Campaign
from development import Development
from navigation import Navigator
from riposte import Riposte
from offensive import Offensive
from procurement import Procurement
from minescreen import MineScreen
from evasion import FireControl
from investment import Investment
from conversion import Conversion
from oreguard import OreGuard
from continuity8 import SUSTAIN, RELIEF
from consolidation import Consolidation, ECONOMY, AIR_WING
from strongpoint import Strongpoint, LAND

FLEET = ('Frigate', 'Cruiser', 'Carrier', 'Cutter', 'Sub')
FIXED = ('Mariner','Interceptor','Bomber','Seeker')
TOWERS = ('Bastion','Citadel','Turret','Sam','House','Wall')
FREE = dict(MCV=1, Rifle=4, Rocket=2, Scout=1, Tank=1)
BASELINE = dict(march=8, engineer=2, guard=5, raid=2, rearguard=0, counter=2, escort_yard=0,
                patience=0, armor=2, tower=1, works=1, lookout=3, cover_seconds=45, pressure=1,
                policy=1, sentries=1, reserve=250, opening=2, quarters=2, memory=7, jump=0,
                offset=0, flank=1, eco=85, surge=1, mobility=1, cover_for=10)

def fade(age, life):
    return exp(-max(0,age)/life)

class Fieldbook(Operations):
    """Occupied civic buildings are listed separately from the production roster."""
    def prepare(self,s):
        super().prepare(s)
        self.enemies=self.enemies | {x['kind']:x for x in data('constants')['objectives']}

class Intel(Phoenix):
    def __init__(self, model='shipped', fixed=-1, proactive=True, adapt=True, focus=-1, guide=None, tactics=True, **overrides):
        super().__init__(**(BASELINE | overrides))
        self.ops=Fieldbook()
        self.model = model
        self.tactics=tactics
        self.supply_awards=set()
        self.station_service={}
        self.field_posts=set()
        self.last_house=-1000.
        self.guide=guide
        self.proactive=proactive
        self.adapt=adapt
        self.focus=focus
        self.intent=-1
        self.last_intel=[-999.]*4
        self.reported={}
        self.reading=Counter()
        self.last_denied=False
        self.last_aa=-1000.
        self.last_raid_order=-1000.
        self.last_reform=-1000.
        self.air_lost=-1000.
        self.air_units=set()
        self.scatter={}
        self.hold_fire_until=-1000.
        self.aa_trend=[]
        self.last_mobile_alert=-1000.
        self.mine_assault=None
        self.limited_signal=False
        self.intel_routes={}
        self.last_aa_report=-1000.
        self.reinforce_until=0.
        self.last_pivot=-1000.
        self.evidence_since=-1000.
        self.last_trend=[]
        self.checked={}
        self.discoveries=0
        self.valuable_intel=0
        self.notices=[]
        self.vision_time=0.
        self.industry_dark=0.
        self.last_ping=-1000.
        self.last_broadcast=-1000.
        self.last_alert=-1000.
        self.active_plan=''
        self.lookout_count=0
        self.improvements=0
        self.recon_legs=0
        self.dry_eyes=0.
        self.intel_debt=0.
        self.saved_mission=-1
        self.pursuit_goal=None
        self.commanded={}
        self.next_mission=0.
        self.reserve_tech=0.
        self.last_muster=-1000.
        self.expedition_ends=0.
        self.column={}
        self.breach_at=None
        self.fixed = fixed
        self.roster_seen = {}
        self.first_contact = {}
        self.contact_book = Counter()
        self.spend_lower = 0
        self.revenue = 0.
        self.surveyed = {}
        self.last_collect = 0.
        self.danger_log = -1000.
        self.yard_signal = -1000.
        self.air_signal = -1000.
        self.sea_signal = -1000.
        self.damage_log = {}
        self.shock = 0.
        self.own_values = {}
        self.posture = -1
        self.next_choice = -1.
        self.last_choice = -100.
        self.alarm = 0
        self.last_ground = -1000.
        self.preferred = None
        self.last_mobile = -1000.
        self.memory_rich = False
        self.saved_sea = False
        self.last_evidence = -1000.
        self.last_recon = -1000.
        self.intel_due = True
        self.reasons = []
        self.stance_since = 0.
        self.saved_spend = 0
        self.known_free = set()
        self.locating=False
        self.last_fix=-1000.
        self.search_from=None
        self.search_started=-1000.
        self.own_ids = set()

    def intel_log(self, event, *args):
        if len(self.notices)<750:
            self.notices.append([self.now,event,*args])

    def explain(self, event, *args):
        if len(self.reasons) < 260:
            self.reasons.append([self.now,event,*args])

    def observe_contacts(self,s):
        # Preserve short contacts. A reoccupied building can change sides
        # multiple times without becoming a new purchase.
        if self.watchpost>=2:self.movement_sample(s)
        for u in s['own']:
            uid=u['id']
            self.own_ids.add(uid)
            self.roster_seen.pop(uid,None)
            if u['kind']=='Station':self.supply_awards.add(uid)
        for v in s['neutral']:
            uid=v['id']
            self.roster_seen.pop(uid,None)
            if v['kind']=='Station' and not v.get('first_claim_available',False):
                self.supply_awards.add(uid)
        for v in s['enemy']:
            uid=v['id']
            k=v['kind']
            self.roster_seen[uid]=(k, v['at'], s['seconds'], hp(v), bool(v.get('sea')))
            if k=='Station':
                self.station_service[uid]=v['service']
                if uid not in self.supply_awards and v['service']=='supply':
                    self.revenue+=data('constants')['supply_first_capture']
                    self.supply_awards.add(uid)
            if k=='House' and v.get('fort'):self.field_posts.add(uid)

    def act(self,s):
        if not s.get('blitz'):self.observe_contacts(s)
        return super().act(s)

    def observe_opening(self,s,commands):
        """Replay warm start consumes the same observations as normal play.
        No snapshots, opponent name, future data or previous policy parameters."""
        self.ops.update(s)
        self.s=s
        self.now=s['seconds']
        self.home=self.ops.base
        self.enemy=s['enemy_home']
        self.own=s['own']
        self.live=[u for u in self.own if u['ready'] and not u.get('aboard')]
        self.mines=s['mines']
        self.maritime=False
        self.past={u['id']:u['hp'] for u in self.own}
        self.observe_contacts(s)
        for v in s['enemy']:
            uid=v['id']
            self.memory[uid]=(v['kind'],v['at'],self.now)
            self.sightings[uid]=(v['kind'],v['at'],self.now,self.sightings.get(uid,(None,v['at']))[1])
        self.recruited.update(a['kind'] for a in commands if a['cmd']=='train')
        self.settle_workers()
        self.assess()
        recon.update(self)
        self._last_plan=self.now

    def assess(self):
        """Budget estimate. The same ID is never billed twice on pack/restore.
        Financial estimates and confidence are deliberately kept separate.
        """
        now = self.now
        self.span = dist(self.s['home'], self.enemy)
        recent = self.roster_seen
        enemy = self.ops.enemies
        dt = max(0, now-self.last_collect)
        self.last_collect = now
        self.own_ids.update(u['id'] for u in self.own)
        ground=ships=planes=fort=mobile=moved=0.
        fresh_mine=stream=0.
        bank=self.s.get('starting_cash',4000)
        top_seen=-1000.
        for uid,(k,p,t,h,sea) in list(recent.items()):
            if k not in enemy:continue
            unit=enemy[k]
            key='MCV' if k=='Base' else k
            age=now-t
            if uid not in self.first_contact:
                self.first_contact[uid]=t
                if uid not in self.own_ids:
                    self.contact_book[key]+=1
                    if self.contact_book[key] > FREE.get(key,0) and key!='Hauler':
                        self.spend_lower+=enemy[key]['cost']
            if k=='Shipyard':self.yard_signal=max(t,self.yard_signal)
            elif k in FLEET:self.sea_signal=max(t,self.sea_signal)
            if k=='Airfield' or unit['air']:self.air_signal=max(t,self.air_signal)
            if k=='MCV':
                self.last_mobile=max(t,self.last_mobile)
                mobile=max(mobile,fade(age,34))
            if k in ('Base','MCV','Shipyard','Refinery','Factory','Airfield'):
                top_seen=max(top_seen,t)
                if dist(p,self.enemy)>self.span*.18:
                    moved=max(moved,fade(age,85))
            if k=='Refinery' and uid in self.ops.sites:
                stream+=25*fade(age,175)
                fresh_mine=max(fresh_mine,fade(age,95))
            if k=='Station' and self.station_service.get(uid)=='supply':
                facts=data('constants')
                stream+=facts['station_income']/facts['station_period']*fade(age,90)
            if k in TOWERS and (uid in self.ops.sites or age<24):
                fort+=max(350,unit['cost'])*fade(age,75)*h
            if not unit['military'] or not unit['weapon']['base_damage']:continue
            if age>180:
                del recent[uid]
                continue
            weighted = unit['cost']*fade(age,40)*(.35+.65*h)
            if unit['class']=='ship':ships+=weighted
            elif unit['air']:planes+=weighted
            elif unit['class']!='building':ground+=weighted
        for m in self.mines:
            if any(dist(u['at'],m['pad'])<=11 for u in self.live):
                self.surveyed[m['mine']]=now
        unknown = [min(1,(now-self.surveyed.get(m['mine'],-150))/82) for m in self.mines
                   if dist(m['pad'],self.enemy)<self.span*.82]
        dark=sum(unknown)/max(1,len(unknown))
        paid=max(0,self.contact_book['Hauler']-max(1,self.contact_book['Refinery']))
        spent=self.spend_lower+paid*enemy['Hauler']['cost']
        # A dark starting mine carries a prior. Old sightings decay, costs from
        # fresh sightings constrain the total even when earlier income was unknown.
        prior=0 if now<14 else (13+8*dark)*(1-fresh_mine)
        if now>125 and dark>.55 and spent>bank*.58:prior+=6*dark
        income=stream+prior
        self.revenue=max(0,self.revenue+income*dt,spent-bank)
        stale=min(180,now-max(0,top_seen))
        reserve=max(0,bank+self.revenue-spent)
        self.estimate=dict(spent=spent,earned=self.revenue,stream=income,bank=reserve,
            ground=ground,ships=ships,planes=planes,fort=fort,mobile=mobile,moved=moved,
            dark=dark,stale=stale)
        self.fleet_risk=max(fade(now-self.sea_signal,105),.71*fade(now-self.yard_signal,135),
                            min(1,ships/1500), .46 if self.maritime else 0.)
        self.air_risk=max(.52*fade(now-self.air_signal,85),min(1,planes/950))
        if self.fleet_risk>.58 and not self.saved_sea:
            self.explain('navy',round(self.fleet_risk,2),round(reserve))
            self.saved_sea=True
        if self.fleet_risk<.26:self.saved_sea=False
        self.intel_due= bool((stale>25 or dark>.64) and (reserve>900 or moved>.2 or now<140))

    def read_front(self):
        super().read_front()
        self.settle_workers()
        self.assess()
        recon.update(self)
        elapsed=self.now-self._last_plan
        if self.s['enemy']: self.vision_time+=elapsed
        if self.now>35 and self.darkness[0]>33:self.industry_dark+=elapsed
        if self.darkness[0]<2 or self.darkness[1]<2:self.dry_eyes=0.
        else:self.dry_eyes+=elapsed
        self.intel_debt=max(self.intel_debt,self.dry_eyes)
        for uid,(pt,until) in list(self.routes.items()):
            worker=next((u for u in self.live if u['id']==uid),None)
            close=worker and dist(worker['at'],pt)<11
            if close:
                self.checked[round(pt[0]/7),round(pt[1]/7)]=self.now
                self.intel_log('arrived',uid,[round(z) for z in pt])
            if close or not worker or self.now>=until:self.routes.pop(uid)
        stats=self.ops.stats
        self.garrisoned=sum(len(u.get('passengers',())) for u in self.live if u['kind']=='House')
        self.wound=sum(max(0,self.damage[u['id']]) for u in self.core)
        current={u['id']: stats[u['kind']]['cost'] or 2400 for u in self.own
                 if u['kind'] in stats and u['kind'] not in ('Station','Wall','House')}
        self.shock=self.shock*fade(self.now-getattr(self,'_last_plan',self.now-.5),24)+sum(
            v for i,v in self.own_values.items() if i not in current)
        self._last_plan=self.now
        self.own_values=current
        self.local_force=0.
        self.mine_risk=0.
        relevant=[]
        for e,u,d in self.hotspots:
            k=e['kind']
            e_stat=self.ops.enemies[k]
            reach=e_stat['weapon']['range']
            if k in ('Lander','Lift'):continue
            if k=='Hauler' and not e.get('crush'):continue
            if u['kind'] in ('Hauler','Refinery'):
                self.mine_risk=max(self.mine_risk,min(1.,max(0.,(29-d)/18)))
            if k in FLEET:
                if d>reach+3:continue
                # Naval contact opens a separate response budget.
                self.local_force+=e_stat['cost']*hp(e)
                if not any(x['kind']=='Gunship' for x in self.army):continue
            elif e_stat['air']:
                if d>22:continue
                self.local_force+=e_stat['cost']*hp(e)
            else:
                if d>24 and k not in ('Engineer','MCV','Tank'):continue
                self.local_force+=(1500 if k=='MCV' else e_stat['cost'])*hp(e)
            relevant.append((e,u,d))
        self.hotspots=relevant
        if relevant:
            e,u,d=relevant[0]
            self.danger=e['at']
            self.protect=u['at']
            self.last_ground=self.now
        self.hold=self.now-self.last_ground<self.cfg['memory']
        self.crisis=bool(relevant and relevant[0][2]<19)
        self.scare=self.crisis and (self.local_force>=1350 or len(relevant)>=3 or
                                     any(e['kind'] in ('MCV','Engineer') for e,_,_ in relevant))
        if self.missile_alarm():
            self.danger_log=self.now
        alert=(1*int(self.scare) | 2*int(self.down) | 4*int(self.fleet_risk>.58)
               | 8*int(self.air_risk>.65) | 16*int(self.shock>2200))
        if self.now>=self.next_choice or (alert & ~self.alarm and self.now-self.last_choice>=7):
            self.pick_plan()
            self.alarm=alert
        self.map_orders()
        self.plan_counter()
        recon.verify_presence(self)
        self.read_capacity()
        self.incursion_watch()
        self.check_seals()
        if self.sentry:self.read_outpost()
        self.allocate()
        self.finance()
        self.industrial_cycle()
        self.review_investment()
        self.maritime_policy()
        if self.safety&(ECONOMY|AIR_WING):self.after_contact()
        if self.fencing:self.prepare_rail()
        self.navigate()
        if self.grid_policy:self.identify_grid()

    def identify_grid(self):
        previous=self.grid_focus
        self.grid_focus=gridstrike.opportunity(self,self.grid_policy)
        if self.grid_focus and (not previous or self.grid_focus[0]!=previous[0]):
            self.explain('grid-window',*self.grid_focus)

    def danger_score(self,u,e):
        value=super().danger_score(u,e)
        if self.grid_focus and value>-90 and e['kind']=='Plant':
            value+=gridstrike.bonus(self,u,e)
        return value

    def missile_alarm(self):
        return (self.wound>60 or self.mine_risk>.6 or (self.local_force>1400 and self.scare))

    def rule(self):
        e=self.estimate
        if self.fleet_risk>.5 or self.remote or self.maritime:return 4
        if self.down or self.scare and self.local_force>len(self.cover)*390:return 1
        if self.now<52:return 0
        if self.intel_due and self.now>85 and not self.ops.sites:return 3
        if self.income<2 and self.now>110 and not self.hold:return 2
        if self.cash>=4500 or e['fort']>=1300:return 5
        return 4 if e['ground']>3500 and self.income>=2 else 0

    def pick_plan(self):
        x=net.encode(self)
        intent=(3 if self.pursuing else 2 if self.fleet_risk>.52 else 1 if self.estimate['bank']>1800 and self.darkness[1]>28 else 0)
        if self.fixed in range(len(net.MACRO)):action=self.fixed
        elif self.model in ('off', None) or not self.tactics:action=self.rule()
        else:
            model=net.read_model(self.model)
            logits=net.forward(model,x)
            strength=model.get('prior',0.) if self.guide is None else self.guide
            prior=None
            if strength:
                # Residual policy. The same prior is saved alongside the old
                # log probability and applied in the offline loss.
                prior=(self.rule(),intent,float(strength))
                logits=net.with_prior(logits,*prior)
            if hasattr(self,'sample_policy'):
                action=self.sample_policy(x,logits,self.s,prior)
            else:
                action=max(range(len(logits)),key=logits.__getitem__)
            action,sail=divmod(action,len(net.SEA))
            self.sail_order=net.SEA[sail]
            action,intent=divmod(action,len(net.RECON))
        self.intent=self.focus if self.focus in range(len(net.RECON)) else intent
        if self.posture!=action:self.stance_since=self.now
        self.posture=action
        self.last_choice=self.now
        self.next_choice=self.now+(18 if self.now<90 else 26 if self.now<300 else 36)
        i=self.estimate
        self.explain('decision',net.MACRO[action]+'+'+net.RECON[self.intent]+'+'+self.sail_order,self.cash,int(i['spent']),int(i['bank']),
                     round(i['stale']),round(i['dark'],2),round(self.local_force))

    def plan_counter(self):
        self.response='neutral'
        active_air={u['id'] for u in self.own if u['kind'] in ('Gunship','Mariner','Bomber','Interceptor')}
        if self.air_units-active_air:self.air_lost=self.now
        self.air_units=active_air
        air_history=sum(self.reading[k] for k in ('Bomber','Gunship','Mariner','Seeker'))
        contact_air=sum(v['kind'] in ('Bomber','Gunship','Mariner','Seeker') for v in self.contacts)
        self.air_count=max(air_history,contact_air)
        self.limited_signal=self.air_count<1.48 and self.estimate['planes']<1620
        self.airbase_only=self.air_count<.22 and self.production['Airfield']>.35
        # Count committed and queued AA, using observed threat plus a small
        # allowance for unreported production. One contact is not three squadrons.
        self.aa_budget=(0 if self.air_risk<.28 else 1 if self.limited_signal else
                        min(10,1+int(self.air_count*1.14)+int(self.shock>1250)))
        if self.airbase_only and self.wealth['cash']<1450:self.aa_budget=0
        if self.limited_signal and self.now-self.last_aa<9 and not self.scare:
            self.aa_budget=min(1,self.aa_budget)
        if self.wealth['cash']>7200 and self.air_count>.5:self.aa_budget+=1
        if self.aa_budget and self.now-self.last_aa_report>28:
            self.intel_log('aa-cover',round(self.air_count,2),self.aa_budget,self.aa_committed())
            self.last_aa_report=self.now
        self.breakthrough=self.fort_line and self.adapt
        self.interdict=False
        if self.adapt:
            if self.confirmed_navy or self.estimate['ships']>=520:
                self.response='anti-ship'
                self.anti_ship=True
            elif self.air_risk>.52 or self.estimate['planes']>320:
                self.response='anti-air'
            elif self.enemy_static or self.airdenied:
                self.response='siege'
            elif self.enemy_armor>1200 or self.amphibious>.12:
                self.response='anti-armor'
            elif self.enemy_foot>850:self.response='anti-infantry'
            elif (self.readiness>.32 and self.darkness[0]<32 and not self.airdenied
                  and self.estimate['ground']>980 and not self.sea_dominant):
                self.response='air-raids'
            self.interdict=(self.production['Academy']>.32 or self.production['Lab']>.18 or
                            self.reading['Refinery']>1.42) and not self.scare
        # A shipyard by itself is a reason to track the coast and save for
        # flexible air. Only observed warships justify torpedo aircraft.
        self.submarine=self.reading['Sub']>.28
        self.surface=max(self.reading[k] for k in ('Cruiser','Frigate','Carrier','Cutter'))>.19
        self.naval_contact=self.surface or self.submarine
        self.light_fleet=(self.reading['Cruiser']<.2 and self.reading['Carrier']<.2 and
                           self.reading['Frigate']<1.33 and not self.submarine)
        if self.adapt and self.anti_ship and self.light_fleet and not self.remote and not self.maritime:
            self.sea_dominant=False
        if self.response!=self.active_plan:
            self.intel_log('answer',self.response,round(self.estimate['bank']),self.cash)
            self.active_plan=self.response
        if self.breakthrough and self.income and self.now>55 and not self.scare:
            self.do_expand=self.do_expand and (self.income<2 or self.cash>2600 or self.count['Academy'])

    def map_orders(self):
        # Options are persistent. Tactical overrides protect against unavoidable
        # threats, while deployments, budgets and attack timings remain selectable.
        i=self.posture
        self.cfg.update(march=(4,36,20,9,15,23)[i],guard=(3,8,5,3,4,6)[i],
            cover_seconds=(22,80,54,16,38,45)[i],engineer=(1,2,3,2,2,2)[i],eco=(135,105,40,87,82,74)[i],
            quarters=(1,2,2,1,1,2)[i],counter=2,works=int(i in (1,2,5)),
            tower=1+int(i==1),pressure=1,staging_distance=(14,7,9,17,10,8)[i],
            policy=(1,0,0,1,1,0)[i], memory=(5,12,6,6,7,7)[i], flank=int(i==3))
        if i in (0,3) and self.now>=self.cfg['march'] and not self.push:
            self.push=True
            self.march_time=self.now
        self.anti_ship=(self.estimate['ships']>400 or self.confirmed_navy)
        self.sea_dominant=(self.remote or self.maritime or self.anti_ship and
                           self.estimate['ground']<1700 and len(self.massed)<3)
        self.rich=self.cash>=4800 or self.stream>=70
        self.overseas=bool(self.ops.sites and all(self.ops.offshore(p) for k,p,t,sea in self.ops.sites.values()))
        self.hunted=bool(self.overseas or self.stranded or (self.ops.visited and self.estimate['ground']<360 and self.now>90))
        self.target_house=None
        if self.proactive and (self.hunted or self.production['Academy']>.25 or self.reading['Refinery']>1.3):
            options=[]
            for uid,(k,p,t,sea) in self.ops.sites.items():
                if k not in ('Refinery','Shipyard','Factory','Barracks','Plant','Academy','Airfield','Lab'):continue
                risk=sum(max(0,22-dist(p,q))*exp(-(self.now-seen)/25)
                         for e,q,seen,h,wet in self.roster_seen.values()
                         if e in ('Rifle','Scout','Tank','Turret','Bastion','Citadel','Gunship','House','Marksman'))
                if risk<12:options.append((risk+dist(p,self.hub)*.064+(0 if k=='Refinery' else 4),uid,p,k))
            if options:self.target_house=min(options)
        self.conserve=(self.scare or self.shock>2400) and self.posture!=0 and self.local_force>1300
        self.do_expand = self.income < (2 if self.now<125 else 3 if self.now<285 else 4) and (
            self.now>=self.cfg['eco'] or self.cash>=6700 or self.extension or
            self.big and self.now>=85 and self.income==1 and not self.hold) and not (self.scare and self.cash<3100)
        self.mobile_value=sum(self.ops.stats[u['kind']]['cost']*(.5+.5*hp(u)) for u in self.army
                              if u['kind'] not in ('Skyguard','Flak','Scout'))
        self.uncovered=(self.mobile_value<840 and not self.sea_dominant and not self.stranded
                        and self.now>48 and self.income and not self.overseas and not self.down)
        self.needs_hunter=self.overseas or self.stranded or self.dry_eyes>42 and self.now>120

class Logistics(Intel):
    def __init__(self, **opts):
        super().__init__(**opts)
        self._last_plan=0.
        self.fugitives={}
        self.deck={}
        self.no_site={}
        self.attempt_count={}
        self.last_site={}
        self.first_mine=None
        self.last_route=-1000.
        self.relocate_until=-1000.
        self.scuttle_until=-1000.
        self.last_liquidation=-1000.
        self.last_escort=-1000.
        self.cordon={}
        self.failed_at={}
        self.reserve_target=None
        self.expired={}
        self.raid_guard={}
        self.truck_pair={}
        self._workshop=-1000.
        self.offsite={}
        self.research_held=False
        self.return_orders={}
        self.rally_gate={}
        self.last_idle=-1000.

    def deploy(self):
        super().deploy()
        if self.packing or not self.bases:return
        for b in self.bases:
            # A verified lethal battery can override the relocation cooldown.
            # A light feint cannot force an immediate abandonment.
            if self.now-self.last_route<58 and not (
                    self.safety&16 and self.now-self.last_route>=3 and self.yard_at_risk(b)):continue
            c=b['at']
            incoming=[e for e in self.contacts if gap(e,b)<self.ops.enemies[e['kind']]['weapon']['range']+3]
            navy=any(e['kind'] in ('Cruiser','Carrier') for e in incoming)
            lost=hp(b)<.62 and self.wound>0 and self.shock>700
            displace=(self.reply=='withdraw' and not self.proc_alarm and hp(b)>.25 and
                      (self.local_force>1150 and (self.shock>530 or self.wound>10 or hp(b)<.72)
                       or self.down and self.cash>=1550 and not self.pending['Refinery'] or
                       self.scare and self.local_force>self.mobile_value+820 and len(incoming)>=2))
            escape=self.yard_at_risk(b)
            to_shore=self.leave_anchorage(b)
            urgent=(navy and not self.count['Mariner'] or lost and len(incoming)>=2 or displace or escape)
            starvation=(self.down and not self.refs and self.now>45 and
                        self.cash>=1850 and not self.pending['Refinery'] and not self.mine_hint and
                        not sites('Refinery',b['at'],radius=50,limit=1))
            if not urgent and not (starvation or to_shore or
                                    self.do_expand and self.count['Base']>1 and not self.hold):
                continue
            # One display of naval force, or a passing scout, is not an evacuation signal.
            emergency=urgent and (hp(b)<.76 or self.wound>35 or self.shock>450 or displace or escape)
            if self.income and not emergency and not to_shore and len(self.bases)<2:continue
            if b['queue'] and not emergency:continue
            if b.get('emp') or self.count['MCV'] or self.now<20:continue
            held={u.get('mine') for u in self.refs}
            pads=[m for m in self.mines if m['mine'] not in held and dist(m['pad'],c)>25 and
                  not any(dist(m['pad'],v[1])<26 and self.now-v[2]<80 for v in self.ops.sites.values())]
            if to_shore:pads=[m for m in pads if not m['sea']]
            if not pads:continue
            def score(m):
                p=m['pad']
                fog=min([dist(p,v[1]) for v in self.roster_seen.values() if self.now-v[2]<55]+[70])
                return .55*dist(p,c)-min(62,fog)-.26*dist(p,self.enemy)+18*m['sea']
            m=min(pads,key=score)
            pt=heading(m['pad'],c,12)
            if to_shore and not self.ops.on_land(pt):pt=heading(m['pad'],self.home,10)
            uid=b['id']
            if b['queue']:
                if any(q['progress']>=.90 for q in b['queue']) and hp(b)>.42:continue
                for idx in reversed(range(len(b['queue']))):self.order(b,'cancel',index=idx)
            self.order(b,'use')
            self.packing.add(uid)
            self.journey[uid]=(self.ops.bounds(pt),self.now+min(90,dist(pt,c)/3.8+22))
            self.bases=[u for u in self.bases if u['id']!=uid]
            self.extension=(m['mine'],self.now)
            self.last_expand=self.last_route=self.now
            if emergency:self.scuttle_until=self.now+22
            if displace:self.proc_alarm=True
            self.explain('evacuate' if emergency else 'move-yard',uid,m['mine'])
            break

    def evade_workers(self,s):
        # Handles both the 0.1 s interrupt path and the slower planning path.
        now=s['seconds']
        rigs=[v for v in s['enemy'] if v['kind']=='MCV' and not v.get('emp')]
        own={u['id']:u for u in s['own'] if u['ready']}
        for uid in list(self.fugitives):
            if uid not in own:self.fugitives.pop(uid)
        if not rigs and not self.fugitives:return []
        actions=[]
        for uid,u in own.items():
            if u['kind']!='Hauler' or u.get('emp') or u.get('anchored'):continue
            job=self.fugitives.get(uid)
            mine=job[0] if job else u.get('mine')
            if mine is None:continue
            pad=s['mines'][mine]['load']
            closest=nearest(rigs,u['at'])
            if closest and gap(closest,u)<13 and not u.get('sea'):
                if self.ore_secure(s,u,rigs):
                    self.fugitives.pop(uid,None)
                    continue
                if job and now-job[2]<.7:continue
                # Prefer open water or an allied firing line over the map edge.
                dest=[]
                dx,dz=direction(closest['at'],u['at'])
                for spin in (-1,1,0,-2,2):
                    a=spin*.77
                    p=self.ops.bounds([u['at'][0]+12*(dx*cos(a)-dz*sin(a)),u['at'][1]+12*(dz*cos(a)+dx*sin(a))])
                    d=min(dist(v['at'],p) for v in rigs)
                    cover=sum(1 for x in own.values() if x['kind'] in ('Tank','Rocket','Turret') and dist(x['at'],p)<12)
                    dest.append((d+min(5,cover*2)+4*(not self.ops.on_land(p))-.24*dist(p,pad),p))
                pt=max(dest,key=lambda pair:pair[0])[1]
                if not job:self.explain('dodge',uid,closest['id'],mine)
                self.fugitives[uid]=(mine,now+2.2,now)
                actions.append(dict(cmd='move',units=[uid],at=pt))
            elif job and now>=job[1] and not any(dist(pad,v['at'])<11 for v in rigs):
                if any(b['kind']=='Refinery' and b.get('mine')==mine and not b.get('worker') for b in own.values()):
                    actions.append(dict(cmd='mine',units=[uid],mine=mine))
                    self.explain('return-to-mine',uid,mine)
                del self.fugitives[uid]
        return actions

    def act(self,s):
        orders=super().act(s)
        if s.get('blitz'):return orders
        if self.fencing:orders=self.avoid_impossible_ram(s,orders)
        urgent=self.evade_workers(s)
        if urgent or self.fugitives:
            excluded=set(self.fugitives)|{x['units'][0] for x in urgent}
            result=[]
            for a in orders:
                if 'units' in a and any(uid in excluded for uid in a['units']):
                    ids=[i for i in a['units'] if i not in excluded]
                    if not ids:continue
                    a=dict(a,units=ids)
                result.append(a)
            return (urgent+result)[:64]
        return orders

    def aa_committed(self):
        return self.n('Skyguard')+self.n('Flak')+self.n('Interceptor')+self.n('Sam')

    def n(self,k):
        return self.count[k]+self.pending[k]

    def buy(self,u,k,keep=0):
        if u['id'] in self.sold:return False
        if self.adapt and k in ('Skyguard','Flak','Interceptor','Sam') and self.aa_committed()>=self.aa_budget:
            return False
        if k in ('Hauler','MCV') and self.pending[k]:return False
        ok=Legacy.buy(self,u,k,keep)
        if ok and k in ('Skyguard','Flak','Interceptor','Sam'):self.last_aa=self.now
        if ok and k not in ('Rifle','Plant','Barracks','Refinery','Hauler'):
            counters={'anti-ship':('Academy','Mariner','Airfield','Sub','Gunship'),
                      'anti-armor':('Rocket','Gunship','Siege','Tank','Sapper'),
                      'anti-infantry':('Rifle','Mortar','Gun','Marksman','Flak','Barrage'),
                      'anti-air':('Skyguard','Interceptor','Sam','Flak'),
                      'siege':('Academy','Lab','Gun','Mortar','Barrage','Bombard','Orbital'),
                      'air-raids':('Gunship','Bomber','Airfield')}
            flag=k in counters.get(self.response,())
            self.improvements+=int(flag)
            self.intel_log('spend',self.response,k,int(flag))
        return ok

    def direct_response(self,b,k):
        if not Legacy.buy(self,b,k):return False
        cost=self.ops.stats[k]['cost']
        self.purchases.append((self.now,cost))
        self.foot_paid+=cost
        return True

    def landing_screen(self,b,k):
        # Newly commissioned defenses need to reach the fire lane before
        # the last yard falls, even when a faraway refinery is still intact.
        if (not self.safety&32 or self.any_yard!=1 or self.s.get('blitz') or
            k not in ('Turret','Bastion','Citadel','Sam') or
            (hp(b)>.78 and self.now-self.last_route>34)):return []
        own=self.ops.stats[k]
        armor=self.ops.stats['Base']['armor']
        risks=[]
        for e in self.s['enemy']:
            if e.get('emp') or not can_damage(own,e,self.ops.enemies):continue
            what=self.ops.enemies[e['kind']]
            gun=what['weapon']
            d=gap(e,b)
            # Incoming bombers can enter and leave their drop range in
            # one planning interval. Cover the SAM's whole local envelope.
            if d>21 or d>max(gun['range']+6,own['weapon']['range'] if what['air'] else 0):continue
            rate=gun['vs'].get(armor,{}).get('direct',0)*gun['guns']/max(.2,gun['interval'])
            if rate>0:risks.append((rate,e['at']))
        if not risks or sum(v for v,p in risks)<35:return []
        return sorted(risks,reverse=True)

    def batch_sites(self,k,points):
        # Sites are queried against the current view. Two construction lanes
        # and a returning MCV can change it before this order is executed.
        # Reserve only our earlier orders. The other player's moves are unknown.
        pending=[]
        for cmd in self.orders:
            if cmd.get('cmd')=='place':
                pending.append((cmd['kind'],cmd['at']))
            elif cmd.get('cmd')=='use':
                rig=next((u for u in self.own if u['id']==cmd['actor'] and u['kind']=='MCV'),None)
                if rig:pending.append(('Base',rig['at']))
        if not pending:return points
        gaps=data('constants')['site_gaps']
        spec=self.ops.stats[k]
        for kind,at in pending:
            other=self.ops.stats[kind]
            if 'Wall' in (k,kind):gap=gaps['wall']
            elif k in TOWERS or kind in TOWERS:gap=gaps['tower']
            elif any(v in ('Base','Orbital','Pulse')for v in (k,kind)):gap=gaps['command_or_super']
            else:gap=gaps['standard']
            hw=(spec['width']+other['width'])/2+gap
            hd=(spec['depth']+other['depth'])/2+gap
            points=[p for p in points if abs(p[0]-at[0])>=hw or abs(p[1]-at[1])>=hd]
        return points

    def power_link(self):
        # After a failed footprint, extend construction reach with a useful
        # small utility instead of repeatedly ordering the same failed kit.
        if not self.safety&1024 or self.now<40 or not self.bases:return
        if any(self.n(k)for k in ('Factory','Airfield','Barracks','MCV')):return
        here=self.bases[0]['at']
        if self.offsite.get('link'):
            tx,at=self.offsite['link']
            if any(u['kind']=='Plant' and dist(u['at'],at)<5 for u in self.live):
                self.offsite.pop('link')
                self.coast_review=-1
                self.no_site.pop('Barracks',None)
                self.explain('link-live','Plant')
                return
            if self.now-tx<25:return
            self.offsite.pop('link')
        if self.now<self.offsite.get('next',0) or self.any_yard!=1 or not self.income:return
        # A general alarm can last as long as the blockade. Save enough
        # for a defensive tower, without freezing the main queue forever.
        if self.pending['Plant'] or self.cash<sum(self.ops.stats[k]['cost']for k in ('Plant','Barracks','Engineer'))+(self.ops.stats['Turret']['cost'] if self.scare else 0):return
        if not any(self.no_site.get(k,-1)>self.now for k in ('Airfield','Factory','Barracks')):return
        self.offsite['next']=self.now+10
        points=sites('Barracks',here,radius=52,limit=48)
        if self.industrial_sites('Barracks',points,1):return
        if points:
            aim=points[0]
        else:
            from littoral import shorelines
            aim=min((pt for pt,sea in shorelines(self.s['map'])),key=lambda p:dist(p,here),default=None)
        if not aim or dist(aim,here)>51:return
        self.offsite['link']=(self.now,aim)
        # Build as far inland as is practical. The referee rechecks the
        # footprint after construction, including newly occupied cells.
        center=self.ops.bounds(heading(here,aim,min(33,dist(here,aim)+7)))
        options=sites('Plant',center,radius=32,limit=64)
        free=self.industrial_sites('Plant',self.batch_sites('Plant',options),1)
        free=[p for p in free if dist(p,here)>=13 and dist(p,aim)<17 and
              all(dist(p,u['at'])>=9 for u in self.live if u['kind']=='Plant')]
        if not free:
            self.offsite.pop('link')
            return
        target=min(free,key=lambda p:dist(p,center)-.24*dist(p,here))
        self.offsite['link']=(self.now,target)
        self.offsite['next']=self.now+100
        self.explain('link-start','Plant',target)
        return 'Plant'

    def industrial_sites(self,k,points,attempts):
        # The referee deliberately conceals obstructions under fog. The
        # original civic plots and building clearances are public. Check
        # their rectangles, not just the distance from a building centre.
        protect=self.safety&512 and (k=='Barracks' or k=='Plant' and self.offsite.get('link'))
        if not points or (not protect and k not in ('Factory','Airfield') and not (k=='Barracks' and self.safety&128 and
                     any(self.no_site.get(kit,-1)>self.now for kit in ('Airfield','Factory')))):return points
        spec=self.ops.stats[k]
        book=self.ops.book
        gap=data('constants')['site_gaps']['objective']
        plots=[]
        for kind,centres in (('Station',[v['at']for v in book['facilities']]),('House',book['towns'])):
            civic=self.ops.enemies[kind]
            hw=(spec['width']+civic['width'])/2+gap
            hd=(spec['depth']+civic['depth'])/2+gap
            plots.extend((x,y,hw,hd)for x,y in centres)
        def open_space(p):
            return all(abs(x-p[0])>=w or abs(y-p[1])>=d for x,y,w,d in plots)
        free=[p for p in points if open_space(p)]
        if free:return free
        x,y,w,d=min(plots,key=lambda v:dist(v[:2],points[0]))
        # Probe the two edges of one axis per pass, respecting the limit
        # on live queries. These queries never expose the actual blocker.
        for sign in (-1,1):
            near=[x+sign*(w+5),y] if attempts%2 else [x,y+sign*(d+5)]
            fresh=sites(k,self.ops.bounds(near),radius=22,limit=32)
            free.extend(p for p in fresh if open_space(p))
        if free:return free
        # A marked objective may already be gone. Try once, then let the
        # economy re-plan instead of spamming the same concealed footprint.
        if self.safety&512 and not attempts:
            # A destroyed civic building may free a plot. Probe once per
            # district, with a long delay even if the queued kit changed.
            if self.now<self.offsite.get((x,y),-1):return []
            self.offsite[x,y]=self.now+150
        return points if not attempts else []

    def safer_installation(self,b,k,pt,points,cost):
        # A submarine needn't be visible at construction time. Its earlier
        # position is a risk estimate, never used as an attack target here.
        if not self.siting or k not in ('Academy','Lab','Orbital','Pulse'):return pt
        armor=self.ops.stats[k]['armor']
        hazards=[]
        for kind,at,t,health,wet in self.roster_seen.values():
            spec=self.ops.enemies.get(kind)
            if not spec:continue
            age=self.now-t
            gun=spec['weapon']
            reach=gun['range']
            if reach<=0:continue
            sea_only=gun['ammo'] in ('Torpedo','Depth','AntiShip')
            if not sea_only and self.siting<2:continue
            lifetime=(105 if sea_only else 20 if spec['speed'] else 36)
            if age>=lifetime or dist(at,pt)>reach+(38 if sea_only else 14):continue
            hit=gun['vs'].get('Hull' if sea_only else armor,{}).get('direct',0)
            if hit<25:continue
            # A contact fades. The radius accounts for observation age,
            # while stale reports never deny an otherwise legal placement.
            radius=reach+3+min(23 if sea_only else 8,max(0,age)*spec['speed']*.55+3)
            if sea_only:radius+=8
            rate=hit*gun['guns']/max(.3,gun['interval'])
            priority=min(160,rate*1.5)*(1-age/lifetime)**.6
            hazards.append((at,radius,priority,sea_only))
        if not hazards:return pt
        def exposure(p):
            wet=sea_tile(self.ops.ground,p)
            return sum(harm*min(1,max(0,(radius-dist(at,p))/6))
                       for at,radius,harm,must_wet in hazards if wet or not must_wet)
        old=exposure(pt)
        if old<12:return pt
        # Try the other side of the yard when all local samples are exposed.
        candidates=list(points)
        if min(map(exposure,candidates))>old*.35:
            aim=max(hazards,key=lambda v:v[2])[0]
            near=self.ops.bounds(heading(b['at'],aim,-10))
            extra=sites(k,near,radius=32,limit=28)
            candidates.extend(self.batch_sites(k,extra))
        # Compact placement still matters. Don't put a lab in a known
        # artillery line just to escape a torpedo.
        def weight(p):
            return exposure(p)+.5*cost(p)+.18*dist(b['at'],p)
        best=min(candidates,key=weight)
        if exposure(best)>=old-9 or weight(best)>=weight(pt)-3:return pt
        self.explain('shelter-tech',k,pt,best,round(old),round(exposure(best)))
        return best

    def place(self,b):
        for index,q in enumerate(b['queue']):
            if q['progress']<1:continue
            k=q['kind']
            key=(b['id'],k)
            previous,when=self.last_site.get(key,(None,-100))
            if self.now-when<1.6:continue
            attempts=(self.attempt_count.get(key,0) if self.now-when<13 else 0)
            if attempts>5 or any(not self.count[r] for r in self.ops.stats[k]['requires']):
                self.order(b,'cancel',index=index)
                self.no_site[k]=self.now+32
                self.attempt_count.pop(key,None)
                self.explain('cancel-blocked',k)
                return
            center=b['at']
            if k=='Refinery':
                if self.extension:center=self.mines[self.extension[0]]['pad']
                elif self.mine_hint:center=self.mine_hint
                center=self.project_pad(b,center,attempts)
            elif k in TOWERS:
                v=nearest(self.refs,b['at']) or b
                origin=self.mines[v['mine']]['unload'] if v['kind']=='Refinery' else v['at']
                pt=self.hotspots[0][0]['at'] if self.hotspots else self.enemy
                center=heading(origin,pt,7 if k!='Sam' else 4)
            elif k=='Barracks':
                center=heading(self.hub,self.enemy,10+3*int(self.posture==0))
                if self.count[k]:center=self.where(3,-12,b['at'])
            elif k=='Shipyard':
                center=self.ops.book['ports'][self.s['side']]
                if self.safety&ECONOMY:center=self.offsite.get('port',center)
            else:
                offsets={'Plant':(-10,8),'Airfield':(-9,-5),'Academy':(-15,1),'Lab':(-15,-9),'Factory':(-4,-13)}
                center=self.where(*offsets.get(k,(-8,9)),home=center)
            outpost=self.worksite(k) or self.forward_site(k)
            if outpost and not attempts:center=outpost
            if attempts and previous and k!='Refinery':center=heading(b['at'],previous,-13)
            screen_origin=b['at']
            screen=self.landing_screen(b,k) if not attempts else []
            if (not screen and k=='Turret' and self.commitment and self.commitment['plan']=='screen'
                    and self.refs and not attempts):
                # Center fire on the production and mining approaches, not
                # behind the ore pad where shooters can outrange the tower.
                targets=[e for e in self.s['enemy'] if not e.get('sea') and
                         e['kind'] in ('Rocket','Rifle','Scout','Tank','Siege','Mortar','Engineer','Sapper')]
                r=nearest(self.refs,targets[0]['at']) if targets else self.refs[0]
                garrison=nearest([x for x in self.live if x['kind']=='Barracks'],r['at'])
                focus=r['at']
                if garrison and gap(garrison,r)<19:focus=between(focus,garrison['at'],.45)
                threat=nearest(targets,focus)
                if threat and dist(threat['at'],focus)<22:
                    screen_origin=focus
                    screen=[(62,threat['at']),(25,r['at'])]
                else:
                    center=heading(focus,self.enemy,6)
                    outpost=None
            if screen:
                center=heading(screen_origin,screen[0][1],6.5)
                outpost=None
            if k=='Plant' and self.safety&1024 and self.offsite.get('link'):
                since,at=self.offsite['link']
                if self.now-since<23:center=at
            points=sites(k,self.ops.bounds(center),radius=64 if k in ('Refinery','Shipyard') else 37,limit=18)
            if not points and attempts and k!='Refinery':points=sites(k,b['at'],radius=26,limit=10)
            if points:
                points=self.batch_sites(k,points)
                if not points:return
            points=self.industrial_sites(k,points,attempts)
            if points:points=self.batch_sites(k,points)
            pt=None
            if points:
                avoid=self.ops.book['towns']+[x['at'] for x in self.ops.book['facilities']]
                def cost(p):
                    near=min([dist(p,x) for x in avoid]+[17])
                    safety=min([dist(p,e['at']) for e in self.contacts]+[40])
                    return dist(p,center)+max(0,10-near)*4+max(0,14-safety)*.54+(
                        max(0,9-dist(p,previous))*5 if previous and attempts else 0)
                if screen:
                    reach=self.ops.stats[k]['weapon']['range']
                    def protect(p):
                        fire=sum(rate for rate,q in screen if dist(q,p)<=reach-.25)
                        return cost(p)-min(145,fire)*1.4
                    pt=min(points,key=protect)
                    self.motion_log('screen',k,b['id'],[round(z)for z in pt])
                else:pt=min(points,key=cost)
                pt=self.safer_installation(b,k,pt,points,cost)
                self.order(b,'place',kind=k,at=pt)
                if outpost and dist(pt,outpost)<20:self.intel_log('forward-build',k,[round(z)for z in pt])
                if k=='Refinery':self.first_mine=self.first_mine or pt
            self.last_site[key]=(pt,self.now)
            self.attempt_count[key]=attempts+1
            # The next kit needs the new footprint to be visible first.
            return

    def can_rebuild_rig(self,b):
        # A workshop is the only source of replacement yards. Check the
        # smaller footprint while the larger airport is still blocked.
        if self.no_site.get('Airfield',-1)<=self.now or self.no_site.get('Factory',-1)>self.now:return False
        if not self.income or self.scare or self.guard_alarm or self.any_yard!=1:return False
        k='Factory'
        if any(self.n(v) for v in ('Factory','Airfield','MCV')) or k not in self.s['trainable']:return False
        spec=self.ops.stats[k]
        if self.cash<spec['cost']+500 or self.industrial()+spec['power']<0:return False
        pts=sites(k,b['at'],radius=50,limit=48)
        return bool(self.industrial_sites(k,pts,1))

    def industrial(self):
        # Forecast power on completion of both independent build lanes.
        return self.spare_power+sum(self.ops.stats[k]['power']*v for k,v in self.pending.items() if k in self.ops.stats)
    
    def staff(self):
        now=self.now
        free={u['id']:u for u in self.live if u['kind']=='Hauler' and u['id'] not in self.fugitives
              and u.get('order')!='mine' and not u.get('emp')}
        assigned={m[0] for m in self.fugitives.values()}
        gaps=[u for u in self.refs if not u.get('worker') and u['mine'] not in assigned]
        if not gaps or self.pending['Hauler']:return 0
        u=min(gaps,key=lambda b:sum(gap(b,v)<16 for v in self.contacts))
        if any(e['kind']=='MCV' and gap(u,e)<11 for e in self.contacts):return 0
        spare=nearest(free.values(),u['at'])
        if spare:
            if spare.get('anchored'):self.order(spare,'use')
            else:self.orders.append(dict(cmd='mine',units=[spare['id']],mine=u['mine']))
            self.extension=None
            return 0
        if not u.get('queue') and self.buy(u,'Hauler'):
            self.explain('replace',u['mine'])
            return 0
        return 650

    def prospect(self):
        taken={u['mine'] for u in self.refs}
        if self.extension and (self.extension[0] in taken or (
            self.now-self.extension[1]>82 and not self.pending['Refinery'])):
            if self.extension[0] not in taken:self.failed_at[self.extension[0]]=self.now
            self.extension=None
        self.mine_hint=None
        if not self.refs or not self.bases or self.pending['Refinery'] or not self.do_expand:return 0
        if self.overseas and self.income and not self.n('Gunship') and self.cash<3800 and not self.advance_budget():return 0
        if self.anti_ship and not self.light_fleet and self.income>=1 and not self.count['Mariner'] and self.cash<3700:return 0
        if self.extension is None:
            vacant=[m for m in self.mines if m['mine'] not in taken and
                    self.now-self.failed_at.get(m['mine'],-1000)>80 and
                    not any(dist(m['pad'],p)<10 for k,p,t,sea in self.ops.sites.values())]
            if not vacant:return 0
            def cost(m):
                a=m['pad']
                reach=min(dist(a,u['at']) for u in self.refs+self.bases)
                risk=sum(max(0,28-dist(a,p))*fade(self.now-t,40) for k,p,t,h,s in self.roster_seen.values())
                return reach-.18*dist(a,self.enemy)+risk+int(m['sea'])*(9 if self.fleet_risk>.4 else -4)
            m=min(vacant,key=cost)
            self.extension=(m['mine'],self.now)
            self.explain('survey',m['mine'])
        idx,began=self.extension
        p=self.mines[idx]['pad']
        if sites('Refinery',p,radius=2,limit=1):
            self.mine_hint=p
            return 2500
        trucks=[u for u in self.live if u['kind']=='Hauler' and u.get('order')!='mine'
                and u['id'] not in self.fugitives and u['id'] not in self.using]
        if not trucks:
            if not self.pending['Hauler'] and not self.rebuild and (self.cash>1250 or self.posture==2 or self.now>135):
                r=nearest([u for u in self.refs if u.get('worker') and not u['queue']],p)
                if r and self.buy(r,'Hauler'):
                    self.explain('prospector',idx)
                    return 2100
            return 650
        truck=nearest(trucks,p)
        d=dist(p,truck['at'])
        if truck.get('anchored'):
            if d>15 or self.now-began>36:self.order(truck,'use')
        elif 7.8<d<11 and truck.get('can_toggle_beacon'):
            self.order(truck,'use')
        elif truck.get('order')!='move' or self.now-began<1:
            options=[]
            g=self.ops.ground
            for j in range(24):
                a=[round(p[0]+9*cos(j*pi/12)),round(p[1]+9*sin(j*pi/12))]
                if self.ops.bounds(a)!=a or dist(a,truck['at'])<1:continue
                r,c=a[1]-g['origin'][1],a[0]-g['origin'][0]
                layer=g['ground'] if self.ops.on_land(a) else g['water']
                if r>=2 and r+2<len(layer) and c>=2 and all(layer[j][c-2:c+3]=='11111' for j in range(r-2,r+3)):
                    options.append(a)
            if options:self.move(truck,min(options,key=lambda pt:dist(pt,truck['at'])),'move',.6)
        # Reserve only the shortfall at the estimated placement time. A truck
        # still crossing the map must not stop all troop production for a minute.
        eta=min(48,max(3,(d-9)/3.6+4))
        return max(300,round(2500-eta*self.stream)) if self.now-began<48 else 650

    def decide_build(self,channel):
        n=self.n
        rich=self.rich
        yard=self.any_yard
        anti=self.anti_ship
        i=self.posture
        funded=self.cash>=3300
        reserves=bool(self.income or self.supply)
        land=any(self.ops.on_land(u['at']) for u in self.bases+self.refs) or self.land_access()
        air_need=(self.sea_dominant or self.expedition or self.air_risk>.4 or i==4 or anti or self.now>144)
        war=self.scare and len(self.cover)<6
        tech=self.s['technology']
        grid=self.industrial()
        now=self.now
        priority=self.priority_build(channel) or self.budget_line(channel,land,grid)
        if priority:return priority
        post=self.reinforce_post(channel)
        if post and grid+self.ops.stats[post]['power']>=0 and self.no_site.get(post,-1)<self.now:return post
        if channel=='defense':
            if not n('Refinery') or not yard:return
            if self.investment=='picket' and self.income and not n('Turret') and grid>=6:return 'Turret'
            if self.super_fund and grid>=40:return 'Orbital'
            if self.guard_alarm and not n('Turret') and self.now<160 and grid>=6:return 'Turret'
            if self.air_risk>.33 and n('Sam')<1+int(self.estimate['planes']>2100) and (
                not self.adapt or self.aa_committed()<self.aa_budget and (
                not self.limited_signal or self.mine_risk>.36 or not n('Barracks') or self.cash>2600)):
                return 'Sam'
            if (war or self.mine_risk>.6 or i==1 or rich) and not n('Turret') and not self.sea_dominant:
                return 'Turret'
            if tech>=3 and n('Lab') and self.cash>=4900 and self.income>=1 and not n('Orbital'):return 'Orbital'
            if self.sea_dominant and not self.count['Mariner'] and self.cash<4300:return
            if tech>=3 and self.cash>3600 and (war or i==1 or rich) and n('Citadel')<2:return 'Citadel'
            if tech>=2 and self.cash>2000 and (war or i==1 or rich) and n('Bastion')<max(1,self.income):return 'Bastion'
            if n('Turret')<min(3,self.income+1) and (war or self.cash>4200 and i in (1,2,5)):return 'Turret'
            return
        plan=[]
        if grid<0:return 'Plant'
        if self.super_fund:return 'Plant' if grid<40 and not self.pending['Plant'] else None
        if self.safety&1024 and self.power_link():return 'Plant'
        if self.portfolio&56:self.opening_lane(plan,land)
        if not n('Barracks') and i in (0,1,3) and land and not self.down:plan.append('Barracks')
        if not n('Refinery'):plan.append('Refinery')
        if not n('Barracks') and land:plan.append('Barracks')
        self.near_term(plan,land)
        # A deployed prospector is already tying up a hauler. Take the pad
        # promptly, before reserving a full minute of the only production lane.
        if self.mine_hint and not self.pending['Refinery'] and self.income and not self.scare and (
             self.income==1 or self.cash>4700) and not (anti and self.naval_contact and not n('Airfield')):
            plan.append('Refinery')
        if self.needs_hunter and land and not n('Airfield') and self.income:plan.append('Airfield')
        if self.dock_intent!='none' and n('Refinery') and not n('Shipyard'):
            plan.append('Shipyard')
        if not n('Plant') and (grid<6 and (now>24 or funded or air_need) or grid<2):plan.append('Plant')
        if self.adapt and self.airdenied and not anti and not self.remote and self.response=='siege' and n('Barracks'):
            air_need=rich or n('Academy') or n('Factory')
        if self.response=='air-raids' and self.now>36:air_need=True
        if air_need and not n('Airfield') and land:plan.append('Airfield')
        if anti and not n('Academy'):plan.append('Academy')
        if not land and not n('Shipyard'):plan.append('Shipyard')
        if n('Barracks')<2 and land and (self.cash>=5700 or i==0 and self.cash>=1700 and not anti):plan.append('Barracks')
        if rich and i in (0,4,5) and not n('Airfield') and land:plan.append('Airfield')
        if i==5 and not n('Factory') and land:plan.append('Factory')
        if self.adapt and self.response=='siege' and (self.income>=2 or self.cash>=1700 or self.now>119):
            if not n('Academy'):plan.append('Academy')
            if not n('Factory') and land:plan.append('Factory')
            if self.fort_line and tech>=2 and not n('Lab'):plan.append('Lab')
        if self.mine_hint and not self.pending['Refinery']:plan.append('Refinery')
        if not n('Factory') and land and (rich or i==5 or now>=148):plan.append('Factory')
        if not n('Academy') and (rich or i==5 or now>185 or self.estimate['fort']>1100):plan.append('Academy')
        if not n('Airfield') and land and (rich or now>=108 or self.sweep):plan.append('Airfield')
        if n('Airfield')<2 and land and (rich or (anti or i==4) and self.cash>2200):plan.append('Airfield')
        if tech>=2 and not n('Lab') and (rich or i==5 or now>=285 or self.estimate['fort']>2100):
            plan.append('Lab')
        if n('Factory')<2 and land and self.cash>=4700:plan.append('Factory')
        if n('Airfield')<3 and land and self.cash>=7400:plan.append('Airfield')
        if (rich and now>160 or not land) and not n('Shipyard') and self.water:plan.append('Shipyard')
        if grid<14 and (tech>=2 or now>200 or rich) and not self.pending['Plant']:plan.append('Plant')
        for k in plan:
            if self.no_site.get(k,-1)>now:continue
            spec=self.ops.stats[k]
            if any(not self.count[r] for r in spec['requires']):continue
            if (k in ('Academy','Lab','Factory') and self.income==1 and self.cash<spec['cost']+650
                and not self.naval_contact and not self.overseas and
                (self.uncovered or self.now<158 or self.extension) and not self.stranded):continue
            if k=='Refinery':
                if not self.mine_hint:
                    options=sites(k,self.home,radius=64,limit=1)
                    if not options:continue
                    self.mine_hint=options[0]
            if k!='Plant' and grid+spec['power']<0:
                return 'Plant' if not self.pending['Plant'] else None
            if k=='Plant' and self.pending['Plant']:continue
            return k

    def build_troops(self,hold,short):
        n=self.n
        tech=self.s['technology']
        hostile=self.estimate
        air=self.air_risk
        fleet=self.fleet_risk
        i=self.posture
        shortage=not (self.income or self.supply or n('Refinery'))
        stored=hold
        idle=[b for b in self.live if b['kind'] in ('Factory','Airfield','Shipyard','Barracks') and
              not b.get('queue') and b['id'] not in self.sold and not b.get('emp')]
        priorities=('Airfield','Factory','Shipyard','Barracks') if i!=5 or self.anti_ship else ('Factory','Airfield','Barracks','Shipyard')
        troops=self.count['Rifle']+self.count['Rocket']+self.count['Mortar']+self.count['Marksman']
        if shortage and self.cash<2500:hold=max(hold,490)
        cap= (21,14,11,16,8,9)[i]+min(8,int(hostile['ground']/650))
        if self.sea_dominant:cap=min(6 if self.scare else 4,cap)
        for b in sorted(idle,key=lambda q:priorities.index(q['kind'])):
            if self.is_watching(RELIEF) and any(a.get('actor')==b['id'] and a['cmd']=='train' for a in self.orders):continue
            k=b['kind']
            choices=[]
            essential=False
            base=self.ops.stats
            if self.reserve_unit(b,hold):continue
            if k=='Factory':
                if not self.any_yard and not n('MCV') or self.insurance():
                    choices=['MCV']
                    essential=True
                elif self.anti_ship and not self.light_fleet and not n('Mariner') and not self.scare and self.cash<2350:continue
                elif air>.46 and (not self.adapt or self.aa_committed()<self.aa_budget and not self.limited_signal) and n('Flak')<max(1,int(hostile['planes']/1300)):choices=['Flak']
                elif self.breakthrough and tech>=3 and n('Bombard')<3:
                    choices=['Bombard']
                    essential=not n('Bombard')
                elif self.response=='siege' and tech>=2 and n('Gun')<3:choices=['Gun']
                elif self.proactive and not n('Scout') and self.intel_due and self.now>64 and not self.sea_dominant and (
                        self.recruited['Scout']<3 or self.rich and self.recruited['Scout']<6):
                    choices=['Scout']
                elif tech>=3 and n('Bombard')<1+int(hostile['fort']>1700):choices=['Bombard','Gun']
                elif tech>=3 and n('Siege')<min(5,1+n('Tank')):choices=['Siege','Tank']
                elif tech>=2 and n('Gun')<min(6,1+n('Tank')//2):choices=['Gun','Tank']
                elif not self.sea_dominant and n('Tank')<9:choices=['Tank']
                if self.developing and self.institution in ('Gun','Bombard'):
                    choices=[self.institution]
                    essential=True
                if self.investment=='twin' and n('Base') and self.any_yard<2 and not self.pending['MCV'] and self.now<112 and self.cash>=5830 and not self.scare:
                    choices=['MCV']
                    essential=True
                if n('Factory') and self.income>1 and not n('MCV') and n('Base')<2 and self.cash>6200 and self.now>125 and not self.scare:
                    choices=['MCV']+choices
            if k=='Shipyard':
                if self.dock_intent!='none' and not n('Lander'):
                    if self.buy(b,'Lander'):
                        self.boat_tickets.append(self.dock_intent)
                        self.dispatched=self.now
                        self.dock_intent='none'
                    else:hold=max(hold,690)
                    continue
                if self.transport!='auto' and self.now<self.dispatched+65:continue
                patrol=self.patrol_need(b)
                if self.n('Cutter')<patrol:
                    choices=['Cutter']
                    essential=self.air_risk>.6 and not self.n('Cutter') and not self.n('Sam')
                elif self.cash<2850 and not self.anti_ship and not self.overseas:continue
                elif tech>=3 and n('Carrier')<2:choices=['Carrier']
                elif tech>=2 and n('Cruiser')<4:choices=['Cruiser']
                elif self.anti_ship or n('Frigate')<2 and (not self.safety&1 or self.fleet_risk>.22 or self.naval_contact):choices=['Frigate']
                if self.anti_ship and tech>=2 and n('Sub')<2 and n('Frigate'):choices=['Sub']+choices
            if k=='Airfield':
                priority=int(hostile['ships']/1200)+1+int(fleet>.88)
                slots=b.get('occupied_slots',0)
                if self.needs_hunter and not n('Gunship') and not self.naval_contact and not self.airdenied:
                    choices=['Gunship']
                    essential=True
                elif self.submarine and slots<5 and n('Seeker')<2:
                    choices=['Seeker']
                    essential=not n('Seeker')
                elif self.anti_ship and (self.surface or not self.adapt) and tech>=2 and slots<5 and n('Mariner')<min(6,priority if not self.light_fleet else 1):
                    choices=['Mariner']
                    essential=n('Mariner')<2
                elif air>.43 and (not self.adapt or self.aa_committed()<self.aa_budget and not self.limited_signal) and n('Interceptor')<min(4,1+int(hostile['planes']/1250)) and slots<5:
                    choices=['Interceptor']
                    essential=air>.72 and not n('Interceptor')
                elif self.proactive and tech>=2 and slots<5 and not n('Sentinel') and self.recruited['Sentinel']<3 and (
                        (self.intel_due and not self.scare) or self.response=='siege' or self.anti_ship and n('Mariner')):
                    choices=['Sentinel']
                elif self.adapt and self.airdenied and not self.anti_ship and not self.remote and n('Gunship')>=1 and self.cash<3900:
                    continue
                elif tech>=3 and slots<5 and n('Gunship')>2 and n('Bomber')<3:
                    choices=['Bomber','Gunship']
                elif n('Gunship')< (17 if i==4 or self.expedition else 8):
                    choices=['Gunship']
                    essential=not n('Gunship') and (self.sea_dominant or self.scare or i==4)
                if self.anti_ship and not n('Mariner') and n('Academy') and self.cash<2200 and n('Gunship') and tech<2:continue
            if k=='Barracks':
                block=nearest([e for e in self.contacts if e['kind']=='MCV' and not e.get('sea')],b['at'])
                if block and gap(b,block)<15:
                    if self.rally_gate.get(b['id'],-1)<self.now:
                        self.order(b,'rally',at=self.ops.bounds(heading(b['at'],block['at'],-12)),advance=True)
                        self.rally_gate[b['id']]=self.now+6
                        self.explain('gate',b['id'])
                    if gap(b,block)<8 and tech<2:continue
                    if tech>=2:choices=['Sapper']
                elif b['id'] in self.rally_gate:
                    self.order(b,'clear_rally')
                    del self.rally_gate[b['id']]
                if self.lifeline and not choices:
                    choices=self.emergency_crew(b,tech,troops)
                    if not choices:continue
                    essential=True
                if self.investment=='picket' and not choices and self.income and self.now<60 and not n('Engineer') and not self.recruited['Engineer'] and self.supply<1 and not self.scare:
                    choices=['Engineer']
                    essential=True
                if not choices:
                    emergency=air>.38 and (not self.adapt or self.aa_committed()<self.aa_budget) and n('Skyguard')<min(7,2+int(hostile['planes']/900))
                    eng=not n('Engineer') and self.recruited['Engineer']<(2 if i==0 else 5)
                    if emergency:
                        choices=['Skyguard']
                        essential=n('Skyguard')<2
                    elif self.target_house and not n('Engineer') and self.recruited['Engineer']<6:
                        choices=['Engineer']
                        essential=self.hunted and not self.scare and (self.remote or self.overseas) and self.income>0
                    elif eng and (self.down or (self.now>=18 if i!=0 else self.now>=48) and self.income
                                  and (self.rich or not self.scare) and self.supply<2):
                        choices=['Engineer']
                    elif tech>=3 and not n('Hero') and self.cash>2500:choices=['Hero']
                    elif self.sea_dominant and not self.scare and self.now>65:continue
                    elif self.response=='siege' and tech>=2 and n('Mortar')<4:choices=['Mortar']
                    elif self.response=='anti-armor' and n('Rocket')<6:choices=['Rocket']
                    elif self.response=='anti-infantry' and tech>=2 and n('Marksman')<3:choices=['Marksman']
                    elif tech>=2 and n('Mortar')<min(5,1+n('Rocket')//2) and not self.scare:choices=['Mortar']
                    elif tech>=2 and n('Marksman')<min(4,1+int(hostile['ground']/2000)):choices=['Marksman']
                    elif (troops>=cap or self.response=='siege' and troops>=8 or
                          self.response=='anti-air' and troops>=6) and not self.scare:continue
                    elif n('Rocket')<3 or n('Rocket')<n('Rifle')*.83 or self.seen['Tank']+self.seen['MCV']>=2:
                        choices=['Rocket','Rifle'] if self.scare or i==0 else ['Rocket']
                    elif n('Rifle')>5 and tech>=2 and n('Sapper')<2:choices=['Sapper','Rifle']
                    else:choices=['Rifle']
                    if self.scare and len(self.cover)<6 and not self.sea_dominant:essential=True
                    if i==0 and troops<10 and self.now<75:essential=True
                    if self.uncovered and len(self.army)<4 and self.cash<2200 and self.n('Refinery'):
                        essential=True
                        if choices[0] in ('Engineer','Marksman') and not self.down:
                            choices=['Rocket','Rifle'] if self.count['Rocket']<2 else ['Rifle']
            if not choices:continue
            keep=self.industry_choice(b,choices,self.charge_floor(b,choices,0 if essential else hold))
            if self.pending['Refinery']==0 and not self.count['Refinery'] and self.any_yard and not self.down:
                keep=max(keep,2500)
            if self.cash<keep:continue
            for pick in choices:
                if self.buy(b,pick,keep):
                    if pick in ('Mariner','Interceptor','MCV','Bomber','Bombard'):self.explain('train',pick)
                    if pick in ('Rifle','Rocket','Mortar','Marksman'):troops+=1
                    break
            else:
                if choices[0] in ('MCV','Mariner','Gunship','Bombard','Hero','Cruiser','Interceptor','Tank','Gun') and (
                    essential or self.income and not self.scare and (i!=0 or troops>=10)):
                    hold=max(hold,base[choices[0]]['cost'])
        return hold

    def sell_rescue(self):
        if self.now-self.last_liquidation<5 or self.s['holdings']<=1:return False
        threatened=self.now<self.scuttle_until
        # Redundant production may finance re-entry, never sell a working mine,
        # a loaded airfield or a last holding in response to a mere sighting.
        deficit=self.reserve_target and self.reserve_target[1]-self.cash
        for u in self.live:
            if not self.sellable(u):continue
            loss=self.damage.get(u['id'],0)>0 and hp(u)<.27
            doomed=(threatened or loss) and any(gap(e,u)<e.get('range',0)+3 for e in self.contacts)
            spare=self.count[u['kind']]>=2 and u['kind'] in ('Barracks','Tower','Factory','Turret')
            rescue=spare and deficit and 0<deficit<=u.get('sale_value',0) and self.anti_ship and self.now>85
            if doomed or rescue:
                self.order(u,'sell')
                self.sold.add(u['id'])
                self.explain('sell-withdraw' if doomed else 'sell-convert',u['kind'],u['sale_value'])
                self.last_liquidation=self.now
                return True
        return False

    def economy(self):
        self.protect_transfers()
        self.local_response()
        self.hit_line=next((b for b in self.refs if any(gap(b,e)<16 for e in self.contacts)),None)
        if self.packing:
            self.sell_rescue()
            return
        if self.down and not self.refs and self.supply and self.bases and self.cash<2500 and (
                self.remote or self.maritime or self.estimate['ground']<850 and self.now-self.last_ground>20):
            # Keep station income for a refinery. A shipyard across the strait
            # is not a reason to feed the barracks until the account is empty.
            for b in self.bases:self.place(b)
            for u in self.live:
                if u.get('repair'):self.order(u,'repair')
            if not self.n('Engineer') and (self.remote or self.supply<2) and self.recruited['Engineer']<5:
                b=next((u for u in self.live if u['kind']=='Barracks' and not u.get('queue')),None)
                if b and self.cash>=490:self.buy(b,'Engineer')
            return
        if self.isolated_dock():return
        if self.down and not self.fugitives and self.cash<(650 if self.refs else 2500):
            # Keep existing tested emergency recourse (sell, refund, capture).
            self.reserve_target=None
            return super().economy()
        self.sell_rescue()
        if self.is_watching(SUSTAIN):self.maintenance()
        else:
            repair=0
            for u in self.live:
                if not u.get('can_sell') or u['id'] in self.sold:continue
                if u.get('repair') and (self.down or self.cash<200 and not self.scare):
                    self.order(u,'repair')
                elif not u.get('repair') and hp(u)<.77 and not self.down and self.cash>(280 if self.scare else 820) and repair<3:
                    self.order(u,'repair')
                    repair+=1
        keep=self.staff()
        keep=max(keep,self.advance_construction())
        if not self.outpost or self.advance_budget():keep=max(keep,self.prospect())
        if self.safety&ECONOMY:self.plan_followup()
        for b in self.bases[:3]:self.place(b)
        self.reserve_target=None
        for lane in ('main','defense'):
            producer=next((u for u in self.bases if not any(q['lane']==lane for q in u['queue'])),None)
            if not producer:continue
            kind=self.decide_build(lane)
            if (self.safety&256 and lane=='main' and kind in ('Barracks','Airfield',None) and
                self.can_rebuild_rig(producer)):
                self.motion_log('bridge','Factory',producer['id'],self.cash)
                kind='Factory'
            if not kind or self.no_site.get(kind,-1)>self.now:continue
            cost=self.ops.stats[kind]['cost']
            if self.developing and self.institution and self.institution!=kind and not self.pending[self.institution] and self.institution not in ('Refinery',) and not self.scare and kind not in ('Plant','Turret','Sam','Refinery','Barracks') and self.cash<cost+self.ops.stats[self.institution]['cost']:continue
            if self.developing and self.institution=='Refinery' and self.income<2 and not self.pending['Refinery'] and self.now-self.cycle_from<88 and kind not in ('Refinery','Plant','Turret','Sam') and self.cash<cost+2500:continue
            if lane=='defense' and kind!='Wall' and self.industrial()+self.ops.stats[kind]['power']<0:
                if not self.pending['Plant'] and self.now>65 and not producer['queue'] and not self.pending['Lab'] and not any(
                    a.get('actor')==producer['id'] and a['cmd']=='train' for a in self.orders):
                    self.buy(producer,'Plant',keep)
                continue
            naval=kind in ('Airfield','Academy') and self.anti_ship
            scarce=kind in ('Airfield','Factory','Academy','Lab') and not self.rich and self.cash<cost
            if lane=='main' and self.crisis and scarce and not naval and len(self.cover)<4:continue
            safety=kind=='Sam' and self.air_risk>.5 or kind=='Turret' and (self.scare or self.guard_alarm)
            cushion=0 if lane=='main' or safety else keep
            if (not self.advance_budget() and self.overseas and self.income and self.count['Airfield'] and not self.n('Gunship')
                  and kind not in ('Plant','Sam') and self.cash<cost+1050):continue
            if kind=='Refinery' and self.pending['Refinery']:continue
            if self.buy(producer,kind,cushion):
                if kind=='Refinery':keep=0
                if kind in ('Academy','Lab','Airfield','Factory','Shipyard','Refinery'):self.explain('build',kind)
            elif self.cash<cost and (lane=='main' or safety):
                if not self.income and not self.pending['Refinery'] and kind!='Refinery' and not self.supply:continue
                if self.anti_ship and kind in ('Factory','Lab') and not self.n('Mariner'):continue
                if kind in ('Factory','Academy','Lab') and not naval and self.now<100 and self.posture!=5 and not self.rich:continue
                keep=max(keep,cost)
                self.reserve_target=(kind,cost)
        if self.anti_ship and not self.light_fleet and self.count['Airfield'] and self.n('Academy') and not self.n('Mariner') and self.s['technology']<2:
            keep=max(keep,1210)
        if self.scare and len(self.cover)<4 and not self.anti_ship and not self.down:keep=min(keep,200)
        if self.uncovered and self.cash<2000 and (self.recruited['Rifle']<19 or self.scare):
            keep=min(keep,200)
        if not self.any_yard and self.count['Factory']:keep=max(keep,2850)
        if self.guard_alarm and not self.n('Turret') and self.cash<530 and self.industrial()>=6 and self.income:
            keep=max(keep,530)
            if not self.scare and self.now<130 and self.watchpost>=3:return
        keep=self.ensure_payment(self.reinvest(keep))
        self.build_troops(keep,not self.income)

class Bot(FireControl,Strongpoint,Consolidation,MineScreen,OreGuard,Investment,Conversion,Procurement,Riposte,Offensive,Navigator,Development,Campaign,Allocation,Reserve,Front,Expedition,Logistics):
    """Fleet tasking, relief operations and scouts work alongside Phoenix micro."""

    def __init__(self, rescout=None, grid_policy=None, siting=None, **opts):
        # Desktop and training use the same defaults. Options remain explicit
        # for controlled comparisons, without changing earlier public bots.
        defaults=dict(frontier=2,watchpost=2,opening_plan='auto',steering=6,
                      portfolio=1,safety=7,fencing=2,evasion=3,escort_yard=0)
        # An explicit trial setting overrides both economies.
        profile=helm_profile.STANDARD.copy()
        spot=profile.pop('rescout',0)
        grid=profile.pop('grid_policy',0)
        site=profile.pop('siting',0)
        if 'evasion' not in opts:defaults['blitz_evasion']=helm_profile.BLITZ_EVASION
        super().__init__(**(defaults | profile | opts))
        self.rescout=spot if rescout is None else rescout
        self.grid_policy=grid if grid_policy is None else grid_policy
        self.siting=site if siting is None else siting
        self.grid_focus=None
        self.verify_trip=None
        self.verify_next=0.
        self.search_legs={}
        self.routes={}
        self.last_feint=-1000.
        self.intel_summary=-1000.
        self.last_screen=-1000.

    def act(self,s):
        return self.ready_abilities(s,super().act(s))

    def ready_abilities(self,s,commands):
        # A rapid intercept can occur between major planner updates. Check
        # fresh local conditions, including EMP and a moving scout's reach.
        if not commands:return commands
        # Local defense and the main force can nominate the same unit
        # for the same target. A duplicate would invalidate the whole group.
        units={u['id']:u for u in s['own']} if any(a['cmd']=='use'for a in commands) else {}
        result=[]
        issued=set()
        for a in commands:
            ids=a.get('units',())
            if len(ids)>1 and len(set(ids))!=len(ids):
                a=dict(a,units=list(dict.fromkeys(ids)))
            if a['cmd']=='use':
                uid=a['actor']
                u=units.get(uid)
                if not u or uid in issued or u.get('emp') or u.get('cooldown'):continue
                if u['kind']=='Scout' and 'at' in a and u.get('design',s['faction'])=='seawall':
                    delta=dist(a['at'],u['at'])
                    if delta>34.9:
                        # Keep the edge of the flare within the intended patch.
                        if delta>47:continue
                        dx,dz=direction(u['at'],a['at'])
                        a=dict(a,at=[u['at'][0]+34.8*dx,u['at'][1]+34.8*dz])
                issued.add(uid)
            result.append(a)
        return result

    def choose_recon(self,u):
        uid=u['id']
        if uid in self.routes:
            pt,until=self.routes[uid]
            if dist(u['at'],pt)>9 and self.now<until:return pt
            del self.routes[uid]
        if self.proactive:
            record=recon.objective(self,u)
            if record:
                intent,p,key=record
                self.routes[uid]=(p,self.now+min(50,6+dist(u['at'],p)/max(4,u.get('travel_speed',5))))
                self.recon_legs+=1
                self.intel_log('dispatch',u['kind'],uid,net.RECON[intent],[round(z) for z in p])
                return p
        if self.now<42 and not self.ops.visited:return self.anchor_mine['pad']
        score=[]
        for m in self.mines:
            p=m['pad']
            if not self.ops.accessible(u,p) or dist(p,self.home)<25:continue
            age=min(120,self.now-self.surveyed.get(m['mine'],-120))
            risk=sum(max(0,22-dist(p,q))*fade(self.now-t,30) for k,q,t,h,s in self.roster_seen.values()
                     if k in ('Sam','Turret','Citadel','Bastion','Flak','Skyguard'))
            pos=max((fade(self.now-t,90) for k,q,t,h,s in self.roster_seen.values()
                     if dist(p,q)<26 and k in ('Base','MCV','Hauler','Shipyard','Refinery')),default=0)
            active=sum(dist(p,z[0])<13 and z[1]>self.now for z in self.routes.values())
            score.append((min(1,age/62)*50+12*pos+13*int(m['sea'] and self.fleet_risk>.45)
                  -risk-36*active-.18*dist(u['at'],p)-.085*dist(p,self.enemy),p))
        if not score:return self.ops.anchor
        p=max(score,key=lambda q:q[0])[1]
        self.routes[uid]=(p,self.now+min(44,8+dist(u['at'],p)/max(4,u.get('travel_speed',5))))
        if self.now-self.last_recon>=13:
            self.explain('recon',uid,p)
            self.last_recon=self.now
        return p

    def claim(self):
        if not self.target_house or self.scare and not self.lifeline or not self.proactive:return super().claim()
        _,uid,p,k=self.target_house
        teams=[u for u in self.live if u['kind']=='Engineer' and not u.get('emp')]
        if not teams:return super().claim()
        engineer=nearest(teams,p)
        visible=next((e for e in self.s['enemy'] if e['id']==uid and e['ready']),None)
        if engineer['order']!='engineer':
            if visible:
                self.grouped[('engineer',uid)].append(engineer['id'])
                self.intel_log('occupy',engineer['id'],k,uid)
            else:self.move(engineer,p,'move')
        else:
            if engineer.get('target')!=uid:return super().claim()
        available=self.live
        self.live=[u for u in self.live if u['id']!=engineer['id']]
        super().claim()
        self.live=available

    def air_task(self,u):
        k=u['kind']
        if u.get('flight','ready')!='ready' or u.get('emp') or u.get('order') in ('dive','salvo'):return
        stat=self.ops.stats[k]
        options=[e for e in self.s['enemy'] if can_damage(stat,e,self.ops.enemies)]
        reach=stat['weapon']['range']
        def value(v):
            kind=v['kind']
            d=gap(v,u)
            priority={'Cruiser':22,'Carrier':25,'Frigate':14,'Sam':9,'Mariner':17,'Bomber':17,
                 'Hauler':10,'Gunship':14,'Base':5,'Turret':6,'Refinery':11,'Factory':8,'Airfield':10}.get(kind,1)
            if self.grid_focus and kind=='Plant':priority+=gridstrike.bonus(self,u,v)
            return priority-min(18,d*.38)+7*(d<reach)+4*(1-hp(v))
        if options:
            v=max(options,key=value)
            if k=='Mariner' and gap(u,v)<reach+3 and not u['cooldown']:
                self.order(u,'use')
            self.attack(u,v)
            return
        if k=='Mariner':
            history=[(t,p) for kind,p,t,h,sea in self.roster_seen.values() if kind in FLEET+('Shipyard',) and self.now-t<80]
            pt=max(history)[1] if history else self.choose_recon(u)
            if dist(u['at'],pt)<10:pt=self.choose_recon(u)
        elif k=='Interceptor':
            pt=nearest(self.refs,self.home)['at'] if self.refs else self.home
        else:pt=self.ops.anchor if self.ops.sites else self.choose_recon(u)
        if dist(u['at'],pt)>7:self.move(u,pt,'advance')

    def attack(self,u,e):
        # The legacy car patrol occasionally picks a nearby aircraft.
        # A ground scout cannot shoot it. Keep moving to maintain sight.
        if u['kind']=='Scout' and (e.get('layer')==2 or self.ops.enemies.get(e['kind'],{}).get('air')):
            post=heading(e['at'],u['at'],11)
            if self.ops.accessible(u,post):self.move(u,post,'move')
            return
        super().attack(u,e)

    def ship_task(self,u):
        k=u['kind']
        stat=self.ops.stats[k]
        reach=stat['weapon']['range']
        candidates=[v for v in self.s['enemy'] if can_damage(stat,v,self.ops.enemies) and gap(u,v)<reach+6]
        if candidates:
            def distance(e):
                return (gap(u,e)-13*(e['kind'] in ('Refinery','Hauler','Airfield','Base'))-
                        (gridstrike.bonus(self,u,e) if self.grid_focus else 0))
            self.attack(u,min(candidates,key=distance))
            return
        if u.get('moving'):return
        port=self.ops.book['ports'][1-self.s['side']]
        goal=self.ops.anchor if self.ops.sites else self.anchor_mine['pad']
        if not sea_tile(self.ops.ground,goal):
            choices=[]
            for i in range(16):
                for d in (reach*.78,reach*.98,reach+5,reach+12):
                    p=self.ops.bounds([goal[0]+d*cos(pi*i/8),goal[1]+d*sin(pi*i/8)])
                    if sea_tile(self.ops.ground,p):choices.append(p)
            if not choices:
                # The strategic anchor can be outside even the cruiser's
                # range. Prefer a known coast target that we can hit.
                positions=[p for k,p,t,h in self.ops.sites.values()
                              if k in ('Refinery','Plant','Shipyard','Airfield','Factory','Base')]
                for target in positions+[goal]:
                    shore=approach_shore(self.s['map'],*map(round,target),*map(round,u['at']))
                    if not shore:continue
                    if dist(target,shore)<=reach+1:choices.append(shore)
                if not choices:
                    shore=approach_shore(self.s['map'],*map(round,goal),*map(round,u['at']))
                    if shore:choices.append(shore)
            goal=min(choices,key=lambda a:dist(goal,a)+dist(u['at'],a)*.19,default=port)
        if sea_tile(self.ops.ground,goal) and dist(u['at'],goal)>4:
            self.orders.append(dict(cmd='advance',units=[u['id']],at=goal))

    def protocols(self):
        begin=len(self.orders)
        super().protocols()
        for order in self.orders[begin:]:
            if order.get('cmd')!='support' or order.get('protocol')!='survey':continue
            if not self.proactive:
                self.orders.remove(order)
                continue
            probe=recon.objective(self,scan=True)
            if probe:
                intent,p,key=probe
                order['at']=p
                self.checked[key]=self.now
                self.last_broadcast=self.now
                self.lookout_count+=1
                self.intel_log('scan','survey',net.RECON[intent],[round(x) for x in p])
        if not self.proactive:return
        for u in self.live:
            if u.get('emp') or u.get('cooldown') or u.get('flight','ready')!='ready':continue
            k=u['kind']
            if k!='Sentinel':continue
            if self.now-self.last_broadcast<4:continue
            goal=recon.objective(self,u,scan=True)
            if not goal:continue
            intent,p,key=goal
            self.order(u,'use',at=p)
            self.last_broadcast=self.now
            self.checked[key]=self.now
            self.lookout_count+=1
            self.intel_log('scan',k,net.RECON[intent],[round(x) for x in p])

    def recon_unit(self,u):
        uid=u['id']
        danger=[v for v in self.dangerous if gap(u,v)<14 and v['kind'] in (
              'Rocket','Tank','Gunship','House','Bastion','Citadel','Turret','Hero','Gun','Skyguard','Sam','MCV')]
        prey=nearest([v for v in self.contacts if v['kind'] in ('Hauler','Engineer')],u['at'])
        if u['kind']=='Scout':
            # Fight alongside the opening column whenever meaningful targets are
            # in range. Scouting includes keeping a contested tile in vision.
            squad=sum(1 for v in self.army if gap(u,v)<15 and v['kind']!='Scout')
            soft=[v for v in self.contacts if v['kind'] in ('Rifle','Rocket','Engineer','Mortar','Skyguard','Sapper','Marksman','Scout') and gap(u,v)<10]
            if soft and (not danger or squad>=2) and hp(u)>.27:
                v=min(soft,key=lambda v:gap(u,v)+hp(v)*3-3*(v['kind']=='Rocket'))
                self.fight(u,v)
                return
            if not self.gale and not u.get('emp') and not u.get('cooldown') and self.ops.sites:
                spot=recon.objective(self,u,34.2,True)
                if spot and danger:
                    intent,point,key=spot
                    self.order(u,'use',at=point)
                    self.lookout_count+=1
                    self.checked[key]=self.now
                    self.move(u,heading(u['at'],nearest(danger,u['at'])['at'],-15),'move')
                    return
            if prey and not danger and gap(prey,u)<13 and hp(u)>.4:
                self.attack(u,prey)
                return
        if danger or self.now<self.scout_next.get(uid,0):
            if u['kind']=='Scout':self.sweep_car(u)
            else:
                retreat=nearest([v for v in self.army if v['id']!=uid and v['kind'] in ('Tank','Rocket','Gun','Skyguard')],u['at'])
                self.move(u,retreat['at'] if retreat else self.hub,'move')
            if danger:self.routes.pop(uid,None)
            return
        p=self.choose_recon(u)
        prey=nearest([v for v in self.contacts if v['kind'] in ('Hauler','Engineer')],u['at'])
        ready=not u.get('cooldown') and not u.get('emp')
        if u['kind']=='Scout' and ready:
            if not self.gale:
                target=recon.objective(self,u,34.2,True)
                if target:
                    intent,point,key=target
                    self.order(u,'use',at=point)
                    self.lookout_count+=1
                    self.checked[key]=self.now
                    self.intel_log('flare',uid,net.RECON[intent],[round(x) for x in point])
            elif prey and gap(prey,u)<15 or self.now<15:
                self.order(u,'use')
        if prey and gap(prey,u)<13 and hp(u)>.4 and can_damage(self.ops.stats[u['kind']],prey,self.ops.enemies):
            self.attack(u,prey)
        else:self.move(u,p,'move')

    def garrison(self,team):
        # A forward blockhouse is also a reserve, not a permanent sink for
        # the whole opening force. Release it after the front moves away.
        for h in self.live:
            if h['kind']!='House' or h.get('fort') or len(h.get('passengers',()))<3:continue
            hid=h['id']
            if any(gap(h,e)<29 for e in self.contacts):
                self.garrison_time[hid]=self.now
                continue
            if not self.push or self.scare or self.hold:continue
            if self.now-self.garrison_time.get(hid,35)<39 or self.now-self.release.get(hid,-99)<55:continue
            if self.mobile_value>1900 or self.mine_risk>.2:continue
            self.order(h,'use')
            self.release[hid]=self.now
            self.intel_log('sortie',hid,len(h['passengers']))
        return super().garrison(team)

    def combat(self):
        self.guard_response()
        if self.safety&LAND:self.take_ground()
        self.assign_cover()
        if self.safety&AIR_WING:self.manage_wing()
        self.batteries()
        self.commit_squad()
        self.diversion()
        super_army=self.army
        for u in self.live:
            k=u['kind']
            if u['id'] in self.used:continue
            if k in FIXED:self.air_task(u)
            elif k in FLEET and u.get('order')!='salvo':self.ship_task(u)
        workers=[e for e in self.contacts if e['kind'] in ('Engineer','Hauler')]
        fronts=[u for u in self.army if u['order'] not in ('crush','garrison','board','salvo','rush','dive')]
        landing=[v for v in self.contacts if v['kind']=='MCV' and
                 any(gap(v,r)<22 for r in self.core)]
        self.position_guard(fronts)
        if self.sentry:self.hold_outpost(fronts)
        if self.rescout:recon.investigate(self,fronts)
        self.breach_fire(fronts)
        self.move_column(fronts)
        for u in fronts:
            uid=u['id']
            k=u['kind']
            if uid in self.used:continue
            if landing and k in ('Rocket','Tank','Gunship','Turret','Sapper','Gun'):
                v=nearest(landing,u['at'])
                if gap(u,v)<25 and not u.get('emp'):
                    evade=self.ops.sidestep(self.s,u)
                    if evade:self.move(u,evade,'move')
                    elif can_damage(self.ops.stats[k],v,self.ops.enemies):self.attack(u,v)
                    else:continue
                    self.used.add(uid)
                    continue
            if k=='Scout' and self.proactive and self.ops.active and (self.overseas or self.hunted and self.now>=90):
                isolated=[v for v in self.ops.active if gap(u,v)<12 and v['kind']!='MCV' and
                          v['kind'] not in ('Turret','Citadel','Bastion') and can_damage(self.ops.stats[k],v,self.ops.enemies)]
                if isolated and not any(gap(u,e)<14 and (e['kind'] in TOWERS or e['kind'] in ('Rocket','Tank','Gunship','Hero')) for e in self.dangerous):
                    self.attack(u,nearest(isolated,u['at']))
                    self.used.add(uid)
                    continue
            if k=='Scout' and self.proactive and not self.big and not self.gale and self.now<18 and not self.immediate:
                # From a supporting position illuminate the route without
                # committing a vehicle beyond the opening infantry screen.
                if not u.get('cooldown') and not u.get('emp'):
                    pt=heading(u['at'],self.enemy,33)
                    self.order(u,'use',at=pt)
                    self.lookout_count+=1
                    self.intel_log('flare',uid,'approach',[round(x) for x in pt])
                continue
            if k=='Scout' and self.proactive and not self.overseas and (not self.scare or len(fronts)>7 or self.now<23):
                self.used.add(uid)
                self.recon_unit(u)
        if self.overseas and self.ops.sites:
            for u in fronts:
                if u['kind'] not in ('Gunship','Hero','Scout') or u['id'] in self.used or u.get('emp'):continue
                if self.ops.active:
                    targets=[v for v in self.ops.active if can_damage(self.ops.stats[u['kind']],v,self.ops.enemies)]
                    if targets:
                        self.attack(u,nearest(targets,u['at']))
                        self.used.add(u['id'])
                        continue
                if not u.get('engaged'):self.move(u,self.ops.anchor,'advance')
                self.used.add(u['id'])
        if self.proactive and self.intel_due and not self.scare and self.now>42 and not self.count['Scout'] and not self.ops.active and not self.overseas:
            spotter=next((u for u in fronts if u['kind']=='Gunship' and u['id'] not in self.used
                        and not u.get('engaged') and hp(u)>.4),None)
            if not spotter and len(fronts)>=7 and not self.remote and (self.dry_eyes>24 or self.stranded):
                spotter=next((u for u in fronts if u['kind']=='Rifle' and u['id'] not in self.used and not u.get('engaged')),None)
            if spotter:
                self.used.add(spotter['id'])
                self.recon_unit(spotter)
        if self.posture==3 and self.now<175 and self.forward<3 and not self.scare:
            for u in fronts:
                if u['kind'] not in ('Tank','Gunship','Rocket') or u['id'] in self.used or u.get('engaged'):continue
                if any(gap(u,e)<16 for e in self.dangerous):continue
                pt=self.anchor_mine['unload']
                if workers:pt=nearest(workers,u['at'])['at']
                if self.ops.accessible(u,pt):
                    self.used.add(u['id'])
                    self.move(u,pt)
        if not self.proactive or not self.big and not self.gale and self.now<18:self.cfg['raid']=0
        else:self.cfg['raid']=2
        self.army=[u for u in super_army if u['id'] not in self.used]
        super().combat()
        self.army=super_army
