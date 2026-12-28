"""Protect one achievable investment; release it if the situation changes.
Every figure in the policy input is local to the player or public terrain.
"""
from math import dist
import helm_net,procurement,outlook
from options8 import scores
from botkit import sites

ARMS=('normal','wing','drive','income','screen')
EXTRA=('trip','expanding','pad_open','in_range','distance','ground_here',
       'uncovered','yard_damaged','savings_seconds','worker_at_risk','trucks',
       'actual_income','other_ports','guarded','has_worker','mobile_budget')
FEATURES=procurement.FEATURES+EXTRA

def context(b,pad):
    p=min([dist(v['at'],m['pad']) for v in b.bases for m in b.mines
           if m['mine'] not in {q['mine'] for q in b.refs}]+[175])
    x=procurement.context(b,outlook.observation(b))
    f=[bool(b.route_order),bool(b.extension),bool(pad),p<=27,p/95,
       any(b.ops.on_land(v['at']) for v in b.bases),
       b.uncovered,any(v['hp']<.75*v['max_hp']for v in b.bases),
       max(0,2500-b.cash)/max(600,b.stream*85),b.mine_risk,b.n('Hauler')/4,
       b.stream/50,b.n('Shipyard')/2,b.n('Turret')>0,b.n('Engineer')>0,b.mobile_value/2300]
    return x+[round(helm_net.saturate(float(v)),6)for v in f]

