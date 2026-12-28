"""A visible-information sparring partner with a protected second echelon.
The opening scouts and engineers still contest vision and neutral property.
Only long outbound manoeuvres of the reserve are affected. Local self-defense,
evasion, garrisons, MCV movement, transfers and emergency return remain legal.
"""
from math import dist
import Helm

ARMOR={'Tank','Gun','Siege','Barrage','Bombard','Flak','Warden','Gunship','Bomber','Interceptor','Mariner','Frigate','Cruiser','Sub','Carrier'}
LINE=ARMOR|{'Rocket','Rifle','Marksman','Mortar','Sapper','Skyguard','Hero'}
WATER={'Frigate','Cruiser','Sub','Carrier'}
WINGS={'Bomber','Gunship','Mariner','Interceptor'}
class Bot(Helm.Bot):
    def __init__(self,plan='screen',min_time=57,limit=172,value=4200,flank=1,delay=True,style='shipped'):
        assert plan in ('screen','armor','wing','coast') and 0<min_time<limit and value>0
        super().__init__(model=style,opening_plan=dict(screen='secure',armor='workshop',
              wing='air',coast='fleet')[plan],roaming='auto',portfolio=3)
        self._reserve=plan
        self._safe_until=min_time
        self._push_after=limit
        self._wish=value
        self._flank=flank
        self._committed=not delay
        self._crossed=False
        self._kept=0
        self._next_check=0.
        self.reason=[]
    def _value(self,u):
        return self.ops.stats[u['kind']]['cost'] * min(1.,u['hp']/max(1,u['max_hp']))
    def _check_force(self,state,group):
        home,target=state['home'],state['enemy_home']
        reach=max(1,dist(home,target))
        # Physical crossing is measured even when the hold is disabled. A
        # scout spotting a worker does not count as a battle group sortie.
        if not self._crossed:
            away=[u for u in group if dist(u['at'],home)>=.42*reach and dist(u['at'],target)<.75*reach]
            amount=sum(self._value(u)for u in away)
            if len(away)>=3 and amount>=1300:
                self.reason.append([self.now,'crossing',len(away),round(amount)])
                self._crossed=True
        if self._committed:return
        force=sum(self._value(u)for u in group)
        if self.now<self._safe_until:return
        enemy=self.estimate
        # Never use an observer statistic to release the wave.
        need=min(self._wish*1.52,max(self._wish,
                 .83*(enemy['ground']+enemy['planes']+enemy['ships'])+.6*enemy['fort']))
        core={'screen':LINE,'armor':ARMOR-WATER-WINGS,'wing':WINGS,'coast':WATER}[self._reserve]
        ready=sum(u['kind'] in core for u in group)>=2 and len(group)>=4
        surprise=not self.scare and enemy['stale']<10 and enemy['spent']>1500 and force>.76*need and enemy['ground']<1000
        if self.now>=self._push_after or ready and (force>=need or surprise):
            key='deadline' if self.now>=self._push_after else 'formation' if force>=need else 'opening'
            self.reason.append([self.now,'release',key,len(group),round(force),self._kept])
            self._committed=True

    def act(self,state):
        orders=super().act(state)
        if self._committed and self._crossed:return orders
        now=state['seconds']
        if self._committed and now<self._next_check:return orders
        if now<self._next_check and not orders:return orders
        group=[u for u in state['own'] if u['ready'] and not u.get('aboard')and u['kind']in LINE]
        if now>=self._next_check:
            self._next_check=now+1.
            self._check_force(state,group)
        if self._committed or not orders:return orders
        pos={u['id']:u for u in group if not u.get('rooted')and not u.get('emp')}
        if not pos:return orders
        strong=[u['at']for u in state['own'] if u['kind']in ('Refinery','Base','House','Airfield') and u['ready']]
        if not strong:strong=[state['home']]
        ports=[u['at']for u in state['own'] if u['kind']=='Shipyard'and u['ready']]
        goals={u['id']:u['at']for u in state['enemy']}
        protected=set()
        ops=('move','advance','patrol','attack')
        for a in orders:
            if 'actor'in a:protected.add(a['actor'])
            if a['cmd']not in ops or a.get('queue'):protected.update(a.get('units',()))
        result=[]
        for order in orders:
            if order['cmd']not in ops or not order.get('units')or order.get('queue'):
                result.append(order)
                continue
            goal=order.get('at')or goals.get(order.get('target'))
            if not goal or any(dist(goal,p)<22 for p in strong):
                result.append(order)
                continue
            keep=[]
            for uid in order['units']:
                unit=pos.get(uid)
                if (not unit or uid in protected or unit.get('engaged') or dist(unit['at'],goal)<11
                       or unit['kind']in WATER and any(dist(goal,p)<23 for p in ports)
                       or uid%6==0 and unit['kind']=='Rifle' or unit.get('order')in ('board','return','salvo','dive')):
                    keep.append(uid)
                    continue
                if self._kept==0:self.reason.append([now,'muster',self._reserve])
                self._kept+=1
                # Ships must never use a land mine as their return waypoint.
                if unit['kind']in WATER:
                    if unit.get('moving') and len(result)<32:result.append(dict(cmd='hold',units=[uid]))
                    continue
                # Regroup land forces at a defended resource.
                if any(dist(unit['at'],p)<12 for p in strong):continue
                q=min(strong,key=lambda p:dist(p,unit['at']))
                spot=self.ops.bounds([q[0]+(3 if uid%2 else -3),q[1]+self._flank*(3+uid%4)])
                if not self.ops.accessible(unit,spot):continue
                if unit.get('order')=='advance'and dist(unit.get('dest')or spot,spot)<4:continue
                if len(result)<32:result.append(dict(cmd='advance',units=[uid],at=spot))
            if keep:result.append(dict(order,units=keep))
        # Preserve the original orders if the result would overflow the command limit.
        if len(result)>64:return orders
        return result
