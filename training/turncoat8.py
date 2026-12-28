"""A family of scouting, timing and production changes for the adversary.

An individual decides when to commit based only on the same public terrain
and private seat observations as a player. Fitness never enters this module.
"""
from soundings8 import Bot as Commander
from math import dist
from Phoenix import heading
LEAD={
 'patrol':('Scout','Tank','Tank'),
 'screen':('Rocket','Rifle','Engineer','Rocket'),
 'vanguard':('Tank','Scout','Flak'),
 'squadron':('Gunship','Gunship','Gunship'),
 'landing':('Lander','Frigate'),
 'ambush':('Lander','Engineer'),
 'garrison':('Engineer','Rifle','Rocket','Engineer'),
 'coast':('Frigate','Frigate','Cutter'),
 'artillery':('Gun','Tank'),
 'capital':('Cruiser','Frigate'),
}
FOLLOW={
 'fire':('Gun','Gun','Tank','Barrage'),
 'wings':('Gunship','Gunship','Gunship','Interceptor','Gunship'),
 'strike':('Interceptor','Bomber','Gunship','Bomber'),
 'road':('Flak','Tank','Tank','Siege'),
 'boats':('Frigate','Sub','Cruiser','Cutter'),
 'platoon':('Rocket','Mortar','Marksman','Rocket','Mortar'),
 'sweep':('Scout','Tank','Gunship','Tank','Gunship'),
 'breach':('Gunship','Gun','Gun','Gunship'),
 'tide':('Cruiser','Cruiser','Carrier','Frigate'),
 'special':('Engineer','Sapper','Rocket','Hero','Mortar'),
 'heavy':('Bombard','Sentinel','Flak','Tank','Bombard'),
}
SIGNALS=('timeout','loss','scout','risk','income')
MOVES=('stay','coast','gate','forward','extend','support')
ROLES=('island','land','feint','survey')