class Investment:
    def __init__(self,investment_mode='auto',**opts):
        super().__init__(**opts)
        self.investment_mode=investment_mode
        self.commitment=None
        self.invested=False

    def investment_window(self):
        if self.invested or self.now<42 or self.now>260 or self.cash>3200:return False
        if self.down or not self.income or self.pending['Refinery'] or not self.any_yard:return False
        if self.n('Airfield') or self.n('Factory') or self.n('Shipyard'):return False
        if self.foot_paid<480 or self.n('Rocket')+self.n('Rifle')<3 and self.mobile_value<820:return False
        if self.guard_alarm and self.n('Rocket')<2 and not self.n('Turret'):return False
        if self.air_risk>.62 and not self.aa_committed():return False
        if self.scare and self.local_force>max(720,self.mobile_value*1.04):return False
        return bool(self.bases or self.route_order)

    def investment_pad(self):
        if self.income>=2 or not self.bases or self.attack_fleet():return
        held={v['mine']for v in self.refs}
        pads=[m for m in self.mines if m['mine'] not in held and
              any(dist(m['pad'],u['at'])<=48 for u in self.bases) and
              not any(self.now-t<20 and dist(at,m['pad'])<19
                      for k,at,t,life,wet in self.roster_seen.values())]
        if not pads:return
        choice=min(pads,key=lambda m:min(dist(u['at'],m['pad']) for u in self.bases))
        if sites('Refinery',choice['pad'],radius=2,limit=1):return choice

    def choose_investment(self,x,model):
        if self.investment_mode!='auto':return self.investment_mode
        y=scores(model,x,ARMS,FEATURES)
        y[0]+=model.get('margin',0.)
        return ARMS[max(range(len(y)),key=y.__getitem__)]

    def start_investment(self):
        if not self.investment_window():return
        choice=self.investment_mode
        model=None
        if choice=='auto':
            if self.model in ('off',None):return
            model=helm_net.read_model(self.model).get('investment')
            if not model:return
        pad=self.investment_pad()
        self.invested=True
        choice=self.choose_investment(context(self,pad),model)
        if choice not in ARMS:raise ValueError(choice)
        if choice=='normal' or (choice=='income' and not pad):return
        if choice=='drive' and self.bases and not any(self.ops.on_land(v['at'])for v in self.bases+self.refs):
            if not self.land_access():return
        # Only reserve a single bill at a time. Completion is checked against
        # accepted orders and real structures, never a hoped-for balance.
        expiry=self.now+min(148,max(62,(3300-self.cash)/max(20,self.stream)+32))
        if self.route_order:expiry=min(self.now+189,max(expiry,self.route_order['until']+66))
        self.commitment=dict(plan=choice,until=expiry,aim=None,bill=None,reserve=0,
                             pad=pad['mine']if pad and choice=='income' else None,
                             begin=self.now,alert=0.)
        self.log_shift('invest',choice,self.cash,self.stream)

    def finish_investment(self,reason):
        old=self.commitment
        self.log_shift(reason,old['plan'],old['aim'],self.cash)
        self.commitment=None
        if old['bill'] and self.payment==old['bill']:self.payment=None

    def investment_due(self):
        c=self.commitment
        n=self.n
        stats=self.ops.stats
        c['reserve']=0
        c['bill']=None
        if self.now>=c['until'] or self.down or not self.income or not self.any_yard:
            self.finish_investment('expiry')
            return
        # Keep the original emergency logic live. A threat signal by itself
        # does not throw the investment away, so a scout cannot reset it.
        danger=(self.scare and self.local_force>max(830,self.mobile_value*1.18)
                or self.wound>80 or self.air_risk>.63 and not self.aa_committed())
        if danger:
            if not c['alert']:c['alert']=self.now
            if self.now-c['alert']>=20:self.finish_investment('defend')
            return
        c['alert']=0.
        if self.anti_ship and self.payment in ('Mariner','Seeker','Academy'):return
        if c['plan']=='screen' and not n('Turret'):
            goal='Turret'
        elif c['plan']=='income':
            idx=c['pad']
            if any(u['mine']==idx for u in self.refs) or self.pending['Refinery']:
                self.finish_investment('connected')
                return
            if (not self.bases or self.anti_ship or self.no_site.get('Refinery',0)>self.now or
                self.now-c['begin']>10 and not self.mine_hint):
                self.finish_investment('unsafe-pad')
                return
            self.do_expand=True
            self.extension=(idx,c['begin'])
            self.mine_hint=self.mines[idx]['pad']
            goal='Refinery'
        else:
            if self.pending['Refinery']:return
            if c['plan'] in ('wing','screen'):
                if self.airdenied and not n('Airfield') and not self.attack_fleet():
                    self.finish_investment('denied')
                    return
                goal='Gunship'
            else:
                if self.overseas or self.attack_fleet():
                    self.finish_investment('coast')
                    return
                if self.air_risk>.42 and not self.aa_committed():goal='Flak'
                elif not n('Scout') and self.enemy_foot>self.enemy_armor:goal='Scout'
                else:goal='Tank'
        c['aim']=goal
        if goal!='Refinery' and self.pending[goal]:
            self.finish_investment('ordered')
            return
        producer=stats[goal]['factory']
        demand=producer if producer!='Base' and not n(producer) else goal
        price=stats[demand]['cost']
        if stats[demand]['factory']=='Base':
            if self.no_site.get(demand,0)>self.now:
                self.finish_investment('blocked')
                return
            if self.industrial()+stats[demand]['power']<0 and not self.pending['Plant']:
                demand='Plant'
                price=stats[demand]['cost']
        if self.cash+(c['until']-self.now)*self.stream<price:
            self.finish_investment('unfunded')
            return
        c['bill'],c['reserve']=demand,price
        # A projected mine is not yet an order. When this plan needs a
        # different building it can supersede proposals, never paid queues.
        if goal!='Refinery':self.do_expand=False
        if stats[demand]['factory']=='Base' and not self.bases:return
        self.goal_unit=goal
        self.payment=demand

    def review_investment(self):
        super().review_investment()
        if self.fleet_cover and self.surface_emergency():return
        if self.investment_mode=='off' or self.purchase=='off' or self.s.get('blitz'):return
        if not self.invested and not self.shift_plan:self.start_investment()
        if self.commitment:self.investment_due()

    def priority_build(self,channel):
        if self.commitment and self.commitment['bill']=='Turret':
            if channel=='defense' and 'Turret' in self.s['trainable'] and self.industrial()>=-self.ops.stats['Turret']['power']:
                return 'Turret'
            return None
        return super().priority_build(channel)

    def propose_move(self,yard,plan):
        action=super().propose_move(yard,plan)
        c=self.commitment
        if c and c['reserve'] and self.any_yard==1 and yard['kind']=='Base':
            bill=c['bill']
            if self.ops.stats[bill]['factory']=='Base' and action not in ('stay','support'):
                if self.cash+24*self.stream>=c['reserve'] or bill=='Refinery':return 'stay'
        return action

    def reserve_unit(self,b,hold):
        if self.commitment and self.commitment['bill']==self.payment:hold=0
        return super().reserve_unit(b,hold)

    def buy(self,u,k,keep=0):
        c=self.commitment
        if not c or not c['reserve']:return super().buy(u,k,keep)
        bill=c['bill']
        if k==bill:keep=0
        elif self.cash-self.ops.stats[k]['cost']<c['reserve']:
            allow=(k in ('Skyguard','Flak','Sam') and self.air_risk>.36 or
                   k in ('MCV','Hauler') and (self.down or not self.any_yard) or
                   k=='Plant' and self.industrial()<0 or k=='Wall' and self.guard_alarm or
                   k=='Engineer' and not self.n('Engineer') and (self.target_house or not self.supply) or
                   k=='Turret' and (self.guard_alarm or self.scare) or self.crisis_supply(k))
            if not allow:return False
        if not super().buy(u,k,keep):return False
        if k==bill:
            self.log_shift('installment',k,self.cash,c['aim'])
            if k==c['aim'] and k!='Turret':self.finish_investment('ordered')
            else:c.update(bill=None,reserve=0)
        return True
