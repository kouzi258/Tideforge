"""Seat-local procurement decisions, in units of money and seconds.

The value head compares time-limited plans. A reservation always names a real
purchase and can be released on contact. Player names, strategy ids, unseen
inventories and world queries are not inputs.
"""
from math import dist
import helm_net, outlook
from options8 import scores

ARMS=('normal','counter','column','wing','recon','expand')
BASIC=('Rifle','Rocket')
AEROPLANES=('Mariner','Interceptor','Bomber','Seeker')
PRODUCERS=('Factory','Airfield','Shipyard','Barracks')
FEATURES=outlook.FEATURES+tuple('risk_'+k for k in outlook.CHANNELS)+(
    'rifles','rockets','basic_cost','recent_spend','recent_losses','local_defenders','sight_gap',
    'tanks','technology_queue','ore_hint','out_of_reach','attack_air','heavy_navy',
    'island','available_air_slot','workshop_budget','airfield_budget','shortage')

def context(b,x):
    n=b.n
    a=[b.prediction.get(k,0.) for k in outlook.CHANNELS]
    a.extend([n('Rifle')/9,n('Rocket')/9,b.line_value/2800,b.line_paid/2050,b.line_lost/1740,
              len(b.cover)/6,b.dry_eyes/60,n('Tank')/4,float(bool(b.pending['Academy'] or b.pending['Lab'])),
              float(bool(b.mine_hint)),float(b.stranded or b.overseas),b.air_count/4,
              b.reading['Carrier']+b.reading['Cruiser'],float(b.n('Shipyard')>0),
              float(any(u['kind']=='Airfield' and u.get('occupied_slots',0)<5 for u in b.live)),
              float(b.cash>=2500),float(b.cash>=1600),float(b.down)])
    result=x+[round(helm_net.saturate(i),6) for i in a]
    assert len(result)==len(FEATURES)
    return result

