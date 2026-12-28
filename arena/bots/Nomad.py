"""登陆演练。转场、远端采矿、建第二辆基地车，检验对手能否侦察远矿。"""
from math import dist
from botkit import roster, sites
from operations import Operations


class Bot:
    def __init__(self):
        self.ops=Operations()
        self.ever=False
        self.first=None
        self.sent=set()
        self.established=False
        self.built=set()

    def act(self,s):
        self.ops.update(s)
        red=s["side"]==1
        now=s["seconds"]
        large=s["map"]=="strait"
        mirror=1 if red else -1
        def at(x,z):return [mirror*x,mirror*z]
        west=s['enemy_home']
        # The first yard is on an island in the strait. Keep the backup
        # on a second resource line, far from the radius of a single strike.
        target=at(122,-132) if large else at(32,-23)
        goal=at(218,-66) if large else at(57,37)
        own=s["own"]; orders=[];cash=s["economy"]["cash"]
        if self.first is None:self.first=next(u["id"] for u in own if u["kind"]=="MCV")
        new=next((u for u in own if u["kind"] in ("MCV","Base") and u["id"]!=self.first),None)
        if new:self.ever=True
        ready=[u for u in own if u['ready']]
        for u in ready:
            if u["kind"]!="MCV":continue
            place=target if u["id"]==self.first else goal
            if dist(u["at"],place)>9:
                if u["order"]!="move":orders.append(dict(cmd="move",units=[u["id"]],at=place))
            else:self.ops.deploy(s,u,orders,place)

        producers=[u for u in ready if u["kind"]=="Base"]
        factories=[u for u in ready if u["kind"]=="Factory"]
        stats=roster(s['faction'])
        def pay(u,k):
            nonlocal cash
            if k in s['trainable'] and not u['queue'] and cash>=stats[k]['cost']:
                orders.append(dict(cmd='train',actor=u['id'],kind=k))
                cash-=stats[k]['cost'];return True
            return False
        if not self.ever and factories:
            pay(factories[0],"MCV")
        plan=["Refinery","Plant","Factory"]
        if self.ever:plan+=["Airfield","Turret","Barracks","Sam"]
        if producers:
            b=producers[0]
            if b['queue']:
                q=b['queue'][0]
                k=q['kind']
                if q["progress"]>=1:
                    spots=sites(k,b['at'],limit=2,radius=34)
                    if spots:
                        self.built.add(k)
                        orders.append(dict(cmd="place",kind=k,actor=b["id"],at=spots[0]))
            else:
                for name in list(self.built):
                    if not any(v["kind"]==name for v in own):self.built.remove(name)
                need=next((k for k in plan if k not in self.built),None)
                if need:pay(b,need)
            if len(producers)>1 and not self.established:
                b=producers[1]
                if not b['queue']:
                    if sites("Refinery",b['at'],limit=1,radius=25):pay(b,"Refinery")
                elif b['queue'][0]['progress']>=1:
                    opt=sites('Refinery',b['at'],limit=1,radius=28)
                    if opt:
                        orders.append(dict(cmd="place",kind="Refinery",actor=b["id"],at=opt[0]))
                        self.established=True

        for u in ready:
            k=u["kind"]
            if k=="Airfield":pay(u,"Gunship")
            if k=="Barracks" and self.ops.accessible(u,west):pay(u,"Rocket")
            if k=="Factory" and self.ever and self.ops.accessible(u,west):pay(u,"Tank")
            if k not in {"Rocket","Rifle","Tank","Scout","Gunship"}:continue
            if not self.ops.accessible(u,west):continue
            if now>=(305 if large else 98):
                if u["order"]=="stop" or u["id"] not in self.sent:
                    orders.append(dict(cmd="advance",units=[u["id"]],at=self.ops.anchor if self.ops.accessible(u,self.ops.anchor) else west))
                    self.sent.add(u["id"])
            elif now>4 and u["order"]=="stop" and u["id"] not in self.sent:
                orders.append(dict(cmd="move",units=[u["id"]],at=at(110,23) if large else at(20,6)))
                self.sent.add(u["id"])
        return orders[:64]
