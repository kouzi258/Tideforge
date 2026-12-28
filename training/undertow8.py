"""Reserved opponent family. Do not import this module during training or selection.
A retreating scout draws the screen back across a hidden second column. An
economic option sends the column to claim ground while the MCV takes risks.
"""
from math import dist
from Phoenix import Bot as Veteran, heading, hp, gap, nearest
from operations import direction

class Bot(Veteran):
    def __init__(self,offset=1,guard=3,release=33,rush=10,relocate=1,picket=1):
        super().__init__(march=rush,guard=guard,mobility=1+relocate,evade=2,quarters=2,
            lookout=3,cover_for=11,raid=2,escort_yard=2 if relocate else 1,
            pressure=1,engineer=2+picket,eco=65 if relocate else 106,
            opening=1+picket,memory=10,surge=2,hauler_defence=2)
        self.offset=offset
        self.release_at=release
        self.picket=picket
        self.hook=[]
        self.hook_dest=None
        self.trip_time=None
    def combat(self):
        if self.hook_dest is None:
            a=self.s['home']
            b=self.enemy
            dx,dz=direction(a,b)
            p=heading(a,b,dist(a,b)*.34)
            side=(30 if self.big else 15)*self.offset
            p=self.ops.bounds([p[0]-dz*side,p[1]+dx*side])
            town=nearest([dict(at=q) for q in self.ops.book['towns']],p)
            if self.picket and town:p=town['at']
            self.hook_dest=p
            squad=[u for u in self.army if u['kind'] in ('Tank','Rifle','Rocket')]
            self.hook=[u['id']for u in sorted(squad,key=lambda v:(v['kind']!='Tank',gap(v,dict(at=p))))[:3]]
        if self.trip_time is None and self.contacts:self.trip_time=self.now
        wake=min(self.release_at,self.trip_time+8 if self.trip_time is not None else self.release_at)
        spare=[]
        for u in self.army:
            uid=u['id']
            if (self.now>=wake+32 or self.scare or u.get('engaged') or u.get('emp') or
                u.get('order') in ('crush','board','rush','garrison','dive','salvo')):
                spare.append(u)
                continue
            if uid in self.hook:
                aim=self.hook_dest
                if self.now>=wake:
                    aim=self.anchor_mine['load']
                    workers=[e for e in self.contacts if e['kind']=='Hauler']
                    if workers:aim=nearest(workers,u['at'])['at']
                if self.ops.accessible(u,aim):
                    self.move(u,aim,'advance')
                    continue
            elif u['kind']=='Scout' and self.contacts and self.now<wake:
                e=nearest(self.contacts,u['at'])
                if gap(u,e)<13 and hp(u)>.25:
                    self.move(u,self.hook_dest,'move')
                    continue
            spare.append(u)
        full=self.army
        self.army=spare
        super().combat()
        self.army=full
