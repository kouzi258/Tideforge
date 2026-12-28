"""Development sparring partner for contested coasts. No replay data inputs.

A naval sortie, a delayed retreat from a mined mainland, or a second yard
can all lead to a defended sea economy. It has the same cash, vision, public
map and construction rules as the tested player.
"""
from math import dist
from brigade import Bot as Patrol
from maneuver import step
from botkit import sites

class Bot(Patrol):
    def __init__(self,exit_at=0,watch=1,doctrine=0,shore=0,**kw):
        super().__init__(route=5 if exit_at else 3,switch=exit_at or 100,
                         fleet=1,flank=shore%2,**kw)
        self.shore=shore
        self.watch=watch
        self.doctrine=doctrine
        self.pending_move=None
        self.due={}
        self.tried={}
        self.check_again=0
        self.check_pad=None
        self.fronts=[]
        self.seen_flier=-999.
        self.sailed=False
        self.old_hq=None
        self.sold_inland=set()
        self.queued_site=None

    def deploy(self):
        # Choose a remote coast by distance from both fleets' public starting
        # positions. Different angles change the first useful scouting route.
        if self.homebase is None:
            self.homebase=self.s['home']
            self.zone=min(self.ops.book['towns'],key=lambda p:dist(self.homebase,p))
            mines=self.s['mines']
            self.early=min(mines,key=lambda a:dist(a['pad'],self.homebase))
            self.mine=min(mines,key=lambda a:dist(a['pad'],self.enemy))
            self.port=self.ops.book['ports'][1-self.s['side']]
            coast=sorted((m for m in mines if m['sea']),key=lambda m:
                      dist(m['pad'],self.homebase)+.32*dist(m['pad'],self.enemy))
            self.fronts=[m['pad'] for m in coast]
            self.isle=self.fronts[self.shore%len(coast)]
            self.stash=step(self.isle,self.homebase,12)
            self.started=self.now
        self.pending_move=None
        yard=next((u for u in self.live if u['kind']=='Base'),None)
        if yard:
            self.ever=True
            if self.sailed:
                self.phase=3
                return
            self.old_hq=yard['at']
            if self.route!=5 or self.now<self.switch or yard.get('queue') or yard.get('emp'):return
            self.order(yard,'use')
            self.log('abandon',yard['at'])
            self.sailed=True
            self.pending_move=yard['id']
            self.started=self.now
            return
        rig=next((u for u in self.live if u['kind']=='MCV'),None)
        if not rig:return
        if self.route==5 and not self.sailed and self.now<self.switch:
            self.ops.deploy(self.s,rig,self.orders)
            return
        self.sailed=True
        self.phase=2
        if dist(rig['at'],self.stash)>5 and self.now-self.started<102:
            self.move(rig,self.stash,'move',1.3)
        else:self.ops.deploy(self.s,rig,self.orders)

    def find_mine(self,yard):
        if self.now>=self.check_again or self.check_pad is None:
            self.check_again=self.now+2.5
            self.check_pad=sites('Refinery',yard['at'],radius=52,limit=4)
        return self.check_pad[0]if self.check_pad else None

    def install(self,yard):
        for idx,q in enumerate(yard['queue']):
            kind=q['kind']
            if q['progress']<1:continue
            key=(yard['id'],kind)
            n,t=self.tried.get(key,(0,-999))
            if self.now-t<1.6:continue
            if self.now-t>10:n=0
            if n>3 or any(not self.count[k]for k in self.ops.stats[kind]['requires']):
                self.order(yard,'cancel',index=idx)
                self.due[kind]=self.now+46
                self.tried.pop(key,None)
                if kind=='Refinery':self.check_again=0
                return
            center=yard['at']
            if kind=='Refinery' and self.queued_site:center=self.queued_site
            elif kind in ('Sam','Turret','Bastion'):
                ref=min(self.primary_income,key=lambda u:dist(center,u['at']),default=yard)
                pt=next((v['at']for v in self.threats if dist(ref['at'],v['at'])<30),self.enemy)
                center=self.ops.bounds(step(ref['at'],pt,6.5))
            elif kind in ('Academy','Lab','Plant'):center=self.ops.bounds(step(center,self.enemy,-9))
            pts=sites(kind,center,radius=52,limit=18)
            if pts:
                pt=pts[min(len(pts)-1,n*4)]
                self.order(yard,'place',kind=kind,at=pt)
                if kind=='Refinery':self.check_again=0
            self.tried[key]=(n+1,self.now)
            return

    def economy(self):
        n=lambda k:self.count[k]+self.pending[k]
        for ref in self.primary_income:
            if not ref.get('worker') and not ref.get('queue') and not self.pending['Hauler']:
                self.buy(ref,'Hauler')
        if any(e['kind'] in ('Gunship','Bomber','Mariner','Airfield')for e in self.s['enemy']):
            self.seen_flier=self.now
        yard=next((u for u in self.live if u['kind']=='Base'and u['id']!=self.pending_move),None)
        if self.sailed and self.sell and self.old_hq:
            for u in self.live:
                if (u['id'] in self.sold_inland or not u.get('can_sell') or u.get('queue') or
                    u['kind']not in ('Refinery','Barracks','Turret','Factory') or dist(u['at'],self.old_hq)>27):continue
                if self.s['holdings']<=2 and u['kind']=='Refinery':continue
                if any(dist(e['at'],u['at'])<21 for e in self.threats):
                    self.order(u,'sell')
                    self.sold_inland.add(u['id'])
                    self.log('shed',u['kind'])
                    return
        if not yard:return
        self.install(yard)
        if self.route==5 and not self.sailed and self.now>=self.switch-9:return
        stats=self.ops.stats
        grid=self.s['economy']['power']-self.s['economy']['used']+sum(
            stats[k]['power']*x for k,x in self.pending.items()if k in stats)
        threatened=self.now-self.seen_flier<85
        # The early outpost is a decoy in one family and a serious
        # commitment in the other. AA is responsive unless preselected.
        forward=self.sailed or self.route!=5
        mining=self.find_mine(yard) if not self.pending['Refinery'] and n('Refinery')<3 else None
        local=any(dist(u['at'],yard['at'])<40 for u in self.primary_income)
        plan=[]
        if mining and (not n('Refinery') or not local):plan.append('Refinery')
        if not n('Plant'):plan.append('Plant')
        if forward:
            if not n('Shipyard'):plan.append('Shipyard')
            if not n('Academy'):plan.append('Academy')
            if mining and n('Refinery')<3:plan.append('Refinery')
            if self.count['Academy'] and self.doctrine>=1 and not n('Lab'):plan.append('Lab')
            if self.doctrine==2 and self.count['Lab'] and not n('Orbital'):plan.append('Orbital')
        elif not n('Barracks'):plan.append('Barracks')
        homes=[v for v in self.live if dist(v['at'],yard['at'])<43]
        guns=sum(v['kind']=='Sam'for v in homes)+self.pending['Sam']
        cover=sum(v['kind']in ('Turret','Bastion','Citadel')for v in homes)
        if forward and n('Refinery'):
            # Don't leave engineers an uncontested drive to the shipyard.
            engineer=any(v['kind'] in ('Engineer','Scout','MCV') and dist(v['at'],yard['at'])<42
                         for v in self.s['enemy'])
            if guns<min(3,max(self.watch,int(threatened)+int(threatened and self.watch>=1))):
                plan.insert(0 if threatened or not guns else 1,'Sam')
            if (self.watch or engineer) and not cover and not self.pending['Turret']:
                plan.insert(0 if engineer or (guns and not threatened) else 1,'Turret')
            if self.s['technology']>=2 and self.watch>=2 and cover<2 and not n('Bastion'):plan.append('Bastion')
        held=0
        if not yard.get('queue'):
            for k in plan:
                if self.due.get(k,-1)>self.now or any(not self.count[r]for r in stats[k]['requires']):continue
                if grid+stats[k]['power']<0:k='Plant'
                if k=='Plant'and (self.pending[k] or any(u['kind']=='Plant' and not u['ready'] for u in self.own)):continue
                if self.buy(yard,k):
                    if k=='Refinery':self.queued_site=mining
                else:held=stats[k]['cost']
                break
        for u in self.live:
            if u.get('queue'):continue
            if u['kind']=='Barracks' and self.cash>held+630 and self.count['Rocket']<4:
                self.buy(u,'Skyguard' if threatened and not n('Skyguard') else 'Rocket',held)
            if u['kind']!='Shipyard':continue
            if threatened and not n('Cutter'):unit='Cutter'
            elif self.count['Lab'] and self.doctrine and n('Carrier')<2:unit='Carrier'
            elif self.count['Academy']:unit='Cruiser'
            elif self.doctrine==0 and not self.recruited['Frigate']:unit='Frigate'
            else:continue
            self.buy(u,unit,0 if self.coast_alert else held)