class Procurement:
    def __init__(self,purchase='auto',forecast=True,fleet_cover=0,**opts):
        super().__init__(**opts)
        self.fleet_cover=fleet_cover
        self.fleet_reserve=0
        self.purchase=purchase
        self.forecast=forecast
        self.prediction={}
        self.projection_at=-1000.
        self.budget_plan='normal'
        self.goal_unit=None
        self.payment=None
        self.quote_at=-1000.
        self.purchase_until=0.
        self.order_signal=0
        self.purchases=[]
        self.casualties=[]
        self.line_alive={}
        self.line_value=0
        self.line_paid=0
        self.line_lost=0
        self.foot_paid=0
        self.review_count=0
        self.delay_count=0
        self.last_defer=-100.
        self.last_quote=None
        self.last_funded=None
        self.last_payment=-100.
        self.price_events=[]

    def capital_log(self,action,*fields):
        if len(self.price_events)<230:
            self.price_events.append([self.now,action,*fields])
        if action in ('plan','pay','defer','lost-line'):
            self.explain('budget-'+action,*fields)

    def track_line(self):
        # An embarked or garrisoned unit is alive. Storing only unit ids also
        # permits an exact continuation after saving and loading.
        live={u['id']:self.ops.stats[u['kind']]['cost'] for u in self.own if u['kind'] in BASIC}
        lost=sum(value for uid,value in self.line_alive.items() if uid not in live)
        if lost:
            self.casualties.append((self.now,lost))
        self.line_alive=live
        self.casualties=[z for z in self.casualties if self.now-z[0]<40]
        self.purchases=[z for z in self.purchases if self.now-z[0]<50]
        self.line_value=sum(self.n(k)*self.ops.stats[k]['cost'] for k in BASIC)
        self.line_paid=sum(v for _,v in self.purchases)
        self.line_lost=sum(v for _,v in self.casualties)

    def economic_signal(self):
        return (int(self.scare)+2*int(self.attack_fleet())+4*int(self.air_count>=1.3)+
                8*int(self.fort_line)+16*int(self.overseas or self.stranded)+
                32*int(self.line_lost>=840)+64*int(self.mine_risk>.7))

    def attack_fleet(self):
        e=self.reading
        return e['Cruiser']>.16 or e['Carrier']>.16 or e['Frigate']>.93 or e['Sub']>.4

    def analysis_due(self):
        return self.now-self.projection_at>=10

    def forecast_contact(self,x):
        self.projection_at=self.now
        if not self.forecast or self.model in (None,'off'):return
        net=helm_net.read_model(self.model).get('outlook')
        if net:self.prediction=outlook.predict(net,x)

    def select_budget(self,x):
        if self.purchase!='auto':return self.purchase
        if self.model not in (None,'off'):
            net=helm_net.read_model(self.model).get('procurement')
            if net:
                values=scores(net,x,ARMS,FEATURES)
                values[0]+=net.get('margin',0)
                self.last_quote=[round(i,4) for i in values]
                return ARMS[max(range(len(ARMS)),key=values.__getitem__)]
        return 'normal'

    def review_investment(self):
        if self.s.get('blitz'):return
        if self.purchase=='off':
            if self.forecast and self.analysis_due() and self.now>=28:self.forecast_contact(outlook.observation(self))
            return
        self.track_line()
        if self.now<28:return
        signal=self.economic_signal()
        refresh=self.now>=self.purchase_until or (
            (signal & ~self.order_signal) and self.now-self.quote_at>=9)
        if self.analysis_due() or refresh:
            x=outlook.observation(self)
            self.forecast_contact(x)
        if self.down or not self.income or not (self.bases or self.count['Factory'] or self.count['Airfield']):
            self.payment=None
            self.goal_unit=None
            self.purchase_until=self.now
            return
        if refresh:
            old=self.budget_plan
            mode=self.select_budget(context(self,x))
            if mode not in ARMS:raise ValueError('Unknown production plan')
            self.budget_plan=mode
            self.order_signal=signal
            self.quote_at=self.now
            self.review_count+=1
            self.purchase_until=self.now+(34 if self.now<130 else 48)
            if old!=mode or self.review_count==1:
                self.capital_log('plan',mode,self.cash,signal,self.last_quote)
        self.goal_unit,self.payment=self.purchase_goal()
        if self.payment and self.payment!=self.last_funded:
            self.capital_log('aim',self.payment,self.goal_unit,self.cash)
        self.last_funded=self.payment
        if self.budget_plan=='expand' and not self.scare and self.income<3:
            self.do_expand=True
        if self.budget_plan=='recon' and self.proactive and self.need_eyes:
            self.intel_due=True

    def surface_emergency(self):
        """Price the first useful response to a capital ship, not a transport.
        A recent submarine can still force a sonar sortie. No opponent roster
        lookup is used beyond contacts the player has actually received.
        """
        self.fleet_reserve=0
        if (not self.fleet_cover or self.down or not self.income or self.n('Mariner')
                or self.purchase=='off' or self.s.get('blitz') or self.shift_plan or self.commitment):
            return False
        recent={kind for kind,at,t,hp,wet in self.roster_seen.values() if self.now-t<=38}
        target=bool(recent&{'Cruiser','Carrier'})
        # An empty transport or a shipyard alone does not justify technology.
        advance=(self.fleet_cover>=2 and not self.n('Academy') and self.income>=2 and
                 'Shipyard' in recent and bool(recent&{'Sub','Frigate'}) and
                 (self.mobile_value>=1250 or self.cash>=4350))
        if not (target or advance):return False
        n=self.n
        stats=self.ops.stats
        producer='Airfield'
        # Do not pay for a promised runway on a sea-only outpost.
        live_slot=any(v['kind']==producer and v.get('occupied_slots',0)<5 for v in self.live)
        airport=n(producer) and (live_slot or self.pending[producer] or
             any(v['kind']==producer and not v['ready'] for v in self.own))
        if not airport and not (self.bases and self.land_access()):return False
        if not n('Academy'):
            if not self.count['Refinery'] or not self.bases:return False
            bill='Academy'
        elif not airport:
            bill=producer
        else:
            if not target:return False
            bill='Mariner'
        if stats[bill]['factory']=='Base':
            if self.no_site.get(bill,0)>self.now:return False
            if self.industrial()+stats[bill]['power']<0:
                if self.pending['Plant']:return False
                bill='Plant'
        price=stats[bill]['cost']
        flow=max(0,self.stream)
        if price>self.cash+flow*(51 if target else 26):return False
        wait=0
        if bill=='Mariner':
            # While prerequisites are building, reserve only the portion
            # unlikely to arrive through ordinary mining before completion.
            wait=max([stats[q['kind']]['seconds']*(1-q['progress']) for v in self.bases
                      for q in v['queue'] if q['kind'] in ('Academy','Airfield')]+[0])
        self.fleet_reserve=max(0,price-int(max(0,wait-6)*min(50,flow)*.70))
        self.goal_unit,self.payment='Mariner',bill
        if self.fleet_reserve:self.do_expand=False
        return True

    def fleet_spending(self,k):
        if not self.fleet_reserve or k==self.payment:return True
        if self.cash-self.ops.stats[k]['cost']>=self.fleet_reserve:return True
        if k=='Seeker' and self.submarine and not self.n(k):return True
        if k in ('Skyguard','Sam','Flak','Interceptor') and self.air_risk>.39 and not self.aa_committed():return True
        if k=='Hauler' and (self.down or self.n(k)<self.n('Refinery')):return True
        if k=='MCV' and not self.any_yard:return True
        if k=='Plant' and self.industrial()<0:return True
        if (k in ('Turret','Wall') and self.guard_alarm and not self.n('Turret')):return True
        if k in BASIC and self.crisis_supply(k) and self.n(k)<3:return True
        return False

    def desired_counter(self):
        n=self.n
        tech=self.s['technology']
        # First cover threats a rifle or rocket team cannot reach.
        if self.attack_fleet():
            if self.submarine and n('Seeker')<2:return 'Seeker'
            if self.surface and n('Mariner')<min(5,2+int(self.estimate['ships']/1900)):return 'Mariner'
        if self.air_risk>.42 and self.aa_committed()<self.aa_budget:
            if n('Airfield') and self.air_count>1.4:return 'Interceptor'
            if n('Factory') and (not n('Barracks') or self.local_force<700):return 'Flak'
            return 'Skyguard'
        if self.overseas or self.stranded:
            return 'Gunship' if not self.airdenied else ('Cruiser' if self.water else 'Gun')
        if self.fort_line or (self.enemy_static and self.line_lost>=630):
            if tech>=3 and n('Bombard')<2:return 'Bombard'
            if n('Factory') and (tech>=2 or self.income>=2 or self.cash>3000):return 'Gun'
            if self.airdenied or tech>=2:return 'Mortar'
            return 'Gunship'
        if self.enemy_armor>1100:
            return 'Tank' if self.airdenied or n('Factory') else 'Gunship'
        if self.enemy_foot>610:
            if tech>=2 and (not n('Marksman') or not n('Factory')):return 'Marksman'
            if n('Factory') and n('Scout')<2:return 'Scout'
            return 'Tank'
        if self.mine_hint and self.income<2 and not self.hold:return 'Refinery'
        if self.airdenied or self.n('Factory'):return 'Tank'
        if not n('Airfield') and self.cash<800 and not self.line_paid:return None
        return 'Gunship'

    def choose_unit(self):
        n=self.n
        mode=self.budget_plan
        if mode=='normal':return None
        if not self.any_yard and n('Factory') and not n('MCV'):return 'MCV'
        if self.attack_fleet() or self.air_risk>.56 and self.aa_committed()<self.aa_budget:
            return self.desired_counter()
        if mode=='counter':return self.desired_counter()
        if mode=='column':
            if self.s['technology']>=3 and self.enemy_static and n('Bombard')<2:return 'Bombard'
            if self.fort_line and (n('Tank') or self.s['technology']>=2) and n('Gun')<3:return 'Gun'
            if self.enemy_foot>600 and not n('Scout') and n('Factory'):return 'Scout'
            if n('Tank')<6:return 'Tank'
        if mode=='wing':
            if self.airdenied and not self.overseas:return self.desired_counter()
            if self.s['technology']>=3 and n('Gunship') and not n('Bomber'):return 'Bomber'
            if n('Gunship')<6:return 'Gunship'
        if mode=='recon':
            if self.proactive and self.need_eyes:
                if n('Airfield') and self.s['technology']>=2 and not n('Sentinel'):return 'Sentinel'
                if not n('Scout') and (n('Factory') or self.cash>2250):return 'Scout'
            if self.supply<2 and not n('Engineer') and self.recruited['Engineer']<5:return 'Engineer'
            if self.hunted and not self.airdenied and not n('Gunship'):return 'Gunship'
        if mode=='expand':
            if self.mine_hint and not self.pending['Refinery']:return 'Refinery'
            if self.income>=2 and self.s['technology']<2 and not n('Academy'):return 'Academy'
        return None

    def purchase_goal(self):
        goal=self.choose_unit()
        if not goal:return None,None
        n=self.n
        stats=self.ops.stats
        spec=stats[goal]
        factory=spec['factory']
        if factory=='Base' and n(goal) and goal!='Refinery':return None,None
        if factory!='Base' and self.pending[goal]:return None,None
        if factory=='Base':
            if self.pending[goal] or not self.bases:return None,None
            pay=goal
        else:
            pay=goal
            if not n(factory):
                pay=factory
            elif spec.get('airfield_slot') and not any(u['kind']=='Airfield' and
                    u.get('occupied_slots',0)<5 for u in self.live):
                if self.pending['Airfield'] or self.cash<3600:return None,None
                pay='Airfield'
            else:
                for req in spec['requires']:
                    if not n(req):
                        pay=req
                        break
        if stats[pay]['factory']=='Base':
            if not self.bases or self.no_site.get(pay,-1)>self.now:return None,None
            if pay=='Shipyard' and not self.water:return None,None
            if stats[pay].get('placement')=='land' and not (
                    any(self.ops.on_land(u['at']) for u in self.bases+self.refs) or self.land_access()):
                return None,None
            if pay in ('Academy','Lab') and self.scare and self.mobile_value<1450:return None,None
            if any(not self.count[k] for k in stats[pay]['requires']):return None,None
            if self.industrial()+stats[pay]['power']<0:
                if self.pending['Plant']:return None,None
                pay='Plant'
        elif pay not in self.s['trainable']:
            if not n(factory) or not self.pending[factory] and not any(self.pending[k] for k in spec['requires']):
                return None,None
        # A commitment should be within reach before it starves the field.
        horizon=45 if self.attack_fleet() or self.overseas or self.line_lost>=630 else 28
        if stats[pay]['cost']>self.cash+max(0,self.stream)*horizon and not (
                self.line_paid>=650 and self.mobile_value>1150 and not self.scare):
            return None,None
        return goal,pay

    def priority_build(self,channel):
        key=self.payment
        if not key or channel!='main' or not self.income or self.down:return
        if not self.count['Refinery'] or self.pending[key] or key not in self.s['trainable']:return
        desc=self.ops.stats[key]
        if desc['factory']!='Base' or self.no_site.get(key,-1)>self.now:return
        if key=='Refinery' and not self.mine_hint:return
        if self.industrial()+desc['power']<0 and key!='Plant':return
        return key

    def crisis_supply(self,k):
        if k not in BASIC:return False
        if self.guard_alarm or self.mine_risk>.48:
            if k=='Rocket' and self.n('Rocket')<3:return True
        if not self.scare:return False
        # A sea unit or an aircraft firing from outside infantry range
        # must not release the whole reserve for more basic infantry.
        weapon=self.ops.stats[k]['weapon']
        for enemy,post,d in self.hotspots:
            if enemy.get('sea') or d>max(16,weapon['range']+4):continue
            armor=self.ops.enemies[enemy['kind']]['armor']
            hit=weapon['vs'].get(armor,{}).get('direct',0)
            if hit>=10 and self.n(k)<4:return True
        return False

    def defer_basic(self,k):
        if k not in BASIC or self.purchase=='off' or self.down or not self.income:return False
        if self.crisis_supply(k):return False
        if self.n('Rifle')+self.n('Rocket')<3 and not self.overseas and not self.stranded:return False
        stalled=self.line_lost>=840 and self.line_paid>=600
        at_sea=(self.attack_fleet() or self.overseas or self.stranded) and self.estimate['ground']<1150
        if self.payment and self.cash-self.ops.stats[k]['cost']<self.ops.stats[self.payment]['cost']:
            if self.n('Rocket')<2 and k=='Rocket' and not at_sea and self.enemy_armor>820:return False
            return True
        if at_sea and self.line_value>=900 and not self.scare:return True
        if stalled and not self.scare and self.line_value>990 and self.now>85 and self.cash<1400:return True
        return False

    def buy(self,u,k,keep=0):
        key=self.payment
        if self.fleet_reserve:
            if not self.fleet_spending(k):return False
            if k==key:keep=0
        if self.defer_basic(k):
            if self.cash>=self.ops.stats[k]['cost'] and self.last_defer+6<=self.now:
                self.capital_log('defer',k,key,self.cash,self.line_paid)
                self.last_defer=self.now
                self.delay_count+=1
            return False
        if key and k!=key and k in ('Gunship','Tank','Academy','Lab','Frigate','Cruiser','Carrier',
                                      'Mortar','Marksman','Sapper','Barrage','Bombard') and not self.scare:
            keep=max(keep,self.ops.stats[key]['cost'])
        if not super().buy(u,k,keep):return False
        if k in BASIC:
            price=self.ops.stats[k]['cost']
            self.purchases.append((self.now,price))
            self.foot_paid+=price
        if k==key:
            self.fleet_reserve=0
            self.capital_log('pay',k,self.cash)
            self.payment=None
            self.last_payment=self.now
        return True

    def reserve_unit(self,b,hold):
        item=self.payment
        if not item or not self.income or self.down or b['id'] in self.sold:return False
        stats=self.ops.stats[item]
        if stats['factory']!=b['kind'] or item not in self.s['trainable']:return False
        if stats.get('airfield_slot') and b.get('occupied_slots',0)>=5:return False
        if self.pending[item]:return False
        # Do not appropriate cash promised to a new ore connection or urgent AA.
        if self.air_risk>.65 and not self.aa_committed() and item not in ('Interceptor','Skyguard','Flak'):
            return False
        if item=='MCV' or self.attack_fleet() or self.scare or not self.mine_hint:hold=0
        return self.buy(b,item,min(2500,hold))
