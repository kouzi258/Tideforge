"""Local fire discipline for Helm. Only visible trail geometry and public
protocol warnings enter the estimator. An evasion is a short detour, followed
by the interrupted order. The game still validates every movement and attack.
"""
from math import cos, sin, sqrt, dist, pi, ceil, acos
from operations import direction,can_damage

RING=tuple((cos(i*pi/6),sin(i*pi/6)) for i in range(12))
IMPACT=('Gun','Mortar','Cruiser','Barrage','Bombard')
PASSIVE=('stop','move','advance','attack','hold','patrol','ground')
HULL={'Hero':.72,'Tank':1.08,'Gun':1.08,'Barrage':1.25,'Siege':1.55,'Bombard':1.55,
      'Cruiser':2.25,'Cutter':1.4,'Carrier':2.99,'Lander':2.04}

def project(track):
    """Infer an approximate landing time from the measured vertical curvature.
    Fit in units of one observed sample, then convert to seconds. The actual
    impact height is unknown, especially when shells are aimed at buildings.
    """
    samples=track['samples']
    if len(samples)<3:return None
    p,q,r=samples[:3]
    k=track['kind']
    if k not in ('arc','bomb','salvo'):return None
    curvature=(2*q[2]-p[2]-r[2])*.5
    if curvature<.001:return None
    vertical=p[2]-q[2]-curvature
    d=vertical*vertical+4*curvature*(p[2]-.62)
    if d<=0:return None
    dt=(vertical+sqrt(d))/(2*curvature)
    eta=.05*dt
    if not .08<=eta<=2.45:return None
    dx,dz=(p[0]-r[0])*.5,(p[1]-r[1])*.5
    at=(p[0]+dx*dt,p[1]+dz*dt)
    if k=='arc':
        # Long arcs may come from a heavy gun. The silhouette alone cannot
        # identify the gunner. Allow extra error on these distant shots.
        radius=4.65 if curvature<.022 else 3.20
    else:radius=3.5 if k=='salvo' else 3.73
    return at,eta,radius,k

def dangers(s):
    result=[]
    for f in s.get('trails',()):
        q=project(f)
        if q:result.append(q)
    for f in s.get('protocol_fields',()):
        for impact in f.get('impacts',()):
            if .08<=impact['delay']<=2.0:
                result.append((impact['at'],impact['delay'],f['radius'],'run'))
    return result

def cell(p):
    return tuple(int(a+(.5 if a>=0 else -.5)) for a in p)

def along(a,b,d):
    length=dist(a,b)
    if d>=length or length<.001:return b
    t=d/length
    return (a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t)

def body_radius(u,spec):
    return HULL.get(u['kind'],.47 if spec['infantry'] else 1.72 if spec['class']=='ship' else .94)

def route_open(ops,desc,a,b,obstacles):
    # Test a straight escape, including the shoulders of diagonal steps.
    # Do not expect the long-range pathfinder to detour in time.
    grid=ops.ground
    z0=grid['origin'][1]
    x0=grid['origin'][0]
    layer='amphibious' if desc['amphibious'] else 'water' if desc['class']=='ship' else 'ground'
    rows=grid[layer]
    def clear(x,z):
        i,j=x-x0,z-z0
        return 0<=i<grid['width'] and 0<=j<grid['height'] and rows[j][i]=='1' and (x,z) not in obstacles
    count=max(1,ceil(dist(a,b)*2.3))
    x,z=cell(a)
    for j in range(1,count+1):
        u,v=cell((a[0]+(b[0]-a[0])*j/count,a[1]+(b[1]-a[1])*j/count))
        if not clear(u,v):return False
        if x!=u and z!=v and (not clear(x,v) or not clear(u,z)):return False
        x,z=u,v
    return True

def structures(s,ops):
    blocks=set()
    for group in ('own','neutral','enemy'):
        for v in s[group]:
            k=v['kind']
            desc=ops.stats.get(k,{})
            if desc.get('class')!='building' and k not in ('House','Station'):continue
            a,b=cell(v['at'])
            w=int(desc.get('width',5)*.5+.65)
            h=int(desc.get('depth',5)*.5+.65)
            blocks.update((x,z)for x in range(a-w,a+w+1) for z in range(b-h,b+h+1))
    return blocks

def exposure(pos,dest,speed,radius,shells,turn=0.):
    value=0.
    for hit,eta,reach,_ in shells:
        at=along(pos,dest,speed*max(.0,eta-.045-turn))
        d=max(0.,dist(hit,at)-radius)
        if d>reach+.43:continue
        value+=max(.08,1.-d/(reach*1.32))*(1.0 if d<reach else .45)
    return value

