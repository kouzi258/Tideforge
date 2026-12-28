"""Development opponent for ore interdiction. Uses the same fog, funds and API.
An attacker may switch targets, shoot a breach, rush, bluff or bypass a wall.
Kept separate from the archived challengers and from the blind panel.
"""
from math import dist
from challenger import Bot as Rival
from maneuver import step
from minescreen import tile,enclosure,fence_tiles

PLAYS=('ram','screen','flank','break','siege','scout','rebase','feint')

class Bot(Rival):
    def __init__(self,play='ram',**kwargs):
        assert play in PLAYS
        kwargs.setdefault('route',0 if play=='scout' else 1)
        kwargs.setdefault('aim',0)
        kwargs.setdefault('push',1)
        kwargs.setdefault('escort',int(play in ('screen','break','siege')))
        kwargs.setdefault('bold',31)
        super().__init__(**kwargs)
        self.play=play
        self.bypass=None
        self.breach=None
        self.denied=None
        self.first_hit=None

    def mine_visible(self):
        mine=self.mine
        s=self.s
        haulers=[u for u in s['enemy'] if u['kind']=='Hauler' and dist(u['at'],mine['load'])<9]
        if not haulers:return None,False
        h=min(haulers,key=lambda u:dist(u['at'],mine['load']))
        match=any(u['kind']=='Refinery' and dist(u['at'],mine['pad'])<2 for u in s['enemy'])
        if not match:return h,False
        area=enclosure(self.ops.ground,mine,fence_tiles(s['enemy'],mine))
        return h,tile(h['at'])in area

    def deploy(self):
        if self.route not in (1,2) or self.phase!=1:
            return super().deploy()
        rig=next((u for u in self.live if u['kind']=='MCV'),None)
        if not rig:return super().deploy()
        p=rig['at']
        h,denied=self.mine_visible()
        close=dist(p,self.mine['load'])<23
        # The scout may reveal the defence first. The switch is made only
        # after actually seeing a closed lane, not from the rival's orders.
        if self.play=='feint' and dist(p,self.enemy)<47 and self.bypass is None:
            self.bypass='rebase'
        if self.play!='ram' and denied and close:
            if self.denied is None:
                self.denied=self.now
                self.log('walled',p)
            if self.play in ('break','siege') and self.now-self.denied<11 and rig['hp']>.65*rig['max_hp']:
                self.move(rig,step(self.mine['load'],self.homebase,12),'move',2.)
                return
            if not self.bypass:
                plant=next((u for u in self.s['enemy'] if u['kind']=='Barracks' and not u.get('sea')),None)
                self.bypass='gate' if plant and self.play in ('flank','screen') else 'rebase'
                if plant:self.peer=plant['at']
        if self.bypass=='gate':
            if self.now-self.denied<17 and rig['hp']>.53*rig['max_hp']:
                victims=[u for u in self.s['enemy']if u['kind'] in ('Rifle','Rocket','Engineer','Tank')
                         and not u.get('sea') and dist(p,u['at'])<13 and not rig.get('sea')]
                if victims:
                    victim=min(victims,key=lambda v:dist(p,v['at']))
                    if rig.get('target')!=victim['id']or rig.get('order')!='crush':
                        self.grouped['crush',victim['id']].append(rig['id'])
                else:self.move(rig,step(self.peer,p,5.3),'move',1)
                return
            self.bypass='rebase'
        if self.bypass=='rebase':
            self.phase=2
            vacant=[m for m in self.s['mines']if m['mine']!=self.mine['mine'] and not any(
                   u['kind']=='Refinery' and dist(m['pad'],u['at'])<3 for u in self.s['enemy']+self.live)]
            if vacant:
                loc=min(vacant,key=lambda m:dist(p,m['pad'])-19*int(m['sea']))
                self.stash=step(loc['pad'],self.homebase,11)
                self.mine_hint=loc['pad']
            self.log('bypass',self.stash)
        if close and h and not denied and not self.bypass and not rig.get('sea') and self.play!='ram':
            if rig.get('target')!=h['id'] or rig.get('order')!='crush':
                self.grouped['crush',h['id']].append(rig['id'])
            self.raided=True
            self.last_stop=self.now
            return
        super().deploy()

    def act(self,s):
        actions=super().act(s)
        if self.play=='ram' or self.now>160 or not self.homebase:return actions
        extra=[]
        slots=set()
        h,closed=self.mine_visible()
        target=self.mine['load']
        walls=[u for u in s['enemy'] if u['kind']=='Wall' and dist(u['at'],target)<8]
        for u in self.live:
            uid,k=u['id'],u['kind']
            if k not in ('Scout','Tank','Rocket') or u.get('aboard') or u.get('emp'):continue
            if k!='Scout' and self.play not in ('break','screen','siege'):continue
            p=u['at']
            if self.play=='feint' and self.now>=27:continue
            if self.first_hit and self.now-self.first_hit>32:continue
            if not h and dist(p,target)<10:continue
            if not h and self.now>dist(self.homebase,target)/3.3+23:continue
            goal=h
            if k!='Scout' and closed and walls and self.play=='break':
                if self.breach is None or self.breach not in [v['id'] for v in walls]:
                    self.breach=min(walls,key=lambda v:dist(p,v['at']))['id']
                    self.log('shell',self.breach)
                goal=next(v for v in walls if v['id']==self.breach)
            slots.add(uid)
            if goal:
                if self.first_hit is None:
                    self.log('mark',goal['kind'],goal['id'])
                    self.first_hit=self.now
                if u.get('target')!=goal['id'] or u.get('order')!='attack':
                    extra.append(dict(cmd='attack',units=[uid],target=goal['id']))
            elif u['order']!='move' or not u.get('moving') or dist(target,u.get('dest',target))>3:
                extra.append(dict(cmd='move',units=[uid],at=target))
        keep=[]
        for a in actions:
            if 'units' in a:
                ids=[i for i in a['units'] if i not in slots]
                if not ids:continue
                a=dict(a,units=ids)
            keep.append(a)
        return (extra+keep)[:64]
