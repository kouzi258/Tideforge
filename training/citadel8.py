"""Development sparring partner with no Helm code or data from another seat.

Phoenix retains its production, scouting, repair, sales and capture logic.
The screen tests an early infantry race, visible mine denial, decoys and
defensive reserves. The opposing force can change its focus in mid-game.
"""
from math import dist
from Phoenix import Bot as Captain, gap, hp, heading, nearest
from operations import can_damage

class Bot(Captain):
    def __init__(self,race=3,escort=1,delay=0,decoy=0,reserve=1,**prefs):
        super().__init__(**prefs)
        self.race=race
        self.escort=escort
        self.delay=delay
        self.decoy=decoy
        self.reserve=reserve
        self.racing=None
        self.point=None
        self.left=False
        self.vehicles=[]
        self.stops={}

    def contest(self):
        if self.now<self.delay or not self.big:return
        if self.racing is None:
            site=next((x['at']for x in self.ops.book['facilities']
                       if not x['sea'] and x['service']=='supply'),None)
            if not site:return
            self.point=min(self.ops.book['towns'],key=lambda q:dist(q,site))
            # A long flank or an empty race may be better than sending all
            # six soldiers. Each episode uses one of several legal commitments.
            foot=[u for u in self.army if u['kind'] in ('Rocket','Rifle') and self.ops.accessible(u,self.point)]
            foot.sort(key=lambda u:dist(self.point,u['at'])-(8 if u['kind']=='Rocket' else 0))
            self.racing=[u['id']for u in foot[:self.race]]
            self.vehicles=[u['id']for u in self.army if u['kind'] in ('Scout','Tank')]
        if self.now>self.delay+84:return
        p=self.point
        h=next((a for a in self.live+self.s['neutral'] if a['kind']=='House' and dist(a['at'],p)<1),None)
        if any(v['kind']=='House'and dist(v['at'],p)<1 for v in self.s['enemy']):
            self.left=True
        free=h.get('free_seats',0) if h and h['ready'] else 0
        close=[e for e in self.contacts if dist(e['at'],p)<23 and e['kind']!='House']
        enemy_mine=min((m for m in self.mines if not m['sea']),key=lambda m:dist(m['pad'],self.enemy))
        for u in self.army:
            uid=u['id']
            if uid in self.used or u.get('emp') or u['order'] in ('board','rush','crush','salvo'):continue
            if uid in self.racing and not self.left and self.now<self.delay+52:
                if u['order']=='garrison':self.used.add(uid);continue
                if free>0:
                    self.grouped['garrison',h['id']].append(uid)
                    self.used.add(uid)
                    free-=1
                elif not h:
                    self.move(u,p,'move')
                    self.used.add(uid)
                continue
            if uid not in self.vehicles or hp(u)<.28:continue
            if self.spear>=2 and self.now>33:continue
            escort=bool(self.escort and self.race and
                        (self.escort>=2 or u['kind']=='Tank') and self.now<self.delay+35 and not self.left)
            mark=enemy_mine['load']
            guards=[v for v in self.s['enemy'] if v['kind'] in ('Hauler','Engineer','MCV','Tank','Scout','Refinery')
                    and gap(v,u)<21]
            threats=close if escort else guards
            foes=[v for v in threats if can_damage(self.ops.stats[u['kind']],v,self.ops.enemies)]
            if foes:
                target=min(foes,key=lambda e:gap(e,u)-14*(e['kind']=='Hauler')-6*(e['kind']=='Scout'))
                self.attack(u,target)
            elif escort:
                self.move(u,heading(p,self.home,6),'advance')
            elif self.decoy and u['kind']=='Scout' and self.now<self.delay+21:
                flank=self.ops.bounds([p[0],p[1]+(76 if self.decoy==1 else 25)])
                self.move(u,flank,'move')
            elif self.left and dist(u['at'],p)<20:
                self.move(u,heading(p,u['at'],29),'move')
            else:self.move(u,mark,'advance' if u['kind']=='Tank'else 'move')
            self.used.add(uid)

    def battery(self):
        # Independent of the rally order, reserve a small force at an
        # income source which is not already protected by a working gun.
        if not self.reserve or not self.refs or self.now>200 and self.push:return
        held={}
        for ref in self.refs[:self.reserve]:
            if not ref.get('worker'):continue
            mineral=self.mines[ref['mine']]
            if mineral['sea']:continue
            p=mineral['load']
            if any(u['kind'] in ('Turret','Bastion')and dist(u['at'],p)<13 for u in self.live):continue
            raid=[v for v in self.contacts if dist(v['at'],p)<20]
            team=[u for u in self.army if u['kind'] in ('Rocket','Tank','Rifle') and u['id'] not in self.used
                  and not u.get('emp') and u['order'] not in ('garrison','board','rush','crush')
                  and dist(u['at'],p)<50 and self.ops.accessible(u,p)]
            if not team:continue
            chosen=min(team,key=lambda u:dist(u['at'],p)-10*(u['kind']=='Rocket')-18*(u['id']==self.stops.get(ref['id'])))
            held[ref['id']]=chosen['id']
            enemy=[v for v in raid if can_damage(self.ops.stats[chosen['kind']],v,self.ops.enemies)]
            if enemy:self.attack(chosen,nearest(enemy,chosen['at']))
            else:
                goal=heading(p,self.enemy,6.)
                if dist(chosen['at'],goal)>4:self.move(chosen,goal)
                elif chosen['order']!='hold':self.orders.append(dict(cmd='hold',units=[chosen['id']]))
            self.used.add(chosen['id'])
        self.stops=held

    def combat(self):
        if not self.s.get('blitz'):
            self.contest()
            self.battery()
        super().combat()
