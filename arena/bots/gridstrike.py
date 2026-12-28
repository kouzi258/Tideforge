"""Local fire priority based on observed power demand, never private economy."""
from math import dist
DEFENSES=('Turret','Sam','Bastion','Citadel','Orbital','Pulse')
SUPPORT=('Airfield','Shipyard','Depot')
SHOOTERS=('Rocket','Mortar','Gun','Tank','Gunship','Barrage','Bombard','Siege','Cruiser',
          'Hero','Warden','Bomber','Carrier','Cutter')

def estimate(b):
    """Require a fresh target. Stale consumers count less than stale producers."""
    targets=[]
    output=load=plants=bases=rigs=towers=services=0
    for u in b.s['enemy']:
        kind=u['kind']
        if kind=='MCV':rigs+=1
        if not u.get('ready'):continue
        cost=b.ops.enemies.get(kind,{}).get('power',0)
        if kind=='Plant':
            plants+=1
            if u.get('in_vision',True) and not u.get('shield'):targets.append(u)
        if kind=='Base':bases+=1
        if kind in DEFENSES:towers+=1
        if kind in SUPPORT:services+=1
        if cost>0:output+=cost
        else:load-=cost
    if not targets:return None
    # The referee removes a ghost once its square is seen empty. Never
    # interpret a ghost as a second confirmed, currently operational plant.
    for old in b.s.get('last_seen_buildings',()):
        kind=old['kind']
        cost=b.ops.enemies.get(kind,{}).get('power',0)
        age=b.now-old['seen_tick']/20.
        if cost<0 and age<42:
            load-=cost*max(.2,1-age/48.)
        elif kind=='Plant' and age<=120:
            output+=cost
            plants+=1
        elif kind=='Base' and age<=24:
            output+=cost
            bases+=1
    # With no evidence that the enemy packed the yard, allow for one
    # unscouted HQ. Seeing a moving rig never erases a second known HQ.
    if not bases and not rigs:output+=b.ops.enemies['Base']['power']
    power=b.ops.enemies['Plant']['power']
    return targets,load,output-power,plants-1,towers,services,rigs

def opportunity(b,mode):
    board=estimate(b)
    if not board:return None
    targets,load,remaining,other,towers,services,rigs=board
    # A learned grid protocol could supply 15 more per surviving generator.
    # The cautious policy allows for it, plus a small unseen supply margin.
    strict=mode>=2
    extra=15*other if b.s['enemy_faction']=='seawall' else 0
    reserve=remaining+(extra+3 if strict else 0)
    if load<=reserve or (strict and not (towers or services or rigs)):return None
    stats=b.ops.stats
    armor=b.ops.enemies['Plant']['armor']
    ready=[]
    for u in b.live:
        kind=u['kind']
        if kind not in SHOOTERS or u.get('emp') or u.get('aboard') or u.get('flight','ready')!='ready':continue
        if u.get('order') in ('board','garrison','dive','salvo','rush','crush'):continue
        gun=stats[kind]['weapon']
        hit=gun['vs'].get(armor,{}).get('direct',0)
        if not hit:continue
        ready.append((u['at'],gun['min_range'],u.get('range',gun['range']),
                      hit*gun['guns']/max(.2,gun['interval'])))
    best=None
    for obj in targets:
        at=obj['at']
        fire=sum(dps for p,near,reach,dps in ready if near<=dist(p,at)<=reach+(.4 if strict else 2.3))
        if not fire or obj['hp']>fire*(6.5 if strict else 12):continue
        worth=fire/max(1,obj['hp'])
        if best is None or worth>best[0]:
            bonus=14+min(11,4*towers+2*services+3*min(1,rigs))
            best=worth,[obj['id'],bonus,round(load,1),reserve,rigs,round(fire),towers,other]
    return best[1]if best else None

def bonus(b,u,target):
    if not b.grid_focus or target is None or target['id']!=b.grid_focus[0]:return 0
    if target['kind']!='Plant' or u['kind'] not in SHOOTERS:return 0
    gun=b.ops.stats[u['kind']]['weapon']
    d=dist(u['at'],target['at'])
    if d<gun['min_range'] or d>u.get('range',gun['range'])+(.4 if b.grid_policy>=2 else 2.3):return 0
    return b.grid_focus[1]
