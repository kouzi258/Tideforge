"""Mobile development opponent. Hold a post and switch fronts under pressure.

Independent of Helm: a public map, observed units and the same order budget.
This partner uses both building lanes and chooses opportunities to leave its
old mine. The search varies destination, timing, escorts and follow-up arms.
"""
from math import dist
from archipelago8 import Bot as Coast
from maneuver import step
from operations import can_damage
from botkit import sites

class Bot(Coast):
    def __init__(self,quarter=0,size=3,drive=1,move_at=55,watch=1,doctrine=0,
                 push=1,sell=0,paint=0,lure=0,**kw):
        super().__init__(watch=watch,doctrine=doctrine,stance=0,push=0,
                         paint=paint,sell=sell,exit_at=0,lure=lure,**kw)
        self.drive=drive
        self.departure=move_at
        self.quarter=quarter
        self.size=size
        self.push_type=push
        self.next_trip=self.claim_key=None
        self.crew=[]
        self.visited={}
        self.push_deadline=-1
        self.spend_after=0
        self.raid_cursor={}
        self.travel_since=0
        self.trips=0
        self.released=set()
        self.refresh_at=0
        self.new_threat=0
        self.stage_trace=[]
        self.surveyed={}

    def route_map(self):
        self.homebase=home=self.s['home']
        self.port=self.ops.book['ports'][1-self.s['side']]
        self.mine=min(self.s['mines'],key=lambda m:dist(m['pad'],self.enemy))
        self.early=min(self.s['mines'],key=lambda m:dist(m['pad'],home))
        land=self.ops.island(home)
        landmines=[m for m in self.s['mines'] if self.ops.island(m['pad'])==land and not m['sea']]
        self.center=min(landmines,key=lambda m:max(dist(m['pad'],home),dist(m['pad'],self.enemy)))
        sites=[a for a in self.ops.book['towns'] if self.ops.island(a)==land]
        station=next(f['at']for f in self.ops.book['facilities'] if f['service']=='supply' and not f['sea'])
        goal=[station,self.center['pad'],home,step(home,self.enemy,.69*dist(home,self.enemy))][self.quarter%4]
        self.zone=min(sites,key=lambda v:dist(goal,v)+.045*dist(v,home))
        self.isle=min((m['pad']for m in self.s['mines'] if m['sea']),key=lambda p:dist(home,p))
        crew=sorted((u for u in self.army if u['kind'] in ('Rocket','Rifle')),
                        key=lambda u:dist(u['at'],self.zone)-(2 if u['kind']=='Rocket' else 0))
        self.crew=[u['id'] for u in crew[:self.size]]

    def destination(self,b):
        pads=[m for m in self.s['mines'] if m['mine'] not in {v.get('mine') for v in self.primary_income}
              and self.now-self.visited.get(m['mine'],-999)>160 and
              not any(dist(p,m['pad'])<15 for k,p,t,w in self.ops.sites.values() if self.now-t<65)]
        if not pads:return None
        aim=[self.homebase,self.center['pad'],self.zone,self.isle,self.enemy][self.drive%5]
        key=lambda m:dist(aim,m['pad'])+.25*dist(b['at'],m['pad'])+32*m['sea']*(self.drive!=3)
        return min(pads,key=key)

    def deploy(self):
        if self.homebase is None:self.route_map()
        self.pending_move=None
        yard=next((u for u in self.live if u['kind']=='Base'),None)
        if yard:
            self.ever=True
            if self.next_trip is not None:
                self.visited[self.next_trip['mine']]=self.now
                self.next_trip=None
                self.check_again=0
                self.departure=max(self.departure,self.now+100)
            if self.now<self.departure or self.trips>=2 or yard.get('emp') or yard.get('queue'):return
            if self.now>45 and not self.primary_income and self.cash>=2200:return
            if not self.drive or (self.trips and self.cash<1600 and self.primary_income):return
            if any(dist(yard['at'],v['at'])<20 for v in self.threats) and yard['hp']>1400:return
            self.next_trip=self.destination(yard)
            if self.next_trip is not None:
                self.pending_move=yard['id']
                self.order(yard,'use')
                self.old_hq=yard['at']
                self.travel_since=self.now
                self.trips+=1
                self.log('shift',self.trips,self.next_trip['mine'])
            return
        u=next((u for u in self.live if u['kind']=='MCV'),None)
        if not u or u.get('emp'):return
        if self.departure==0 and not self.trips and self.drive:
            self.next_trip=self.destination(u)
            self.trips=1
        if self.next_trip and self.now-self.travel_since<66:
            goal=step(self.next_trip['pad'],self.homebase,10)
            if dist(goal,u['at'])>5.5:
                self.move(u,goal,'move')
                return
        self.ops.deploy(self.s,u,self.orders)
    
    def economy(self):
        n=lambda k:self.count[k]+self.pending[k]
        s=self.ops.stats
        for r in self.primary_income:
            if not r.get('worker') and not r.get('queue') and not self.pending['Hauler']:
                self.buy(r,'Hauler')
        if self.sell and self.trips and self.s['holdings']>=3:
            for b in self.live:
                if (b.get('can_sell') and b['kind'] in ('Plant','Barracks','Turret','Factory')
                    and not b.get('queue') and b['id'] not in self.released
                    and b['hp']<.47*b['max_hp'] and any(dist(b['at'],e['at'])<18 for e in self.threats)):
                    self.order(b,'sell')
                    self.released.add(b['id'])
                    self.log('shed',b['kind'])
                    break
        if any(v['kind'] in ('Gunship','Bomber','Airfield','Interceptor') for v in self.s['enemy']):
            self.seen_flier=self.now
        flier=self.now-self.seen_flier<93
        yard=next((u for u in self.live if u['kind']=='Base'and u['id']!=self.pending_move),None)
        grid=self.s['economy']['power']-self.s['economy']['used']+sum(s[k]['power']*v for k,v in self.pending.items())
        hold=0
        if yard and not yard.get('emp'):
            self.install(yard)
            if not (self.drive and self.departure-7<self.now and self.trips<2 and self.primary_income and
                    self.now-self.departure<25):
                mine=self.find_mine(yard)
                works=[]
                if mine and n('Refinery')<3 and not self.pending['Refinery']:works.append('Refinery')
                if not n('Barracks'):works.append('Barracks')
                first,second=('Airfield','Factory')if self.doctrine==1 else ('Factory','Airfield')
                if not n(first):works.append(first)
                if not n('Academy') and (n('Tank')>=2 or self.now>92 or self.cash>=4500):works.append('Academy')
                if not n(second) and (flier or self.now>110):works.append(second)
                if n('Academy') and not n('Lab') and (self.now>168 or self.cash>5000):works.append('Lab')
                if self.s['technology']==3 and not n('Orbital'):works.append('Orbital')
                if self.now>130 and not n('Shipyard') and any(sea for k,p,t,sea in self.ops.sites.values()):
                    works.insert(1,'Shipyard')
                if not any(q['lane']=='main' for q in yard.get('queue',())):
                    for k in works:
                        if self.due.get(k,-1)>self.now or any(not self.count[j]for j in s[k]['requires']):continue
                        if grid+s[k]['power']<0:k='Plant'
                        if k=='Plant' and self.pending[k]:break
                        if self.buy(yard,k):
                            if k=='Refinery':self.queued_site=mine
                            grid+=s[k]['power']
                        else:hold=s[k]['cost']
                        break
                if not any(q['lane']=='defense' for q in yard.get('queue',())):
                    want=self.watch+int(len(self.primary_income)>1)
                    k=('Sam' if flier and n('Sam')<max(1,len(self.primary_income)) else
                       'Turret' if n('Turret')<want else
                       'Bastion' if self.s['technology']>=2 and self.watch>1 and not n('Bastion') else None)
                    if k and grid+s[k]['power']>=0 and self.due.get(k,-1)<=self.now:
                        self.buy(yard,k,0 if n('Refinery') else hold)
        for u in self.live:
            if u.get('emp') or u.get('queue') or u['id'] in self.released:continue
            k=u['kind']
            if k=='Barracks':
                if n('Engineer')==0 and self.recruited['Engineer']<3 and self.now>22:self.buy(u,'Engineer',hold)
                elif flier and n('Skyguard')<2:self.buy(u,'Skyguard',hold)
                elif n('Rocket')<3 and self.cash>750:self.buy(u,'Rocket',hold)
                elif self.s['technology']>=2 and n('Mortar')<3:self.buy(u,'Mortar',hold)
            elif k=='Factory':
                pick=('MCV' if not n('Base') and not n('MCV') else
                      'Flak' if flier and n('Flak')<2 else 'Scout' if not n('Scout') and self.recruited['Scout']<3 else
                      'Bombard' if self.s['technology']>=3 and n('Bombard')<2 else
                      'Gun' if self.s['technology']>=2 and (self.doctrine==2 or n('Tank')>1) and n('Gun')<3 else 'Tank')
                self.buy(u,pick,0 if k=='Factory' and n('Tank')<2 and not self.pending['Refinery'] else hold)
            elif k=='Airfield':
                self.buy(u,'Interceptor' if flier and not n('Interceptor') else
                         'Bomber' if self.s['technology']>=2 and n('Gunship')>2 and n('Bomber')<1 else 'Gunship',hold)
            elif k=='Shipyard':self.buy(u,'Cruiser' if n('Academy') else 'Frigate',hold)

    def claim(self):
        stations=[f for f in self.ops.book['facilities'] if f['service']=='supply'and not f['sea']]
        for e in self.live:
            if e['kind']!='Engineer' or e.get('emp') or e['order']=='engineer':continue
            opts=[v for v in self.s['neutral']+self.s['enemy'] if v['kind']=='Station' or self.paint and
                  v['kind'] in ('Refinery','Barracks','Plant','Factory','Academy','Airfield')]
            if opts:
                victim=min(opts,key=lambda v:dist(e['at'],v['at'])-12*(v['kind']=='Refinery'))
                self.grouped["engineer",victim['id']].append(e['id'])
            elif self.paint and self.now>45:self.move(e,self.mine['unload'],'move')
            elif stations:self.move(e,stations[0]['at'],'move')

    def combat(self):
        # This partner does not call Helm's terrain or spending logic.
        team=self.army
        used=set()
        near=next((u for u in self.live+self.s['neutral'] if u['kind']=='House' and
                   not u.get('fort') and dist(u['at'],self.zone)<2),None)
        blocked=any(v['kind']=='House' and dist(v['at'],self.zone)<2 for v in self.s['enemy'])
        if blocked:self.crew=[]
        slots=near.get('free_seats',0) if near else 0
        for u in team:
            uid=u['id']
            if u['order']=='garrison' or u.get('emp') or u.get('aboard'):
                used.add(uid)
                continue
            if uid in self.crew and self.now<72:
                if near and slots:
                    self.grouped['garrison',near['id']].append(uid)
                    slots-=1
                    used.add(uid)
                    continue
                elif not near and dist(u['at'],self.zone)>8:
                    self.move(u,self.zone,'move')
                    used.add(uid)
                    continue
            if u['kind'] not in ('Tank','Scout','Gunship','Gun','Bombard'):continue
            choices=[e for e in self.s['enemy'] if can_damage(self.ops.stats[u['kind']],e,self.ops.enemies) and
                     dist(e['at'],u['at'])<=u['range']+6]
            if choices:
                victim=min(choices,key=lambda e:dist(e['at'],u['at'])-
                          8*(e['kind'] in ('Hauler','Engineer','Rocket','Scout'))-3*(e['kind']=='Refinery'))
                self.attack(u,victim)
                used.add(uid)
                continue
            if u['kind']=='Tank' and self.lure and self.now<41:
                self.move(u,self.zone)
                used.add(uid)
                continue
            if self.push_type==0 and self.now<120 and u['kind']=='Tank':
                self.move(u,self.center['unload'])
                used.add(uid)
                continue
            if self.now>265 and self.ops.active:continue
            if u['kind'] not in ('Tank','Scout','Gunship'):continue
            if u['kind']=='Tank' and self.push_type<2 and self.now>45:continue
            current=[p for k,p,t,wet in self.ops.sites.values() if k in ('Refinery','Factory','Airfield','Barracks')
                     and self.now-t<120 and self.ops.accessible(u,p)]
            if current:self.move(u,min(current,key=lambda p:dist(p,u['at'])))
            else:
                targets=[m for m in self.s['mines'] if self.ops.accessible(u,m['pad']) and
                           dist(m['pad'],self.homebase)>dist(m['pad'],self.enemy)*.6]
                if not targets:continue
                for m in targets:
                    if dist(m['pad'],u['at'])<12:self.surveyed[m['mine']]=self.now
                best=min(targets,key=lambda m:.13*dist(m['pad'],u['at'])+.39*dist(m['pad'],self.enemy)+
                              max(0.,85-(self.now-self.surveyed.get(m['mine'],-200))))
                self.move(u,best['unload'],'move' if u['kind']=='Scout' else 'advance')
            used.add(uid)
        self.army=[u for u in team if u['id'] not in used]
        super().combat()
        self.army=team
