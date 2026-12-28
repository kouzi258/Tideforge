"""Tactical choices for Gale. Use our own last observations and the protocol card.

The beacon can reveal a site. A later order to reinforce or to strike the
site needs current vision at the actual coordinate. Fog memory is not a target.
"""
from math import dist
from operations import direction
import recon

# The first two unlocks are shared, leaving a genuine choice after the reveal.
STRIKE=('racks','flare','run','pursuit','frenzy')
LAND=('racks','flare','pursuit','frenzy','drop')
BACKLINE={'Plant':6,'Academy':7,'Lab':7,'Factory':6,'Airfield':8,'Refinery':9,'Barracks':5,
          'Base':4,'Shipyard':6,'Orbital':12,'Pulse':9,'Turret':6,'Bastion':7,'Sam':5,'Citadel':8}
FORTS=('Turret','Bastion','Citadel','House','MCV','Tank','Gunship','Sapper')

def patch(p):
    return round(p[0]/7),round(p[1]/7)

def mark(bot,enemies,skills):
    # A threatened column may need an immediate mark more than a scout.
    allied=[u['at']for u in bot.army if u.get('engaged') or u.get('hit_ago',99)<1.3]
    best=None
    if allied:
        for e in enemies:
            pos=e['at']
            if e['kind'] in ('Station','Wall'):continue
            pressure=sum(dist(pos,p)<=15 for p in allied)
            if not pressure:continue
            cluster=sum(dist(pos,v['at'])<=10 for v in enemies if v['kind'] not in ('Wall','Station'))
            weight=min(4,pressure)+min(5,cluster)+(e['kind'] in FORTS)
            if weight>=4 and (best is None or weight>best[0]):best=weight,pos
    if best:return best[1],'front'
    # When an attack is available, it pays to look at a remembered plant,
    # airfield or refinery before committing to the opponent's main army.
    if 'run' in skills or 'drop' in skills:
        for k,pos,seen,wet in bot.ops.sites.values():
            if k not in BACKLINE or bot.now-seen<5 or ('run' not in skills and wet):continue
            if bot.now-bot.checked.get(patch(pos),-100)<22:continue
            value=BACKLINE[k]-min(5,(bot.now-seen)*.045)
            if best is None or value>best[0]:best=value,pos
        if best and best[0]>=3:return best[1],'rear'
    info=recon.objective(bot,scan=True)
    return (info[1],'perimeter') if info else (None,None)

def corridor(home,p,side):
    dx,dz=direction(home,p)
    if dist(home,p)**2<.1:dx,dz=(-1. if side else 1.),0.
    return [[p[0]+3.55*j*dx,p[1]+3.55*j*dz] for j in range(-3,4)]

def sweep(bot,enemies):
    # Seven explosions follow the public home-to-target axis. A small buffer
    # protects nearby friendlies, but moving troops can enter after the call.
    close=[u for u in bot.s['own']if not u.get('aboard') and u['kind'] in bot.ops.stats and
           not bot.ops.stats[u['kind']].get('air')]
    sites=[(u['at'],BACKLINE[u['kind']])for u in enemies if u['kind'] in BACKLINE]
    if not sites:return None
    best=None
    for p,value in sites:
        line=corridor(bot.s['home'],p,bot.s['home'][0]>0)
        if any(dist(u['at'],p)<21 and min(dist(u['at'],q) for q in line)<6.2 for u in close):continue
        merit=sum(v*sum(dist(o,q)<4.2 for q in line)for o,v in sites if dist(o,p)<16)
        if best is None or merit>best[0]:best=merit,p
    return best[1] if best else None

def foothold(bot,enemies):
    # Land only on a visible, lightly defended production or economic target.
    # A player may have left defenders just beyond our vision.
    best=None
    for u in enemies:
        k,p=u['kind'],u['at']
        if k not in ('Plant','Academy','Lab','Airfield','Refinery','Barracks','Factory','Hauler'):continue
        if not bot.ops.on_land(p):continue
        if any(e['kind'] in FORTS and dist(e['at'],p)<16 for e in enemies):continue
        if any(tag in FORTS and bot.now-when<38 and dist(pos,p)<15
               for tag,pos,when,hp,wet in bot.roster_seen.values()):continue
        score=BACKLINE.get(k,4)+sum(1 for e in enemies if e['kind'] in BACKLINE and dist(p,e['at'])<10)
        if best is None or score>best[0]:best=score,p
    return best[1] if best else None

def signal(bot,begin,mode):
    if not mode or not bot.gale or bot.s.get('blitz') or not bot.proactive:return
    state=bot.s['protocols']
    learned=set(state['learned'])
    ready=set(state['ready'])
    # Preserve an existing route on takeover. Do not change the ready list.
    if learned and 'racks' not in learned:return
    if mode==1:route=STRIKE
    elif mode==2:route=LAND
    else:raise ValueError('unknown signal plan')
    choice=next((k for k in route if k in state['learnable']),None)
    recent=bot.orders[begin:]
    if choice:
        old=next((command for command in recent if command['cmd']=='unlock'),None)
        if old:old['protocol']=choice
        else:bot.orders.append(dict(cmd='unlock',protocol=choice))
    if not ready.intersection(('flare','run','drop')):return
    visible=[e for e in bot.s['enemy']if e.get('in_vision')]
    if 'flare' in ready:
        p,why=mark(bot,visible,ready)
        if p is not None:
            bot.orders.append(dict(cmd='support',protocol='flare',at=p))
            bot.checked[patch(p)]=bot.now
            bot.last_broadcast=bot.now
            bot.lookout_count+=1
            bot.intel_log('radar-order',why,[round(t) for t in p])
    if 'run' in ready:
        p=sweep(bot,visible)
        if p is not None:
            bot.orders.append(dict(cmd='support',protocol='run',at=p))
            bot.intel_log('wing-order','run',[round(t) for t in p])
    if 'drop' in ready and not bot.scare and not bot.down:
        p=foothold(bot,visible)
        if p is not None:
            old=next((command for command in recent if command.get('protocol')=='drop' and command['cmd']=='support'),None)
            if old:old['at']=p
            else:bot.orders.append(dict(cmd='support',protocol='drop',at=p))
            bot.intel_log('wing-order','drop',[round(t) for t in p])
