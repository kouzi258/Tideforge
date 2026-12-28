"""Retool after underwriting the first infantry screen.

Only accepted unit orders, observed local threats and the owner's actual
cash flow are used. This is intentionally independent of the global policy.
The internal state is small and JSON-checkpointable on the desktop.
"""
from math import dist

TRAVEL=('enroute','landing','relay')
PLANS=('stay','air','motor','cover','adapt')
class Conversion:
    def __init__(self,transition='off',**options):
        super().__init__(**options)
        self.transition=transition
        self.shift_started=None
        self.shift_next=0.
        self.shift_plan=None
        self.shift_deadline=0.
        self.shift_aim=None
        self.shift_producer=None
        self.shift_funded=0
        self.shift_progress=0
        self.shift_cost=0
        self.shift_last=-1000.
        self.shift_log=[]
        self.shift_epoch=0

    def log_shift(self,event,*values):
        if len(self.shift_log)<60:self.shift_log.append([self.now,event,*values])
        self.capital_log('retool-'+event,*values)

    def local_cause(self):
        """Information at the decision point. No future losses or opponent label."""
        return [round(self.cash),round(self.mobile_value),round(self.stream),self.line_paid,
                self.line_lost,self.foot_paid,round(self.enemy_armor),round(self.enemy_foot),
                round(self.aa_value),int(self.enemy_static),int(self.overseas or self.stranded),
                int(self.big),int(self.gale),round(self.local_force),int(self.hold),
                int(self.guard_alarm),int(self.scare),int(self.mine_risk>.43),
                int(self.air_risk>.48),self.n('Turret'),self.income,int(bool(self.mine_hint)),
                int(self.n('Engineer')>0),int(self.production['Factory']>.3),int(self.attack_fleet())]

    def recommend_line(self):
        # Never infer a mature navy from an isolated lander or empty dock.
        if self.overseas or self.stranded or self.attack_fleet():return 'air'
        if (self.mine_risk>.44 or self.guard_alarm or self.hold) and not self.n('Turret'):return 'cover'
        if self.airdenied or self.air_risk>.42 or self.aa_value>390:return 'motor'
        if self.enemy_static or self.line_lost>=630 or self.enemy_armor>1250:return 'air'
        if self.income>1 and self.enemy_foot>940:return 'motor'
        return 'air'

    def select_line(self):
        return self.recommend_line() if self.transition=='adapt' else self.transition

    def moving_line(self):
        """A sole yard in transit still has an opportunity cost.

        The order to leave has already been made. Protect the next invoice
        only when there is a working mine, an existing screen, and no second
        producer. Keep the extension plan separate from the strike force.
        """
        trip=self.route_order
        if not trip or trip['mode'] not in ('coast','gate','forward'):return False
        if self.bases or self.any_yard!=1 or self.now<38 or self.now<self.shift_next:return False
        if self.n('Factory') or self.n('Airfield') or self.n('Shipyard'):return False
        if not self.income or self.down or self.extension or self.pending['Refinery']:return False
        if self.foot_paid<510 and not self.attack_fleet():return False
        if self.mobile_value<950 and self.n('Rifle')+self.n('Rocket')<4 and not self.attack_fleet():return False
        if self.scare and len(self.cover)<3 and not self.attack_fleet():return False
        return True

    def shore_stop(self,rig,trip,goal):
        """Disengage from a long, unpromising drive at a buildable stop.

        Called only after checking for an immediate crush, a gate blockade,
        an urgent retreat and ordinary arrival. No route is opened by this
        decision. The yard remains mobile if a tactical prize is nearby.
        """
        if self.transition not in ('landing','relay') or self.purchase=='off' or self.s.get('blitz'):return False
        if trip['mode'] not in ('coast','gate') or self.now-trip['at']<27 or trip.get('dock'):return False
        if self.any_yard!=1 or not self.income or self.down or self.pending['Refinery'] or self.extension:return False
        if self.n('Factory') or self.n('Airfield') or self.n('Shipyard'):return False
        if self.now-trip['cool']<10 or self.now+12>trip['until']:return False
        # Don't end a short crossing just before the prize, or deploy in an
        # ambush. A state with a disarmed but still visible enemy also counts.
        p=rig['at']
        if min(dist(p,goal),dist(p,trip['course'][-1]))<34:return False
        if any(dist(v['at'],p)<28 for v in self.s['enemy']):return False
        if not self.ops.on_land(p) and not any(self.ops.on_land(v['at']) for v in self.refs):return False
        pressure=self.guard_alarm or self.air_risk>.48 or self.attack_fleet() or self.line_lost>=630
        quiet=self.now-trip['at']>46 and self.foot_paid>=1110 and not self.ops.sites
        funded=self.cash>=self.ops.stats['Airfield']['cost'] and self.mobile_value>=1040
        if not (pressure or quiet or funded):return False
        self.log_shift('land',trip['mode'],self.cash,'pressure' if pressure else 'funded' if funded else 'blind')
        return True

    def moving_bill(self):
        # Quoting the cost of a future factory does not make it trainable.
        # Never issue a command to a packed yard. Its power returns on deploy.
        self.shift_aim=self.shift_target()
        spec=self.ops.stats
        factory=spec[self.shift_aim]['factory']
        if factory not in ('Factory','Airfield'):return
        cost=spec[factory]['cost']
        grid=self.industrial()+spec['Base']['power']+spec[factory]['power']
        if grid<0:cost+=spec['Plant']['cost']
        self.shift_producer=factory
        self.shift_cost=cost

    def shift_signal(self):
        # Do not commit the price of a new building if the last source of cash
        # has gone or a real assault needs every unit right now.
        if self.now<44 or self.now<self.shift_next or not self.income or self.down:return False
        if self.foot_paid-self.shift_epoch<1110 or not self.bases or self.n('Airfield') or self.n('Factory'):return False
        if self.s['technology']>1 or self.cash>3000 or self.pending['Refinery'] or self.extension:return False
        if self.line_paid<390 and self.line_lost<390 and not self.enemy_static and not self.attack_fleet():return False
        if self.scare and len(self.cover)<3 and not self.attack_fleet():return False
        if self.n('Rifle')+self.n('Rocket')<4 and self.mobile_value<860 and not (self.attack_fleet() or self.overseas):return False
        return any(self.ops.on_land(u['at']) for u in self.bases+self.refs) or self.land_access()

    def end_shift(self,reason):
        self.log_shift(reason,self.shift_plan,self.shift_aim,self.cash)
        self.shift_epoch=self.foot_paid
        self.shift_next=self.now+35
        self.shift_plan=self.shift_aim=self.shift_producer=None
        self.shift_cost=0

    def shift_target(self):
        k=self.shift_plan
        if self.shift_progress==0 and k=='cover' and not self.n('Turret'):return 'Turret'
        if self.attack_fleet():
            if self.submarine:return 'Seeker'
            if self.surface and (self.n('Academy') or self.cash>1800 or self.income>1):return 'Mariner'
            return 'Gunship'
        if self.overseas or self.stranded:return 'Gunship'
        # Once a production building is paid for, try using it first.
        if self.n('Airfield') or k=='air' and not self.n('Factory'):
            return 'Gunship'
        if self.air_risk>.42 and not self.aa_committed():return 'Flak'
        if self.enemy_foot>630 and self.enemy_armor<820 and not self.n('Scout'):return 'Scout'
        return 'Tank'

    def shift_invoice(self):
        target=self.shift_target()
        spec=self.ops.stats
        producer=spec[target]['factory']
        if producer!='Base' and not self.n(producer):
            demand=producer
        else:
            demand=next((req for req in spec[target]['requires'] if not self.n(req)),target)
        if spec[demand]['factory']=='Base':
            if not self.bases or self.no_site.get(demand,-1)>self.now:return
            if self.industrial()+spec[demand]['power']<0 and demand!='Plant':demand='Plant'
            if any(not self.n(k) for k in spec[demand]['requires']):return
        if self.pending[demand] or (spec[demand]['factory']=='Base' and self.count[demand] and demand!='Plant'):return
        return target,demand,spec[demand]['cost']

    def review_investment(self):
        super().review_investment()
        if self.transition=='off' or self.purchase=='off' or self.s.get('blitz'):return
        moving=self.transition in ('enroute','relay')
        if self.transition=='landing':return
        if self.shift_plan is None and (self.moving_line() if moving else self.shift_signal()):
            plan=self.select_line() if not moving else self.recommend_line()
            # Leave the defence lane to the mine screen. The main line must
            # issue an appropriate mobile unit once it docks.
            if moving and plan=='cover':plan='motor' if self.airdenied else 'air'
            if plan in ('stay','off'):return
            if plan not in ('cover','air','motor'):raise ValueError(plan)
            self.shift_started=self.now
            self.shift_plan=plan
            self.shift_progress=0
            self.shift_deadline=self.now+min(158,max(74,(3600-self.cash)/max(15,self.stream)+26))
            if moving:
                self.shift_deadline=min(self.now+192,max(self.shift_deadline,self.route_order['until']+64))
            self.log_shift('travel' if moving else 'start',plan,self.cash,self.line_paid,self.line_lost)
        if self.shift_plan is None:return
        if self.now>=self.shift_deadline or not self.income or self.down or not self.any_yard:
            self.end_shift('release')
            return
        # Missing a cash cycle is preferable to leaving an engineer, anti-air
        # emergency or a reload requirement unaddressed.
        self.shift_cost=0
        if self.scare and (self.local_force>self.mobile_value*1.4 or len(self.cover)<3) and not self.attack_fleet():return
        if self.air_risk>.56 and not self.aa_committed() and self.n('Barracks'):return
        if self.anti_ship and self.payment in ('Academy','Mariner','Seeker'):return
        if self.pending['Refinery'] or self.extension:return
        if moving and not self.bases and self.route_order:
            self.moving_bill()
            return
        invoice=self.shift_invoice()
        if invoice is None:return
        target,demand,price=invoice
        if price>self.cash+max(0.,self.shift_deadline-self.now)*max(1,self.stream):
            self.end_shift('late')
            return
        self.goal_unit,self.payment=target,demand
        self.shift_aim=target
        self.shift_producer=demand
        self.shift_cost=price

    def priority_build(self,channel):
        if self.shift_plan and self.shift_cost and self.payment=='Turret':
            if channel=='defense' and 'Turret' in self.s['trainable'] and self.industrial()+self.ops.stats['Turret']['power']>=0:
                return 'Turret'
            return None
        return super().priority_build(channel)

    def buy(self,u,k,keep=0):
        demand=self.shift_producer
        if self.shift_plan and self.shift_cost and k!=demand:
            if k in ('Rifle','Rocket','Engineer','Barracks','Turret','Academy','Shipyard','Wall'):
                emergency=(self.crisis_supply(k) or k=='Turret' and (self.guard_alarm or self.scare)
                          or k=='Engineer' and not self.n('Engineer') and self.target_house)
                if self.transition in TRAVEL:
                    emergency=emergency or k=='Engineer' and not self.n('Engineer') and self.supply<1
                    emergency=emergency or k=='Wall' and self.guard_alarm
                if not emergency and self.cash-self.ops.stats[k]['cost']<self.shift_cost:return False
        if not super().buy(u,k,keep):return False
        if self.shift_plan and k==demand and self.shift_cost:
            self.shift_funded+=1
            self.shift_progress+=1
            self.shift_cost=0
            self.shift_last=self.now
            self.log_shift('paid',k,self.cash)
            if self.shift_aim==k and k!='Turret':self.end_shift('ready')
        return True
