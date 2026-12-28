"""Production choices and the opportunity cost of risking the last yard.

A plan only supplies preferences to the normal planner. Placement, power,
capability, reserves for a mine and immediate defence remain checked there.
"""
from math import fsum,tanh
OPENINGS=('free','secure','air','workshop','mixed','fleet','study','twin','picket')

class Allocation:
    def __init__(self,opening_plan='free',portfolio=0,**opts):
        super().__init__(**opts)
        self.portfolio=portfolio
        self.opening_plan=opening_plan
        self.investment='free'
        self.lead_line=None
        self.finance_time=None
        self.cover_flag=None
        self.cover_range=None
        self.escort_delay=None
        self.yard_order=None

    def can_expand_industry(self):
        # Price the whole commitment, not just the workshop. An enemy with
        # ships or an undefended coast can make an airfield more urgent.
        if self.anti_ship or self.naval_contact or self.sea_dominant or self.remote:return False
        p=self.ops.stats
        cost=sum(p[k]['cost']*n for k,n in (
            ('Factory',2),('Tank',3),('Airfield',1),('Gunship',1),('Plant',1),('Refinery',1)))
        return self.cash+min(800,18*self.stream)>=cost

    def maritime_window(self):
        # The patrol may leave immediately from a dock we already own.
        if not self.portfolio&2 or self.n('Shipyard') or self.transport!='auto':return True
        if not self.can_expand_industry() or self.overseas or self.fleet_risk>.28:return True
        return bool(self.count['Factory'] and (self.n('Tank')>=3 or self.any_yard>1 or
                    self.count['Factory']>=2 or self.now>95))

    def propose(self):
        if self.opening_plan!='auto':return self.opening_plan
        if self.portfolio&1 and self.can_expand_industry():return 'workshop'
        if self.model not in ('off',None):
            from helm_net import read_model
            planner=read_model(self.model).get('industry')
            if planner:
                return select(planner,context(self))
        return reference(self)

    def allocate(self):
        if self.cover_flag is None:
            self.cover_flag=self.cfg['escort_yard']
            self.cover_range=self.cfg['escort_range']
            self.escort_delay=self.cfg['escort_time']
        if self.finance_time is None and self.now>=15:
            self.investment=self.propose()
            if self.investment not in OPENINGS:raise ValueError(self.investment)
            self.finance_time=self.now
            self.explain('allocation',self.investment,self.cash,self.income)
        mode=self.investment
        if mode=='free':return
        c=self.cfg
        c.update(escort_yard=self.cover_flag,escort_range=self.cover_range,escort_time=self.escort_delay)
        # The last deployable yard cannot be replaced with cash alone. A
        # workshop is not enough while the new MCV cannot finish in time.
        if self.any_yard<2:
            replace=self.n('MCV') or self.count['Factory'] and self.cash>=3300
            opportunity=self.cash>=1750 or self.income>1 or self.pending['Refinery'] or self.mine_hint
            no_screen=self.local_force>self.mobile_value*.86 or self.shock>1500
            if no_screen or opportunity and not replace or self.now>84 or self.sea_dominant:
                c['escort_yard']=0
            elif replace or self.responses_safe():
                c['escort_range']=min(self.cover_range,29)
            else:
                c['escort_yard']=min(1,self.cover_flag)
                c['escort_range']=min(self.cover_range,18)
            if self.scare and self.crisis and self.wound>24 and self.refs:
                c['escort_yard']=min(1,self.cover_flag)
        self.yard_order=c['escort_yard']

    def responses_safe(self):
        return (self.income and self.cash<1250 and not self.enemy_static and not self.sea_dominant and
                (self.enemy_armor<700 and self.estimate['ground']<1600 and self.forward>=3))

    def opening_lane(self,plan,land):
        # Use only published prices, distances and our own opening force.
        # Pay for the first sortie or tank, not just the new building.
        if not self.portfolio&56 or not land or self.now>42 or self.s.get('blitz'):return
        if (self.down or self.scare or self.guard_alarm or self.mine_risk>.34
            or self.naval_contact or self.air_risk>.45 or self.n('Barracks')
            or self.n('Factory') or self.n('Airfield') or self.n('Shipyard')):
            self.lead_line=False
            return
        p=self.ops.stats
        if self.lead_line is None:
            self.lead_line=False
            # A late emergency inheritance should never postpone basic production.
            if self.now>10 or self.n('Refinery') or self.n('Plant'):return
            from math import hypot
            mid=hypot(self.enemy[0]-self.home[0],self.enemy[1]-self.home[1])*.5
            reserve=sum(p[k]['cost']for k in ('Refinery','Plant','Barracks','Turret'))+4*p['Wall']['cost']
            races=[]
            for bit,line,mobile in ((16,'Airfield','Gunship'),(32,'Factory','Tank')):
                if not self.portfolio&bit:continue
                bill=reserve+p[line]['cost']+p[mobile]['cost']
                if self.cash<bill:continue
                speed=p[mobile]['speed_strait' if self.big else 'speed_bay']
                eta=p[line]['seconds']+p[mobile]['seconds']+mid/speed
                # Retain armour in a close race for its ability to hold a position.
                races.append((eta+(2 if line=='Airfield' else 0),line,bill))
            if races:
                _,self.lead_line,price=min(races)
                self.explain('opening-lane',self.lead_line,price,self.cash)
            elif self.portfolio&8:
                self.lead_line='Refinery'
                self.explain('opening-lane','Refinery',p['Refinery']['cost']+p['Barracks']['cost'],self.cash)
        lead=self.lead_line
        if not lead:return
        if not self.n('Refinery'):
            plan.append('Refinery')
            return
        if lead=='Refinery' or self.no_site.get(lead,-1)>self.now:return
        # Site checks, research prerequisites, actual power and cash are still
        # checked by decide_build and buy. Leave again if the corridor closes.
        first='Gunship' if lead=='Airfield' else 'Tank'
        rest=p[lead]['cost']+p['Barracks']['cost']+p[first]['cost']
        if not self.n('Plant'):rest+=p['Plant']['cost']
        if self.cash<rest:
            self.lead_line=False
            self.explain('opening-cancel',lead,rest,self.cash)
            return
        if not self.n('Plant'):plan.append('Plant')
        plan.append(lead)

    def near_term(self,plan,land):
        mode=self.investment
        n=self.n
        if mode in ('free','secure') or not self.income or not self.count['Refinery'] or self.now>145:return
        if not land or self.down or self.naval_contact:return
        # A small first payment in an opening with only one stream must not
        # strand an airfield with no budget for the aircraft itself.
        forecast=self.cash+min(1250,17*self.stream)
        if forecast<1650 and not n('Factory') and not n('Airfield'):return
        if mode=='study':
            if self.scare or self.s['technology']>=2 or forecast<3450:return
            items=['Academy','Factory','Airfield']
        elif mode=='air':
            items=['Airfield','Barracks','Airfield','Factory']
            if self.airdenied and not self.anti_ship:items=['Factory','Academy','Airfield']
        elif mode=='picket':
            if self.now>57 or self.n('Airfield'):return
            items=['Airfield']
        elif mode=='twin':
            items=['Factory','Airfield','Barracks','Factory']
        elif mode=='workshop':
            items=['Factory','Airfield','Barracks','Factory']
        elif mode=='fleet':
            if not self.water or self.income<1:return
            items=['Shipyard','Airfield','Academy']
        else:
            # A quick second infantry producer if a better-funded opponent
            # has not yet shown a hard counter. Switch to combined arms early.
            items=['Barracks','Airfield','Factory','Airfield']
        target={'Barracks':1}
        for k in items:
            target[k]=target.get(k,0)+1
            if n(k)>=target[k] or forecast<self.ops.stats[k]['cost']+250:continue
            if k=='Factory' and n('Factory') and self.cash<5500:continue
            if k=='Airfield' and n('Airfield') and self.cash<4200:continue
            if k=='Barracks' and (forecast<3100 or self.anti_ship or self.sea_dominant):continue
            plan.append(k)

