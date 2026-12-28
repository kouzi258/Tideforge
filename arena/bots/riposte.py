"""Short, reversible responses to a loss of initiative. Triggers and action
values use the seat's observations, including the same information in live games."""
from math import dist
from Phoenix import heading,hp,gap
from operations import can_damage
import helm_net as net
from options8 import scores
from botkit import data,sites

ARMS=('assess','raid','brace','withdraw','reinvest','force','switch')
FEATURES=net.FEATURES[:62]+('threat_ratio','losses','yard_hp','top_liquid','local_units',
                              'reserve_power','isolated','active_mines','support_range','home_risk')
def features(b,power):
    # Exclude the preceding option id: a midgame handoff has no preceding
    # option, and it must not become a proxy for a training episode.
    values=net.encode(b)[:62]
    houses=[u for u in b.live if u['kind']=='House']
    yard=[u for u in b.live if u['kind'] in ('MCV','Base')]
    revenue=max([u.get('sale_value',0) for u in b.live if b.sellable(u)]+[0])
    raw=[(b.local_force+350)/(power+500),b.wealth['losses']/16,min([hp(u) for u in yard]+[1]),
         revenue/1400,len(b.cover)/6,b.spare_power/32,float(not b.any_yard and not b.count['Factory']),
         b.income/2,min([dist(v['at'],b.hub) for v in houses]+[b.span])/b.span,
         sum(hp(u)<.6 for u in b.core)/3]
    return [round(net.saturate(v),6) for v in values+raw]

