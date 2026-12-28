"""Parallel flanks for an ore lane. Coordinate system from public pad positions."""
from math import dist
from botkit import sites

def layout(mine,offset,n,side=0):
    a,b=mine['load'],mine['unload']
    mid=[(x+y)/2 for x,y in zip(a,b)]
    dx,dz=[(y-x)/dist(a,b)for x,y in zip(a,b)]
    def rail(sign):
        return [[int(round(mid[0]+dx*t+sign*offset*dz)),int(round(mid[1]+dz*t-sign*offset*dx))]
                for t in range(1-n,n,2)]
    return [rail(1),rail(-1)]

def trim(line,probe):
    # A cliff next to the mine can already close half the lane. Only commit
    # a consecutive run, and only if every centre is a legal site.
    chunks=[[]]
    for pt in line:
        best=probe(pt)
        if best and dist(best[0],pt)<.01:chunks[-1].append(pt)
        else:chunks.append([])
    return max(chunks,key=len)


def tile(p):
    return (int(round(p[0])),int(round(p[1])))

def enclosure(grid,mine,blocks):
    """Component of the public ore lane, or an empty set for an open lane.
    Uses World::rebuild footprint rounding. Four neighbours suffice because
    a diagonal cannot pass through a blocked corner. No hidden entities.
    """
    if mine['sea'] or not blocks:return set()
    pad=tile(mine['pad'])
    sx,sz=tile(mine['load'])
    end=tile(mine['unload'])
    x0,z0=grid['origin']
    area=grid['amphibious']
    blocked={(pad[0]+x,pad[1]+z) for x in range(-3,4)for z in range(-2,3)}
    for a,b in blocks:
        for i in range(a-1,a+2):
            for j in range(b-1,b+2):blocked.add((i,j))
    if (sx,sz) in blocked:return set()
    cells={(sx,sz)}
    frontier=[(sx,sz)]
    while frontier:
        x,z=frontier.pop()
        if max(abs(x-sx),abs(z-sz))>=10:return set()
        for p in ((x+1,z),(x-1,z),(x,z+1),(x,z-1)):
            if p in cells or p in blocked:continue
            i,j=p[0]-x0,p[1]-z0
            if 0<=j<len(area) and 0<=i<len(area[0]) and area[j][i]=='1':
                cells.add(p)
                frontier.append(p)
    # A closed ore pocket that strands the hauler is not a defence.
    return cells if end in cells else set()

def proposal(g,m,existing,probe,approach=None):
    """Choose the smallest legal continuous flank per side, including rock.
    Probe only the six candidate centres. The first and last delivery tiles
    remain connected. Never rely on a moving troop to plug a gap.
    """
    if m['sea'] or enclosure(g,m,existing):return []
    rails=[]
    for line in layout(m,3,3):
        options=[[]]
        segment=[]
        for p in line:
            if tile(p) in existing:
                segment=[]
                continue
            best=probe(p)
            if not best or dist(p,best[0])>.01:
                segment=[]
                continue
            segment=segment+[p]
            for i in range(len(segment)):options.append(segment[i:])
        rails.append(options)
    choices=[]
    for first in rails[0]:
        for second in rails[1]:
            parts=[p for p in (first,second)if p]
            if not parts:continue
            points=existing|{tile(p) for run in parts for p in run}
            if not enclosure(g,m,points):continue
            choices.append((sum(map(len,parts)),len(parts),parts))
    # If a shell cut a single hole on each far end, repair the pair in
    # separate steps. No partial wall is counted as guaranteed protection.
    if not choices:
        parts=[trim([p for p in run if tile(p) not in existing],probe)for run in layout(m,3,3)]
        pts={tile(p) for r in parts for p in r}
        if not pts or not enclosure(g,m,existing|pts):return []
        return [[p] for r in parts for p in r]
    result=min(choices,key=lambda v:v[:2])[2]
    if approach:
        result.sort(key=lambda run:min(dist(p,approach) for p in run))
    return result

def fence_tiles(units,m,placing=False):
    return {tile(u['at']) for u in units if u['kind']=='Wall' and (placing or u.get('ready',True)) and
            dist(u['at'],m['load'])<=10}

