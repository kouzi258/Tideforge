"""红方模拟玩家。只读取本席观察，基地车走常规 use / crush 指令。"""
from math import dist
from botkit import sites, roster

class Pilot:
    def __init__(self, mode="ram", recruits=0, when="contact", guard="stay", style="near", flank=0):
        self.mode, self.recruits, self.when = mode, recruits, when
        self.guard,self.style,self.flank=guard,style,flank
        self.deployed=False
        self.folded=False
        self.trained=0
        self.marched=set()
        self.sent=set()
        self.aim=None
        self.in_place=False
        self.saw=0
        self.engaged=False
        self.charge=False
        self.dest=None
        self.last_hostile=0
        self.clash=None
        self.chased=None

    def act(self,o):
        orders=[]
        now=o["seconds"]
        home=o["home"]
        west=o["enemy_home"]
        long=o["map"]=="strait"
        face=1 if o["side"]==0 else -1
        def p(x,z):return [home[0]+face*x,home[1]+face*z]
        own=o['own']
        army=[u for u in own if u['kind'] in ('Rifle','Rocket','Tank','Scout') and u['ready']]
        core=next((u for u in own if u['kind'] in ('MCV','Base')),None)
        if not core:return []
        rig=core['kind']=='MCV'
        if not self.deployed:
            self.deployed=True
            return [dict(cmd="use",actor=core['id'])]
        if not core['ready'] and not self.folded:return orders
        if rig and not self.folded and not self.charge:return [dict(cmd="use",actor=core['id'])]
        hostile=[v for v in o['enemy'] if v['kind'] in ('Rifle','Rocket','Tank','Scout','Sapper')]
        rockets=[v for v in hostile if v['kind']=='Rocket']
        if hostile:
            self.last_hostile=now
            self.engaged=True
        if rockets:
            self.saw=max(self.saw,len(rockets))
            if self.clash is None:self.clash=now

        # 建造选项，零招募时全局不消费。
        yard=next((u for u in own if u['kind']=='Barracks'),None)
        plant=next((u for u in own if u['kind']=='Plant'),None)
        if self.recruits and not rig and core['ready'] and not self.folded and not self.charge:
            kind='Barracks' if not yard else 'Plant' if not plant else None
            if kind and not core['queue'] and kind in o['trainable']:
                orders.append(dict(cmd='train',actor=core['id'],kind=kind))
            elif core['queue'] and core['queue'][0]['progress']>=1:
                k=core['queue'][0]['kind']
                loc=p(-10,-10) if k=='Barracks' else p(-14,-2)
                opts=sites(k,loc,radius=30,limit=1)
                if opts:orders.append(dict(cmd='place',actor=core['id'],kind=k,at=opts[0]))
        if yard and yard['ready'] and self.trained<self.recruits and len(yard['queue'])<2 and 'Rifle' in o['trainable']:
            orders.append(dict(cmd='train',actor=yard['id'],kind='Rifle'))
            self.trained+=1

        # 接战后守住阵地，再反推到对面基地。所有对照组采用相同的反攻条件。
        if (now>=(156 if long else 90) and now-self.last_hostile>7) or now>=(214 if long else 143):
            self.charge=True
        if self.charge:
            base=next((v for v in o['enemy'] if v['kind'] in ('Base','MCV')),None)
            team=[u['id'] for u in army if (u['id'] not in self.sent or (u['order']=='stop' and not u.get('engaged'))) and (not base or u.get('target')!=base['id'])]
            if team and not base:
                orders.append(dict(cmd='advance',units=team,at=west))
                self.sent.update(team)
            if base:
                group=[u['id'] for u in army if u.get('target')!=base['id']]
                if group:orders.append(dict(cmd='attack',units=group,target=base['id']))
        elif self.guard!='stay':
            if self.guard in ('screen','screenF'):
                stage=p(-1,7) if long else p(5,-4)
            elif self.guard in ('gap','gapF'):
                stage=p(-7,14) if long else p(10,-10)
            else:
                stage=home
            team=[u['id'] for u in army if u['id'] not in self.marched and not u.get('engaged')]
            if team:
                orders.append(dict(cmd='move',units=team,at=stage))
                self.marched.update(team)
            if self.guard.endswith('F'):
                for u in army:
                    if not u.get('cooldown',0) and u['kind'] in ('Scout','Rifle','Rocket') and any(dist(u['at'],v['at'])<11 for v in hostile):
                        orders.append(dict(cmd='use',actor=u['id']))
        if self.mode=='hold':return orders
        if not self.folded and not rig and core['ready']:
            if self.when=='contact':trigger=bool(hostile)
            elif self.when=='rockets':trigger=bool(rockets)
            else:trigger=now>=float(self.when)
            if trigger:
                orders.append(dict(cmd='use',actor=core['id']))
                self.folded=True
        elif self.folded and rig and core['ready'] and self.mode!='park':
            pos=core['at']
            enemy=roster(o['enemy_faction'])
            candidates=[v for v in hostile if not v.get("sea") and not core.get("sea") and
                        v.get("resist",enemy[v["kind"]]["resist"])<=core["crush"]]
            if any(v["kind"]=="Rocket" for v in candidates):
                candidates=[v for v in candidates if v['kind']=='Rocket']
            if candidates:
                def priority(v):
                    score=dist(v['at'],pos)
                    if self.style=='cluster':
                        score-=1.65*sum(dist(v['at'],u['at'])<3 for u in candidates)
                    return score
                tgt=min(candidates,key=priority)
                if self.aim!=tgt['id'] or core['order']!='crush':
                    orders.append(dict(cmd="crush",units=[core['id']],target=tgt["id"]))
                    self.aim=tgt['id']
            elif self.flank and not self.in_place and not self.charge:
                loc=p(-self.flank*.8,self.flank) if long else p(self.flank,-self.flank*.8)
                orders.append(dict(cmd='move',units=[core['id']],at=loc))
                self.in_place=True
        return orders



class Bot:
    """复现 0.11.4 对照赛。固定首轮收车时机，适合和空车、守点两组比较。"""
    def __init__(self):
        self.pilot = None

    def act(self, s):
        if self.pilot is None:
            self.pilot = Pilot(mode="ram", recruits=6, guard="gap",
                               when=70 if s["map"]=="strait" else 42,
                               flank=15, style="cluster")
        return self.pilot.act(s)