class Riposte:
    def __init__(self,comeback='auto',sale_policy=0,**opts):
        super().__init__(**opts)
        self.comeback=comeback
        self.sale_policy=sale_policy
        self.reply='assess'
        self.reply_until=-100.
        self.check_debt=0.
        self.reply_start=-1000.
        self.replies=0
        self.alert_since=None
        self.break_estimate=None
        self.refitted=False
        self.proc_alarm=False

    def select_response(self,x):
        if self.comeback!='auto':return self.comeback
        if self.model in (None,'off'):return 'assess'
        model=net.read_model(self.model).get('comeback')
        if not model:return 'assess'
        y=scores(model,x,ARMS,FEATURES)
        y[0]+=model.get('margin',0.)
        self.break_estimate=[round(q,4) for q in y]
        return ARMS[max(range(len(y)),key=y.__getitem__)]

    def reconsider(self):
        if self.reply!='assess' and self.now>=self.reply_until:
            self.reply='assess'
            self.next_choice=self.now
        if self.comeback=='off' or self.now<self.check_debt or self.now<54:return
        self.check_debt=self.now+2
        me=self.wealth
        q=self.estimate
        power=sum(self.ops.stats[u['kind']]['cost']*(.26+.74*hp(u)) for u in self.army
                  if u['kind'] in self.ops.stats)+280*self.garrisoned
        their=q['ground']+q['planes']+q['ships']
        contact=(self.air_risk>.5 or self.fleet_risk>.5 or self.scare or self.shock>750
                 or self.wound or len(self.ops.sites)>0)
        routed=(their>max(power*1.27,power+620) or self.local_force>power+420)
        attrition=(me['losses']>=me['kills']+3 and (self.cash<3600 or self.scare))
        gap_cash=(q['earned']>me['earned']+680 and me['earned']<q['earned']*.81 and
                  (self.income<2 or self.scare))
        weak=(power<1700 and self.now>62 and self.income<=1 and me['losses']>=2 and self.cash<2400)
        severe=(self.down or not self.any_yard or self.shock>2200 or
                self.wound>100 and self.local_force>850 or self.scare and self.local_force>power+900)
        signal=(severe or contact and (routed or attrition or gap_cash or weak))
        if not signal:
            self.alert_since=None
            return
        if self.alert_since is None:self.alert_since=self.now
        if not severe and self.now-self.alert_since<3:return
        x=features(self,power)
        action=self.select_response(x)
        self.replies+=1
        self.reply=action
        self.reply_start=self.now
        self.reply_until=self.now+(54 if action in ('withdraw','reinvest','switch') else 37)
        self.check_debt=self.reply_until+24
        self.alert_since=None
        self.refitted=False
        self.proc_alarm=False
        self.explain('response',action,round(power),round(their),round(q['earned']),me['earned'],self.break_estimate)

    def map_orders(self):
        self.reconsider()
        mode=self.reply
        if mode!='assess':
            if mode=='raid':
                self.posture,self.intent=3,1
            elif mode=='brace':
                self.posture,self.intent=1,3
            elif mode in ('withdraw','reinvest'):
                self.posture,self.intent=2,1
            elif mode=='force':
                self.posture,self.intent=0,0
            elif mode=='switch':
                self.posture,self.intent=4,0
        super().map_orders()
        if mode=='brace':
            self.cfg.update(guard=12,cover_seconds=120,quarters=2,escort_yard=0)
        elif mode=='force':
            self.cfg.update(guard=1,cover_seconds=4,policy=1)
        elif mode=='withdraw':
            self.cfg.update(escort_yard=0)
        elif mode=='reinvest':
            self.cfg.update(eco=0,recycle=2,engineer=3)

    def sellable(self,u):
        if not super().sellable(u):return False
        if not self.sale_policy:return True
        k=u['kind']
        if k=='Plant':
            # A queued airport, the defense lane, a base in transit and
            # our actual protocol all matter before declaring power spare.
            spare=self.wealth['power']-self.wealth['used']
            plant=self.ops.stats['Plant']['power']+15*int('grid'in self.s['protocols']['learned'])
            future=sum(min(0,self.ops.stats[t]['power'])*amount for t,amount in self.pending.items() if t in self.ops.stats)
            future+=sum(min(0,self.ops.stats[v['kind']]['power']) for v in self.own if not v['ready'] and v['kind'] in self.ops.stats)
            loss=plant+len(self.packing)*self.ops.stats['Base']['power']
            if spare+future<loss:return False
        if self.commitment and self.commitment.get('aim'):
            producer=self.ops.stats[self.commitment['aim']]['factory']
            if k==producer and self.count[k]<=1:return False
        return True

    def target_producer(self,need):
        v=self.ops.stats[need]
        # Unfinished structures are already in count, but do not unlock
        # their units. Selling for a unit is only safe once every required
        # building is live and will still be ours after this batch.
        if not self.s.get('blitz') and any(not any(
                b['kind']==kind and b.get('ready') and b['id'] not in self.sold
                for b in self.live) for kind in v['requires']):return
        if need!='MCV' and self.wealth['pop']+self.wealth['reserved']>=data('constants')['population']:return
        if need=='Engineer' and (self.commitment or self.stream and
                                (not self.target_house or self.scare or self.cash+8*self.stream>=v['cost'])):return
        for u in self.live:
            if u['kind']!=v['factory'] or u.get('queue') or u.get('emp') or u['id'] in self.sold:continue
            if need=='Refinery' and not sites('Refinery',u['at'],radius=48,limit=1):continue
            if need=='Hauler' and u.get('worker'):continue
            if v.get('airfield_slot') and u.get('occupied_slots',0)>=data('constants')['hangar_slots']:continue
            return u

    def salvage(self):
        # Sell only if one transaction immediately restores a specified
        # capability. Preserve the final production channel and staffed mines.
        if self.refitted or self.s['holdings']<=2 or self.packing:return False
        if self.now-self.last_liquidation<3:return False
        need=None
        if not self.any_yard and self.count['Factory'] and not self.pending['MCV']:need='MCV'
        elif self.down and self.refs and not self.n('Hauler'):need='Hauler'
        elif self.down and self.bases and not self.refs and not self.pending['Refinery']:need='Refinery'
        elif self.count['Barracks'] and not self.n('Engineer') and self.cash<460:need='Engineer'
        elif self.anti_ship and self.count['Airfield'] and not self.n('Mariner'):need='Mariner'
        if not need:return False
        d=self.ops.stats[need]['cost']-self.cash
        if d<=0:return False
        if self.sale_policy>=2:
            producer=self.target_producer(need)
            if not producer:return False
        production=('Factory','Barracks','Airfield','Shipyard')
        allowed=production+('Turret','Bastion','Sam','Citadel','Plant')
        eligible=[u for u in self.live if u['kind'] in allowed and self.sellable(u) and u['id'] not in self.sold
                  and (u['kind'] not in production or self.count[u['kind']]>1) and u['sale_value']>=d
                  and (u['kind']!='Sam' or self.air_risk<.35 or self.count['Sam']>1)
                  and (not self.scare or not any(gap(u,e)<16 for e in self.contacts))]
        if self.sale_policy>=2:eligible=[u for u in eligible if u['id']!=producer['id']]
        if not eligible:return False
        u=min(eligible,key=lambda u:(u['sale_value']*hp(u),u['id']))
        self.order(u,'sell')
        self.sold.add(u['id'])
        self.explain('sell-convert',u['kind'],u['sale_value'],need)
        if self.sale_policy>=2:
            # Sales credit cash before the next order in the same batch.
            # trainable is still the pre-sale list, so use checked facts
            # about the producer and capacity above, then ask the referee.
            self.order(producer,'train',kind=need)
            self.cash+=u['sale_value']-self.ops.stats[need]['cost']
            self.pending[need]+=1
            self.recruited[need]+=1
            self.explain('rescue-order',need,producer['id'])
        self.last_liquidation=self.now
        self.refitted=True
        return True

    def economy(self):
        if self.reply=='reinvest' and self.salvage():return
        super().economy()

    def near_term(self,plan,land):
        if self.reply=='switch' and land and self.income and self.cash+12*self.stream>=1700:
            if not self.n('Airfield') and not self.airdenied:plan.append('Airfield')
            elif not self.n('Factory') and self.airdenied:plan.append('Factory')
        super().near_term(plan,land)

    def screen_point(self):
        core=self.refs or self.bases
        if not core:return None
        p=min(core,key=lambda v:dist(v['at'],self.danger or self.enemy))['at']
        candidates=[v for v in self.live if v['kind'] in ('Bastion','House','Turret','Citadel') and dist(v['at'],p)<28]
        return (min(candidates,key=lambda v:dist(v['at'],p))['at'] if candidates
                else heading(p,self.danger if self.hotspots else self.enemy,6))

    def commit_squad(self):
        mode=self.reply
        if mode not in ('raid','brace','force'):return
        force=mode=='force'
        if mode=='brace':
            target=self.screen_point()
            if not target:return
        else:
            # Attack last confirmed infrastructure, then return to normal
            # reconnaissance if the source of that information goes stale.
            spots=[(k,p,t) for k,p,t,h in self.ops.sites.values()
                   if self.now-t<105 and k in ('Refinery','Factory','Base','Airfield','Barracks','Plant','Shipyard')]
            if not spots:return
            favored=('Factory','Barracks','Airfield') if force else ('Refinery','Plant')
            target=min(spots,key=lambda v:dist(v[1],self.hub)+.25*(self.now-v[2])-64*(v[0] in favored))[1]
        eligible=[u for u in self.army if u['id'] not in self.used and u['kind'] in
          ('Tank','Rifle','Rocket','Mortar','Scout','Gunship','Gun','Skyguard','Sapper','Flak','Marksman','Hero')
          and u.get('order') not in ('rush','crush','board','garrison','dive','salvo') and not u.get('aboard')
          and not u.get('emp') and not u.get('engaged') and self.ops.accessible(u,target)]
        if mode=='raid':
            eligible=[u for u in eligible if u['kind'] in ('Scout','Tank','Gunship','Rocket','Sapper','Hero')]
            eligible=sorted(eligible,key=lambda u:dist(u['at'],target)-9*(u['kind']=='Scout'))[:3]
        for u in eligible:
            if mode=='brace' and dist(u['at'],target)>53:continue
            if any(gap(u,e)<10 and can_damage(self.ops.stats[u['kind']],e,self.ops.enemies) for e in self.contacts):continue
            if dist(u['at'],target)>5:self.move(u,target,'advance')
            self.used.add(u['id'])