class MineScreen:
    def __init__(self,fencing=0,**opts):
        super().__init__(**opts)
        self.fencing=fencing
        self.rail_bid=None
        self.rail_work={}
        self.rail_balance=0
        self.rail_held=0
        self.rail_due=-100.
        self.rail_after=-100.
        self.secured=set()
        self.last_rail_order=-100.

    def ore_secure(self,s,worker,raid):
        if not self.fencing:return False
        idx=worker.get('mine')
        if idx is None or not 0<=idx<len(s['mines']):return False
        mine=s['mines'][idx]
        if mine['sea'] or not any(u['kind']=='Refinery' and u.get('mine')==idx and
              u.get('worker')==worker['id'] for u in s['own']):return False
        walls=fence_tiles(s['own'],mine)
        if not walls:return False
        cells=enclosure(self.ops.ground,mine,walls)
        return bool(tile(worker['at']) in cells and all(tile(u['at']) not in cells for u in raid))

    def check_seals(self):
        if not self.fencing:return
        secure=set()
        for ref in self.refs:
            idx=ref.get('mine')
            if idx is None or idx<0:continue
            m=self.mines[idx]
            walls=fence_tiles(self.own,m)
            if not walls:continue
            area=enclosure(self.ops.ground,m,walls)
            if area and not any(u['kind']=='MCV' and tile(u['at'])in area for u in self.s['enemy']):
                secure.add(idx)
        for i in sorted(secure-self.secured):self.explain('sealed',i)
        for i in sorted(self.secured-secure):self.explain('breach',i)
        self.secured=secure
        if self.respond_to and secure:
            pos=self.respond_to[2]
            if any(dist(pos,self.mines[i]['pad'])<3 for i in secure):
                # Free the escort. Other active threats near production are
                # still handled by the normal close-defence code.
                self.respond_to=None

    def prepare_rail(self):
        self.rail_bid=None
        self.rail_held=0
        if self.pending['Wall'] and self.rail_work and self.now<self.rail_due:
            # Hold the unpaid segments only while the kit is actually queued.
            self.rail_held=min(self.cash,self.rail_balance)
            self.cash-=self.rail_held
        if not self.fencing or not self.bases or self.pending['Wall'] or self.s.get('blitz'):return
        if self.now<self.rail_after or self.packing:return
        if self.air_risk>.52 and self.aa_committed()==0:return
        danger=[]
        targets={r['mine'] for r in self.refs if r.get('worker') and r.get('mine') is not None}
        # The small map permits an approach before a barracks-first refinery
        # finishes. Use its parallel defence queue, if the pad is in range.
        if not self.big and not self.refs and self.pending['Refinery'] and self.now<28:
            m=min(self.mines,key=lambda a:dist(a['pad'],self.s['home']))
            if dist(m['pad'],self.bases[0]['at'])<25 and (not self.mine_hint or dist(m['pad'],self.mine_hint)<3):
                targets.add(m['mine'])
        for idx in sorted(targets):
            if idx<0 or idx in self.secured:continue
            m=self.mines[idx]
            if m['sea']:continue
            at=m['load']
            tracks=[(dist(at,p)+3*(self.now-t),p) for k,p,t,h,sea in self.roster_seen.values()
                    if k=='MCV' and self.now-t<16 and dist(at,p)<115]
            d,approach=min(tracks,default=(1000.,self.enemy))
            if d<3:continue
            exists=fence_tiles(self.own,m,placing=True)
            # A forward base can be a feint. Do not wall every ore patch on
            # the map merely because the opposing yard once moved.
            commit=(self.guard_alarm and self.respond_to and dist(self.respond_to[2],m['pad'])<4)
            urgent=d<48 or (d<90 and commit)
            complete=bool(exists and self.now-self.last_rail_order<22)
            repair=bool(exists and d<90)
            early=(self.fencing>=2 and self.now<62 and
                   not self.production['Base'] and self.air_risk<.38 and self.mine_risk<.34)
            if self.fencing==3 and self.big and self.now<32 and not urgent:early=False
            if not (urgent or complete or repair or early):continue
            if idx not in {r.get('mine') for r in self.refs}:
                if not sites('Refinery',m['pad'],radius=1,limit=1):continue
            if not urgent and not complete and (self.scare or self.cash<300):continue
            if not urgent and self.fencing<4 and self.now>70 and not repair:continue
            danger.append((d,idx,m,exists,approach,urgent or complete or repair))
        if not danger:return
        d,idx,m,existing,approach,urgent=min(danger,key=lambda r:r[:2])
        self.rail_after=self.now+3
        plan=proposal(self.ops.ground,m,existing,
            lambda p:sites('Wall',p,radius=1,limit=1),approach)
        if not plan:return
        price=self.ops.stats['Wall']['cost']
        spend=price*sum(map(len,plan))
        if self.cash<spend or not urgent and self.cash<spend+70:return
        self.rail_bid=(idx,plan[0],spend)

    def decide_build(self,channel):
        if channel=='defense' and self.fencing and self.rail_bid and self.cash>=self.rail_bid[2]:
            return 'Wall'
        return super().decide_build(channel)

    def buy(self,u,k,keep=0):
        if k=='Wall' and self.fencing and self.rail_bid:
            idx,line,price=self.rail_bid
            if not super().buy(u,k,0):return False
            self.rail_work[u['id']]=(idx,line,self.now)
            self.rail_bid=None
            self.last_rail_order=self.now
            self.rail_after=self.now+1
            self.rail_due=self.now+4
            self.rail_balance=price-self.ops.stats['Wall']['cost']
            self.cash=max(0,self.cash-self.rail_balance)
            self.explain('seal-start',idx,len(line),price)
            return True
        return super().buy(u,k,keep)

    def place(self,b):
        uid=b['id']
        if self.fencing and uid in self.rail_work:
            idx,line,t=self.rail_work[uid]
            for i,q in enumerate(b['queue']):
                if q['kind']!='Wall':continue
                if q['progress']<1:break
                due=(len(line)-1)*self.ops.stats['Wall']['cost']
                self.cash+=self.rail_held
                self.rail_held=0
                points=trim(line,lambda p:sites('Wall',p,radius=1,limit=1))
                if len(points)==len(line) and self.cash>=due and self.now-t<5:
                    self.order(b,'wall',at=line[0],end=line[-1])
                    self.cash-=due
                    self.explain('seal-line',idx,line[0],line[-1])
                else:
                    self.order(b,'cancel',index=i)
                    self.rail_after=self.now+3
                del self.rail_work[uid]
                return
            else:
                del self.rail_work[uid]
        super().place(b)

    def blocked_lane(self,target,s=None):
        if not self.fencing or target['kind']!='Hauler':return False
        state=s if s is not None else self.s
        seen=state['enemy']
        if not any(v['kind']=='Wall' and dist(v['at'],target['at'])<9 for v in seen):return False
        mine=min(state['mines'],key=lambda m:dist(m['load'],target['at']))
        if dist(target['at'],mine['load'])>7:return False
        if not any(u['kind']=='Refinery' and dist(u['at'],mine['pad'])<=2 for u in seen):return False
        return tile(target['at']) in enclosure(self.ops.ground,mine,fence_tiles(seen,mine))

    def avoid_impossible_ram(self,s,orders):
        # Interrupt a stale crush order as soon as the last gap closes, even
        # between macro decisions. Guns can still shoot over these walls.
        if not any(v['kind']=='Wall' for v in s['enemy']):return orders
        targets={v['id'] for v in s['enemy'] if v['kind']=='Hauler' and self.blocked_lane(v,s)}
        if not targets:return orders
        safe=[a for a in orders if a['cmd']!='crush' or a.get('target') not in targets]
        busy={i for a in safe for i in a.get('units',())}
        stop=[]
        for u in s['own']:
            if u['id'] in busy or u.get('order')!='crush' or u.get('target') not in targets:continue
            stop.append(u['id'])
        if stop:safe.insert(0,dict(cmd='stop',units=stop))
        return safe[:64]