ARMS=('free','secure','air','workshop','mixed','twin','picket')
FEATURES=('wide','faction','other','east','starting','available','few','medium','funded','rich',
          'spent','army','defense','supply','balance','our_force','trade','active','prairie',
          'danger','scare','reserve','shield','control','spare_power','mobile','duration',
          'factory_budget','duplicate','reserve_budget','air_budget','transport','sight',
          'foe_armor','foe_foot','support','foe_tech','lost','pressure','screen','flight')

def context(b):
    import helm_net as net
    q=b.estimate
    money=b.s.get('starting_cash',4000)
    cash=b.cash
    x=[float(b.big),float(b.gale),float(b.s['enemy_faction']=='gale'),float(b.s['side']),
       (money-4000)/29000,cash/17000,float(money<5150),float(5150<=money<9500),float(9500<=money<16000),
       float(money>=16000),q['spent']/4300,q['ground']/2000,q['fort']/850,b.supply/2,
       (cash-q['bank'])/5000,b.mobile_value/3200,(b.wealth['kills']-b.wealth['losses'])/4,
       len(b.ops.sites)/3,b.forward/5,b.local_force/2200,float(b.scare),len(b.cover)/6,b.garrisoned/4,
       b.income/2,b.spare_power/22,q['mobile'],b.now/30,float(cash>=2450),float(cash>=8200),
       float(cash>=1000),float(cash>=1680),float(b.overseas),b.sight,b.enemy_armor/1200,b.enemy_foot/1200,
       float(b.count['Scout']),b.production['Academy'],b.shock/1600,float(b.posture==0),float(b.posture==1),float(b.posture==4)]
    assert len(x)==len(FEATURES)
    return [round(net.saturate(z),6) for z in x]

def reference(b):
    if b.cash<2300:return 'free'
    if b.airdenied or b.cash>=9800:return 'workshop'
    return 'air' if b.big or b.estimate['ground']>=1100 else 'secure'

def scores(m,x,arms=ARMS,features=FEATURES):
    if tuple(m['features'])!=features or tuple(m['arms'])!=arms:raise ValueError('industry model schema')
    result=[0.]*len(arms)
    for row in m['ensemble']:
        hidden=[tanh(b+fsum(a*p for a,p in zip(w,x))) for w,b in zip(row['w'],row['b'])]
        for k,(head,c) in enumerate(zip(row['v'],row['c'])):
            result[k]+=(c+fsum(a*p for a,p in zip(head,hidden)))/len(m['ensemble'])
    return result

def select(m,x):
    values=scores(m,x)
    values[0]+=m.get('margin',0.)
    return ARMS[max(range(len(ARMS)),key=values.__getitem__)]