def candidate(u,ops):
    if not u['ready'] or u.get('order') not in PASSIVE:return False
    if u.get('rooted') or u.get('emp') or u.get('aboard') or u.get('anchored') or u.get('transform'):return False
    k=u['kind']
    if k in ('MCV','Hauler','Engineer') or (u.get('passengers') and k in ('Lander','Transport')):return False
    spec=ops.stats.get(k)
    return bool(spec and spec['military'] and spec['class'] in ('infantry','vehicle','ship')
                and u.get('travel_speed',0)>.35)

def prior_task(s,u,ops,action):
    if action and action['cmd'] in PASSIVE and not action.get('queue'):
        task=dict(action,units=[u['id']],queue=True)
    else:
        task=dict(cmd=u['order'],units=[u['id']],queue=True)
        if u.get('target'):task['target']=u['target']
        elif u.get('dest') is not None:task['at']=u['dest']
    mode=task['cmd']
    if mode=='attack':
        target=next((e for e in s['enemy'] if e['id']==task.get('target')),None)
        if not target or not can_damage(ops.stats[u['kind']],target,ops.enemies):return None
    elif mode in ('move','advance','patrol','ground'):
        if not task.get('at'):return None
    elif mode!='hold':return None
    return task

class FireControl:
    def __init__(self,evasion=0,blitz_evasion=None,**opts):
        super().__init__(**opts)
        self.evasion=evasion
        self.blitz_evasion=blitz_evasion
        self.flank_locks={}
        self.spacing_until={}
        self.last_scatter=-10.
        self.evaded=0
        self.spread_count=0
        self.avoided_log=[]
        self.heading={}
        self.last_positions={}
        self.warnings=[]
        self.extra_spreads=0
        self.first_spread=None

    def fire_mode(self,s):
        if s.get('blitz') and self.blitz_evasion is not None:return self.blitz_evasion
        return self.evasion

    def act(self,s):
        commands=super().act(s)
        if not self.fire_mode(s):return commands
        ops=self.battle.ops if s.get('blitz') else self.ops
        return self.evade_fire(s,commands,ops)

    def evade_fire(self,s,orders,ops):
        mode=self.fire_mode(s)
        if not mode:return orders
        now=s['seconds']
        self.flank_locks={k:v for k,v in self.flank_locks.items() if v[0]>now}
        if mode&4:
            # Own motion is observed. No extra orientation fields are requested.
            self.heading={u['id']:direction(self.last_positions[u['id']],u['at']) for u in s['own']
                    if u['id'] in self.last_positions and u.get('moving') and dist(self.last_positions[u['id']],u['at'])>.01}
            self.last_positions={u['id']:u['at']for u in s['own']if u.get('travel_speed',0)>.35}
        shells=dangers(s) if mode&1 else []
        ready=bool(mode&2 and now-self.last_scatter>=.6)
        threats=[e for e in s['enemy'] if e['kind'] in IMPACT and e.get('in_vision',True)] if ready else []
        if mode&8:self.recheck_bearing(s)
        alert=bool(ready and mode&8 and self.warnings)
        if not (self.flank_locks or shells or threats or alert):return orders
        if threats or alert:
            if threats:self.last_scatter=now
            self.spacing_until={k:v for k,v in self.spacing_until.items()if v>now}
        blocked=set()
        plans={}
        for a in orders:
            if 'actor' in a:blocked.add(a['actor'])
            for uid in a.get('units',()):
                if a['cmd'] in PASSIVE and not a.get('queue'):plans[uid]=a
                else:blocked.add(uid)
        eligible=[u for u in s['own'] if u['id'] not in blocked and candidate(u,ops)]
        keep={u['id'] for u in eligible if u['id'] in self.flank_locks and u.get('order')=='move'}
        moves=[];resume=[];reserved=[]
        obstacles=None
        slots=min(16,(64-len(orders))//2)
        for u in eligible:
            if len(moves)>=slots:break
            pos,uid=u['at'],u['id']
            if uid in keep or u.get('queued_orders'):continue
            spec=ops.stats[u['kind']]
            size=body_radius(u,spec)
            speed=u['travel_speed']
            active=u.get('moving') and u.get('dest')
            goal=u['dest'] if active else pos
            order=plans.get(uid)
            if mode&4:
                if order and order['cmd'] in ('move','advance') and order.get('at'):goal=order['at']
                elif order and order['cmd'] in ('hold','stop','ground'):goal=pos
                # The nominal travel speed does not include active slows or a damaged engine.
                if u.get('slowed'):speed*=.58
                if spec['class']=='vehicle' and u['hp']<.25*u['max_hp']:speed*=.78
            near=[h for h in shells if dist(h[0],pos)<h[2]+size+.6+speed*h[1]]
            risk=exposure(pos,goal,speed,size,near)
            if risk>.1:
                if obstacles is None:obstacles=structures(s,ops)
                dest=self.shell_step(u,ops,obstacles,near,risk,size,reserved,speed,goal,mode)
                if not dest:continue
                until=now+min(max(h[1] for h in near)+.09,dist(pos,dest)/speed+.11)
                self.evaded+=1
                code='sidestep'
            elif threats and not near and uid not in self.spacing_until and not u.get('engaged'):
                if u.get('order') in ('ground','attack','patrol'):continue
                if mode&4 and order and order['cmd'] in ('attack','ground','patrol'):continue
                danger=[e for e in threats if dist(e['at'],pos)<=ops.enemies[e['kind']]['weapon']['range']+5]
                if not danger:continue
                if obstacles is None:obstacles=structures(s,ops)
                dest=self.spread_step(u,ops,obstacles,eligible,reserved,min(danger,key=lambda e:dist(e['at'],pos)))
                if not dest:continue
                self.spacing_until[uid]=now+7.
                until=now+min(.66,dist(pos,dest)/speed+.08)
                self.spread_count+=1
                code='spread'
            else:continue
            keep.add(uid)
            moves.append(dict(cmd='move',units=[uid],at=list(dest)))
            reserved.append(dest)
            task=prior_task(s,u,ops,plans.get(uid))
            if task:resume.append(task)
            self.flank_locks[uid]=(until,dest)
            if len(self.avoided_log)<160:self.avoided_log.append([now,code,uid,cell(pos),dest])
        if alert and len(moves)<slots:
            # Existing evasions have priority. A warning changes at most
            # three additional orders in one sweep, never the whole force.
            limit=min(3,len(eligible)//3,slots-len(moves))
            for _,uid,u,dest in self.aftershock(ops,eligible,shells,plans,keep,limit):
                if any(dist(dest,q)<3.2 for q in reserved):continue
                if obstacles is None:obstacles=structures(s,ops)
                if not route_open(ops,ops.stats[u['kind']],u['at'],dest,obstacles):continue
                self.spacing_until[uid]=now+7.
                self.flank_locks[uid]=(now+min(.66,dist(u['at'],dest)/u['travel_speed']+.08),dest)
                keep.add(uid)
                moves.append(dict(cmd='move',units=[uid],at=list(dest)))
                reserved.append(dest)
                task=prior_task(s,u,ops,plans.get(uid))
                if task:resume.append(task)
                self.spread_count+=1
                self.last_scatter=now
                self.extra_spreads+=1
                if self.first_spread is None:self.first_spread=now
                if len(self.avoided_log)<160:self.avoided_log.append([now,'spread',uid,cell(u['at']),dest])
                limit-=1
                if not limit:break
        if not keep:return orders
        rest=[]
        for a in orders:
            if 'units' in a and a['cmd'] in PASSIVE:
                ids=[k for k in a['units']if k not in keep]
                if not ids:continue
                a=dict(a,units=ids)
            rest.append(a)
        return moves+resume+rest

    def shell_step(self,u,ops,blocks,near,risk,size,reserved,v,goal,mode):
        pos=u['at']
        desc=ops.stats[u['kind']]
        lead=min(near,key=lambda h:h[1])
        longest=min(7.5,max(h[1]for h in near)*v+.65)
        distance=max(2.,min(longest,max(h[2]+size+1 for h in near)))
        dx,dz=direction(lead[0],pos)
        routes=[(dx,dz)]+list(RING) if dx or dz else list(RING)
        if u['id']%2:routes.reverse()
        best=risk-.08
        answer=None
        tactical=mode&4
        heading=self.heading.get(u['id'])
        fx,fz=direction(pos,goal)
        # A short step can clear the fringe while keeping a firing lane.
        # For a vehicle that has to pivot first, prefer continuing its turn.
        lengths=(distance,) if not tactical else (distance,max(1.65,.61*distance))
        for ax,az,length in ((x,z,l) for x,z in routes for l in lengths):
            dest=cell((pos[0]+ax*length,pos[1]+az*length))
            turn=0.
            if tactical and heading and not desc['infantry']:
                da=acos(max(-1.,min(1.,ax*heading[0]+az*heading[1])))
                turn=max(0.,da-.43)*(.17 if desc['class']=='ship' else .095)
            cost=exposure(pos,dest,v,size,near,turn)
            if cost>=best:continue
            # Prefer distinct exits. Reduce lost firing time and travel in
            # front of the enemy column, when more than one route is safe.
            cost+=sum(.07*max(0.,2.-dist(dest,q)) for q in reserved)
            cost+=.008*dist(pos,dest)
            if tactical:
                cost+=.016*max(0.,dist(goal,dest)-dist(goal,pos))+.07*turn
                if u.get('engaged'):cost+=.018*length
                if fx or fz:cost+=.023*(1-ax*fx-az*fz)
            elif u.get('dest') and u['order'] in ('advance','move'):
                fx,fz=direction(pos,u['dest'])
                cost+=.042*(1-ax*fx-az*fz)
            if cost<best and route_open(ops,desc,pos,dest,blocks):
                best=cost
                answer=dest
        return answer

    def recheck_bearing(self,s):
        """Keep a short local warning even if no enemy gun can be seen.

        The vector points back along a visible arc. Its length is arbitrary
        and it is never supplied to target selection or fog memory.
        """
        now=s['seconds']
        self.warnings=[r for r in self.warnings if r[0]>now]
        for trail in s.get('trails',()):
            if trail.get('kind') not in ('arc','salvo'):continue
            estimate=project(trail)
            if not estimate:continue
            zone,eta,radius,_=estimate
            # The local trail fits a long arc. Short arcs and rocket salvos
            # still trigger normal dodges, without pulling the rear line away.
            if self.fire_mode(s)&16 and radius<4.:continue
            head,_,tail=trail['samples'][:3]
            dx,dz=direction(head[:2],tail[:2])
            if not (dx or dz):continue
            axis=(zone[0]+24*dx,zone[1]+24*dz)
            self.warnings=[r for r in self.warnings if dist(zone,r[1])>=4]
            self.warnings.append((now+eta+2.6,zone,radius,axis))
        self.warnings=self.warnings[-12:]

    def aftershock(self,ops,eligible,shells,plans,protected,cap):
        if cap<=0:return []
        # Only move the outside of a close group. Preserve the firing unit,
        # never displace a unit into another estimated footprint.
        wanted=[]
        for u in eligible:
            uid=u['id']
            if uid in protected or uid in self.spacing_until:continue
            if u.get('queued_orders') or u.get('engaged'):continue
            if u['order'] not in ('move','advance','hold','stop'):continue
            if plans.get(uid,{}).get('cmd') in ('attack','patrol','ground'):continue
            if u.get('fired_ago',10)<.45:continue
            pos=u['at']
            _,pt,reach,axis=min(self.warnings,key=lambda q:dist(q[1],pos))
            if dist(pt,pos)>reach*2+6:continue
            close=[q for q in eligible if q['id']!=uid and q['id'] not in protected
                   and u.get('sea',False)==q.get('sea',False) and dist(pos,q['at'])<reach+1.35]
            if len(close)<2:continue
            ax,az=direction(pos,axis)
            lateral=sum((pos[0]-v['at'][0])*az-(pos[1]-v['at'][1])*ax for v in close)
            if abs(lateral)<.75:continue
            signed=1 if lateral>0 else -1
            desc=ops.stats[u['kind']]
            speed=u['travel_speed']
            radius=body_radius(u,desc)
            for n in (3.25,2.5):
                dest=cell((pos[0]+signed*n*az,pos[1]-signed*n*ax))
                if any(dist(q['at'],dest)<2.3 for q in close):continue
                if exposure(pos,dest,speed,radius,shells)>.07:continue
                if dist(pt,dest)+.4<dist(pt,pos) and dist(pt,dest)<reach+radius:continue
                wanted.append((-abs(lateral),uid,u,dest))
                break
        return sorted(wanted,key=lambda v:v[:2])

    def spread_step(self,u,ops,blocks,team,reserved,gun):
        # Leave the centre of the formation in contact. Fan the crowded
        # flanks laterally, never order an entire wave back towards its base.
        pos=u['at']
        friends=[a for a in team if a['id']!=u['id'] and dist(pos,a['at'])<3.7 and
                 a.get('sea',False)==u.get('sea',False)]
        if len(friends)<2:return None
        ax,az=direction(pos,gun['at'])
        side=sum((pos[0]-v['at'][0])*az-(pos[1]-v['at'][1])*ax for v in friends)
        if abs(side)<.66:return None
        sign=1 if side>0 else -1
        advance=.75 if u.get('moving') else 0.
        for d in (3.3,2.3):
            dest=cell((pos[0]+ax*advance+az*d*sign,pos[1]+az*advance-ax*d*sign))
            if any(dist(dest,q)<2.25 for q in reserved):continue
            if sum(dist(dest,v['at'])<2.6 for v in friends)>=len(friends)-1:continue
            if route_open(ops,ops.stats[u['kind']],pos,dest,blocks):return dest
        return None
