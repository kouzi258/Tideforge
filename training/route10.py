"""Patrol geometry for the experimental trainer. No changes to the referee.

Cache only static patrol cells. The visible contacts, reservations and times
are read at each call. Exact array indices decide ties as in Operations.search.
"""
from math import dist

def island(self,pt):
    a,b=pt
    x=int(a+(.5 if a>=0 else -.5))
    row=int(b+(.5 if b>=0 else -.5))-self.ground['origin'][1]
    if not 0<=row<self.ground['height']:return 0
    for start,end,region in self.ground['land_regions'][row]:
        if start<=x<=end:return region
    return 0

def patrol_rows(self):
    old=getattr(self,'_static_search',None)
    if old and old[0] is self.patrol and old[1] is self.ground and old[2]==self.mainland and old[3]==self.important:
        return old[4]
    entries={None:[]}
    for i,p in enumerate(self.patrol):
        region=self.island(p)
        near=i<self.important
        entry=(p,near,i*.7 if near else 110,near and region!=self.mainland)
        entries[None].append(entry)
        if region:entries.setdefault(region,[]).append(entry)
    self._static_search=self.patrol,self.ground,self.mainland,self.important,entries
    return entries

def search(self,s,u):
    uid,now=u['id'],s['seconds']
    checked,assigned,mission=self.checked,self.assigned,self.mission
    if uid in mission:
        pt=mission[uid][0]
        if u['order'] in ('advance','move') and u.get('moving') or u.get('engaged'):return None
        checked[pt]=now-20
        assigned.pop(pt,None)
        del mission[uid]
    stats=self.stats[u['kind']]
    flexible=stats['air'] or stats['amphibious']
    pos=u['at']
    region=None if flexible else self.island(pos)
    if region==0:return None
    best,goal=1e9,None
    recent,earlier=now-160,now-380
    for p,near,bias,overseas in patrol_rows(self).get(region,()):
        if not near and goal is not None and best<110:break
        if checked.get(p,-1000)>(recent if near else earlier) or assigned.get(p,-1)>now:continue
        d=dist(pos,p)
        if d<=9:
            checked[p]=now
            continue
        cost=d+bias
        if flexible and overseas:cost-=110
        if p in checked:cost+=80
        if cost<best:best,goal=cost,p
    if goal is None:return None
    until=now+12+dist(pos,goal)*1.6/max(2,stats['speed'])
    assigned[goal]=until
    mission[uid]=(goal,until)
    return list(goal)

def install():
    import operations
    operations.Operations.island=island
    operations.Operations.search=search
