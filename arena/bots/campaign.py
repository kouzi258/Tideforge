"""Reinvestment under attrition, and combined-arms attacks on entrenched positions."""
from math import dist,exp
from Phoenix import heading,gap,hp,nearest
from operations import can_damage

WEAPONS=('Mortar','Bombard','Gun','Barrage')
SCREEN=('Rifle','Tank','Rocket','Siege','Skyguard','Marksman','Sapper','Flak','Warden')
POINTS=('Base','Barracks','Refinery','Plant','Factory','Airfield','Academy','Lab','Orbital','Pulse',
        'Turret','Citadel','Bastion','Sam','House')
class Campaign:
    def __init__(self,capital=0,formation=0,**opts):
        super().__init__(**opts)
        self.capital=capital
        self.formation=formation
        self.funded=False
        self.hard_reserve=0
        self.super_fund=False
        self.assault_at=None
        self.assault_since=-1000.
        self.column_until=-1000.
        self.formation_goal=None
        self.last_blind=-1000.
        self.secure_since=0.
        self.last_attack_call=-1000.
        self.previous_goal=None
        self.siege_seen=-1000.
        self.last_shock=-1000.
        self.reinvestment=None

    def finance(self):
        self.hard_reserve=0
        self.super_fund=False
        self.funded=False
        if self.scare or self.down or self.hold and self.local_force>=950 or self.wound>50:
            self.secure_since=self.now
        if self.shock>1600:self.last_shock=self.now
        if self.fort_line or self.airdenied or self.reading['Turret']>.36:self.siege_seen=self.now
        if not self.capital or not self.income or not self.bases or self.now<69:return
        if self.scare or self.down or self.wound>50 or self.now-self.secure_since<4:return
        if self.hold and self.local_force>=800 or self.naval_contact and not self.n('Mariner'):return
        self.funded=True
        # Stop treating free cash after each delivery as a new infantry budget.
        # A new expansion, a tech step and long-range fire are alternative uses.
        self.super_fund=(self.capital>=2 and self.s['technology']==3 and self.count['Lab'] and
                  not self.n('Orbital') and self.income>=2 and self.now>240 and
                  (self.now-self.siege_seen<85 or self.now>420) and self.now-self.last_shock>13 and
                  self.no_site.get('Orbital',-1)<self.now and not self.overseas)

    def reinvest(self,keep):
        if not self.funded:return keep
        label=None
        if self.super_fund:
            keep=max(keep,self.ops.stats['Orbital']['cost'])
            label='Orbital'
        elif self.mine_hint and self.income==1 and not self.pending['Refinery'] and self.now>86:
            keep=max(keep,2500)
            label='Refinery'
        elif self.reserve_target and self.reserve_target[0] in ('Academy','Factory','Lab','Refinery','Airfield'):
            label,price=self.reserve_target
            keep=max(price,keep)
        elif self.capital>=2 and self.now-self.siege_seen<65 and self.count['Factory'] and self.income>=2:
            if self.s['technology']>=3 and not self.n('Bombard'):
                keep=max(keep,2090)
                label='Bombard'
            elif self.s['technology']>=2 and not self.n('Gun') and not self.n('Bombard'):
                keep=max(keep,1180)
                label='Gun'
        if label and (self.capital>=2 or self.income<2 or label=='Academy'):
            if label!=self.reinvestment:
                self.intel_log('save',label,keep)
            self.reinvestment=label
            self.hard_reserve=keep
        else:self.reinvestment=None
        return keep

    def charge_floor(self,producer,picks,keep):
        if not self.hard_reserve:return keep
        # The protected reserve belongs to the selected purchase only. A
        # fresh confirmed threat can interrupt it on the next planning step.
        if self.reinvestment in picks[:1]:return 0
        if picks[0] in ('Mariner','Skyguard','Interceptor','Seeker') and (
              self.naval_contact or self.air_risk>.44) and not self.n(picks[0]):return keep
        if picks[0] in ('MCV','Hauler'):return keep
        return max(keep,self.hard_reserve)

    def move_column(self,fronts):
        if not self.formation or self.now<86 or self.scare or self.down or self.sea_dominant:return
        now=self.now
        if now-self.siege_seen>94 and not self.fort_line and now-self.last_shock>35:return
        units=[u for u in fronts if u['kind'] in WEAPONS+SCREEN and not u.get('emp') and
               not u.get('engaged') and u['id'] not in self.used and not u.get('aboard') and
               not u.get('order') in ('garrison','board','rush','salvo','ground')]
        if not units:return
        goals=[]
        for i,(k,p,t,sea) in self.ops.sites.items():
            if k not in POINTS or sea or now-t>153 or not self.ops.on_land(p):continue
            priority=23 if k in ('Turret','Bastion','Citadel','House') else 11 if k in ('Factory','Plant','Refinery') else 6
            goals.append((.13*dist(p,self.hub)-priority+.16*(now-t),p))
        if not goals:return
        goal=min(goals)[1]
        if dist(self.hub,goal)<43:return
        path=[u for u in units if self.ops.accessible(u,goal)]
        if not path:return
        current=[u for u in path if dist(u['at'],goal)<72]
        # A vehicle or mortar in contact continues firing. Infantry provide
        # sight and AA slightly ahead of the long-range battery.
        guns=[u for u in path if u['kind'] in WEAPONS]
        if self.formation==1 and not guns:return
        regroup=heading(goal,self.hub,min(58,self.span*.36))
        if not self.ops.on_land(regroup):
            for d in (46,34,27):
                p=heading(goal,self.hub,d)
                if self.ops.on_land(p):regroup=p;break
            else:return
        if self.formation_goal is None or dist(goal,self.formation_goal)>32:
            self.formation_goal=goal
            self.assault_since=now
        if now>self.column_until:
            if len(current)>=7 or len(current)>=4 and any(u['kind'] in WEAPONS for u in current) or (
                    current and now-self.assault_since>43):
                self.column_until=now+34
                self.assault_since=self.column_until
                self.intel_log('assault',len(current),[round(v) for v in goal])
        for u in path:
            p=u['at']
            k=u['kind']
            d=dist(p,goal)
            if d<12 or any(gap(v,u)<12 for v in self.dangerous):continue
            if k in WEAPONS:
                reach=self.ops.stats[k]['weapon']['range']
                post=heading(goal,self.hub,max(10,reach-1.8))
                if not self.ops.accessible(u,post):continue
                if d<reach and now-self.last_blind>1.2:
                    # Single shot on recently scouted positions only,
                    # delegated to batteries() with the friendly-fire check.
                    continue
            elif now>self.column_until and d>39:
                post=regroup
                if d<71 and dist(p,post)<13:
                    post=p
            elif guns and d>25:
                cannon=nearest(guns,p)
                if dist(cannon['at'],goal)-d>28 and now>self.column_until and d>18:post=p
                else:continue
            else:continue
            if not self.ops.accessible(u,post):continue
            if dist(p,post)>2.5:
                self.move(u,post,'advance')
            elif u.get('moving') and u.get('order')!='hold':
                self.orders.append(dict(cmd='hold',units=[u['id']]))
            self.used.add(u['id'])