class Bot(Commander):
    def __init__(self,lead,follow,trigger,start,policy,cover,depart,route,landing,pressure,launch):
        super().__init__('island' if landing=='island' else 'decoy',launch,318,cover)
        if trigger not in SIGNALS or route not in MOVES or landing not in ROLES or follow not in FOLLOW:
            raise ValueError('Bad challenger')
        self.lead=lead
        self.follow=follow
        self.trigger=trigger
        self.threshold=start
        self.interpret=policy
        self.trip_start=depart
        self.outbound=route
        self.landing_task=landing
        self.pressure=pressure
        self.roaming='auto'
        self.red_plan=LEAD[lead]
        self.crossed=False
        self.pivot_at=None
        self.tickets=0
        self.post_order=0
        self.steering=6
        self.rescout=0
        self.sentry=0
        self.evasion=3

    def propose_move(self,yard,plan):
        if self.crossed or self.outbound=='stay':return 'stay'
        if self.trip_start and (self.now<self.trip_start or not (self.income or self.supply)):return 'stay'
        if self.scare and self.local_force>self.mobile_value and not self.carry():return 'stay'
        self.crossed=True
        return self.outbound
    def carry(self):
        return self.income>=2 or self.any_yard>=2 or self.cash>=4300

    def signal(self):
        if self.pivot_at is not None:return
        now=self.now
        done=self.red_accepted>=len(self.red_plan)
        if not done and now<self.threshold:
            if now<28:return
            change=(self.trigger=='loss' and (self.shock>=650 or self.wealth['losses']>=3) or
                    self.trigger=='scout' and (self.production['Factory']>.27 or self.confirmed_navy or self.airbase_only) or
                    self.trigger=='risk' and (self.air_count>=1 or self.guard_alarm or self.enemy_static) or
                    self.trigger=='income' and (self.income>=2 or self.supply>0))
            if not change:return
        label=self.follow
        next_wave=FOLLOW[label]
        if self.interpret:
            # One lander or a port is not proof of a live fighting fleet.
            if self.reading['Sub']>.35:label,next_wave='sub',('Seeker','Frigate','Seeker','Gunship')
            elif self.reading['Cruiser']>.22 or self.reading['Carrier']>.22:
                label,next_wave='anti-ship',('Gunship','Mariner','Mariner','Gunship')
            elif self.air_count>1.1:
                label,next_wave='cover',('Skyguard','Flak','Interceptor','Tank')
            elif self.airdenied and label in ('wings','strike','breach'):
                label,next_wave='armor',FOLLOW['road']
            elif self.enemy_static and self.interpret>=2:
                if label=='heavy' and self.income and (self.cash>=6100 or self.n('Academy')):
                    next_wave=FOLLOW['heavy']
                else:label,next_wave='siege',FOLLOW['fire']
            elif self.enemy_armor>=1200 and not self.airdenied and self.interpret>=2:
                label,next_wave='hunt',FOLLOW['wings']
        trigger='complete' if done else 'timeout' if now>=self.threshold else self.trigger
        self.reason.append([now,'pivot',self.lead,label,self.red_accepted,trigger])
        self.pivot_at=now
        self.red_accepted=0
        self.red_plan=next_wave

    def port_line(self,target):
        # One copy of the producer, and every technology requirement in order.
        stats=self.ops.stats
        order=['Refinery','Plant']
        if self.red_umbrella==1:order.append('Barracks')
        order.extend([stats[target]['factory'],*stats[target]['requires']])
        if self.red_accepted and not self.overseas:order.append('Barracks')
        for item in dict.fromkeys(order):
            if self.n(item):continue
            if item!='Plant' and self.industrial()+stats[item]['power']<0:return 'Plant'
            return item

    def assign_cover(self):
        super().assign_cover()
        if self.red_plan!=FOLLOW['heavy'] or self.scare:return
        guns=[u for u in self.live if u['kind']=='Bombard' and not u.get('aboard')]
        if not guns:return
        # Screen an actual gun. An exposed scout lights up the target from
        # roughly half the gun's reach and falls back against known AA.
        target=self.objective or self.enemy
        lead=min(guns,key=lambda u:dist(u['at'],target))
        origin=lead['at']
        if dist(origin,target)<18:return
        for kind,reach in [('Sentinel',20),('Flak',4),('Tank',9)]:
            mates=[u for u in self.live if u['kind']==kind and u['id']not in self.used
                   and not (u.get('engaged')or u.get('aboard')or u.get('emp')or u.get('rooted'))
                   and u.get('order')not in ('board','crush','salvo','dive','garrison')]
            if not mates:continue
            u=min(mates,key=lambda u:dist(origin,u['at']))
            if any(o.get('actor')==u['id'] for o in self.orders):continue
            goal=self.ops.bounds(heading(origin,target,reach))
            if kind=='Sentinel' and any(k in ('Flak','Cutter','Sam','Bastion','Skyguard','Interceptor') and
                   self.now-t<18 and dist(goal,p)<19 for k,p,t,h,w in self.roster_seen.values()):
                goal=self.ops.bounds(heading(origin,target,6))
            if not self.ops.accessible(u,goal):continue
            if dist(u['at'],goal)>4:self.move(u,goal,'move' if kind=='Sentinel' else 'advance',4)
            elif u.get('moving') and dist(u.get('dest') or goal,goal)>8:
                self.orders.append(dict(cmd='hold',units=[u['id']]))
            self.used.add(u['id'])

    def map_orders(self):
        super().map_orders()
        if self.pressure==1:self.cfg.update(raid=2,guard=2,march=4)
        if self.pressure==2:self.cfg.update(guard=7,quarters=2,march=18)
    def build_troops(self,hold,short):
        self.signal()
        before=self.red_accepted
        ticket=len(self.boat_tickets)
        super().build_troops(hold,short)
        if len(self.boat_tickets)>ticket:
            self.boat_tickets[-1]='land' if self.landing_task=='island' and not self.ops.book['islands'] else self.landing_task
            self.tickets+=1
        if self.pivot_at is not None and self.red_accepted>before:self.post_order+=1
