"""Follow a broken enemy line with a mine, reconnaissance and stand-off fire.

All contacts are from the current seat. A cleared starting point is evidence of
displacement, never proof of victory. Safe periods finance one executable order
at a time. Do not let an unrelated replacement queue spend those funds.
"""
from math import cos, sin, pi, dist
from Phoenix import gap, hp, heading, nearest
from operations import can_damage
from botkit import sites

ECONOMY=2048
AIR_WING=4096
PRODUCTION=('Base','Refinery','Factory','Airfield','Shipyard','Lab','Academy','Barracks')
HARBOUR=('Base','Refinery','Factory','Airfield','Shipyard','Lab','Academy','Sam','Turret','Citadel','Bastion')

from continuity8 import Continuity

class Consolidation(Continuity):
    def after_contact(self):
        """The off-site project survives a save with its site and patrol history."""
        if not self.safety&(ECONOMY|AIR_WING) or self.s.get('blitz'):return
        c=self.offsite.setdefault('follow',dict(until=-1.,bill=None,probe=-1.,wing={},
                                losses=[],visited={},guns={},out=-1.,route={}))
        now=self.now
        c['bill']=None
        planes={u['id']:u['at'] for u in self.live if u['kind']=='Gunship'}
        previous=c['wing']
        c['wing']=planes
        c['losses']=[(t,p) for t,p in c['losses'] if now-t<132]
        for i,p in previous.items():
            if i not in planes:
                c['losses'].append((now,p))
                self.intel_log('wing-loss',i,[round(a) for a in p])
        # Operations clears a static contact only when a friendly scout
        # actually sees the vacated tile. Time does not destroy a tower.
        armor=self.ops.stats['Gunship']['armor']
        guns={}
        for uid,(k,p,t,h,w) in self.roster_seen.items():
            unit=self.ops.enemies.get(k)
            if not unit:continue
            weapon=unit.get('weapon',{})
            if not weapon.get('vs',{}).get(armor,{}).get('direct',0):continue
            if unit['class']=='building':
                if uid not in self.ops.sites:continue
            elif now-t>=(9 if k=='Interceptor' else 21):continue
            guns[uid]=(p,t,weapon['range'],k)
        c['guns']=guns
        # A confirmed threat or a pair of recent losses in one sector is
        # enough to change the route, even if no shooter survived in vision.
        losses=c['losses']
        c['blocked']=bool(c['guns'] or self.airdenied or len(losses)>=2)
        shore=any(self.ops.offshore(p) for k,p,t,w in self.ops.sites.values() if k in HARBOUR)
        saw_works=any(k in PRODUCTION or k=='MCV' for k,p,t,h,w in self.roster_seen.values())
        missing=saw_works and self.ops.visited and not any(
            k in PRODUCTION and now-t<55 for k,p,t,w in self.ops.sites.values())
        c['coast']=bool(self.overseas or self.remote or shore and c['blocked'])
        # A distant target is not a local emergency. A real incursion, lost
        # income, naval assault or missing air cover can always break escrow.
        if now>=82 and (c['coast'] or missing or self.stranded and saw_works or
                         len(losses)>=2 and c['blocked']):
            c['until']=now+85
        c['front']=bool(now<c['until'] and self.safety&ECONOMY)
        c['secure']=bool(c['front'] and self.income and self.any_yard and not
            (self.down or self.crisis or self.scare or self.guard_alarm or self.mine_risk>.46 or
             self.wound>30 or self.anti_ship and self.naval_contact and not self.light_fleet and not self.n('Mariner')
             or self.air_risk>.53 and not self.aa_committed()))
        if c['secure'] and self.income<2:self.do_expand=True
        if not c['secure']:c.pop('site',None)
        if c['front'] and now-c.get('logged',-999)>38:
            self.intel_log('follow-through',self.income,int(c['coast']),int(c['blocked']),int(c['secure']))
            c['logged']=now

    def advance_budget(self):
        return self.safety&ECONOMY and self.offsite.get('follow',{}).get('secure',False)

    def propose_move(self,yard,plan):
        result=super().propose_move(yard,plan)
        if not self.advance_budget() or yard['kind']!='Base' or self.any_yard>1:return result
        # Do not repeatedly pack at the coordinates of the last, now empty,
        # enemy base. Emergency extraction is handled by deploy(), separately.
        if result in ('coast','gate') and (dist(yard['at'],plan['raid'])<29 or
            not any(dist(p,plan['raid'])<32 and self.now-t<50 for k,p,t,w in self.ops.sites.values())):
            return 'stay'
        if self.offsite['follow'].get('site') is not None and result not in ('stay','support'):
            return 'stay'
        return result

    def claim_pad(self):
        """Only hold a mine budget when construction is legal at a real pad."""
        c=self.offsite['follow']
        if not self.bases or not self.refs or self.pending['Refinery'] or not self.do_expand or (
                self.no_site.get('Refinery',-1)>self.now):
            c.pop('site',None)
            return
        # A survey may outlive a scarce 2500-credit payment. Recheck the
        # site instead of discarding it at the travel timeout.
        held={r['mine'] for r in self.refs}
        pads=[m for m in self.mines if m['mine'] not in held and not
              any(dist(m['pad'],p)<17 and self.now-t<50 for k,p,t,w in self.ops.sites.values())]
        available=[u for u in self.live if u['kind'] in ('Base','Refinery') or
                   u['kind']=='Hauler' and u.get('anchored')]
        def score(m):
            p=m['pad']
            return (m['mine']!=c.get('site'),min(dist(p,u['at']) for u in available),m['mine'])
        for m in sorted(pads,key=score):
            if m['mine']!=c.get('site') and self.now<c['probe']:continue
            if not any(dist(m['pad'],u['at'])<43 for u in available) and m['mine']!=c.get('site'):continue
            if any(dist(m['pad'],e['at'])<18 for e in self.contacts):continue
            if not sites('Refinery',m['pad'],radius=2,limit=1):continue
            if c.get('site')!=m['mine']:self.intel_log('fund-site',m['mine'],self.cash)
            c['site']=m['mine']
            self.extension=(m['mine'],self.now)
            self.mine_hint=m['pad']
            return True
        c['probe']=self.now+2.
        c.pop('site',None)
        return False

    def prospect(self):
        if self.advance_budget() and self.claim_pad():return self.ops.stats['Refinery']['cost']
        return super().prospect()

    def plan_followup(self):
        """Buy the next useful link. A pending queue is not a second invoice."""
        if not self.advance_budget() or not self.bases:return
        c=self.offsite['follow']
        n=self.n
        # Choosing a real site outranks a replacement. At two mines switch
        # to fire support before overextending again on the same budget.
        pad=bool(self.mine_hint and self.do_expand and not self.pending['Refinery'])
        sea=c['coast'] or any(k in HARBOUR and self.ops.offshore(p)
                              for k,p,t,w in self.ops.sites.values())
        contested=bool(c['blocked'] and (sea or self.response=='siege'))
        desired=None
        if pad and self.income<2:desired='Refinery'
        elif self.income<2 and self.extension and not self.pending['Refinery'] and (
              self.now-self.extension[1]<42 and self.n('Hauler')>len(self.refs)):
            # Reserve only the part not expected to arrive while driving.
            return
        elif not n('Airfield') and sea and not c['blocked'] and self.land_access():
            desired='Airfield'
        elif contested and sea and not n('Shipyard') and self.no_site.get('Shipyard',-1)<self.now:
            desired='Shipyard'
        elif not n('Academy') and (self.income>=2 or contested):
            desired='Academy'
        elif contested and not sea and not n('Factory') and self.land_access():
            desired='Factory'
        elif contested and sea and self.count['Academy'] and self.count['Shipyard'] and n('Cruiser')<2:
            desired='Cruiser'
        elif pad and self.income<3:desired='Refinery'
        elif contested and not sea and self.count['Factory'] and self.count['Academy'] and n('Gun')<2:
            desired='Gun'
        elif self.income>=2 and self.count['Academy'] and not n('Lab') and (
              not contested or n('Cruiser') or n('Gun') or self.cash>=4200):
            desired='Lab'
        elif pad:desired='Refinery'
        if not desired or self.no_site.get(desired,-1)>self.now:return
        st=self.ops.stats[desired]
        if self.industrial()+st['power']<0:
            if n('Plant')>self.count['Plant']:return
            desired='Plant'
            st=self.ops.stats[desired]
        # trainable includes the *current* cash test. Waiting for membership
        # before saving would make a cheap replacement win every pay cycle.
        if any(not self.count[r] for r in st['requires']):return
        if self.cash>=st['cost'] and desired not in self.s['trainable']:return
        if st['factory']=='Base':
            if not any(not any(q['lane']=='main' for q in a['queue']) for a in self.bases):return
        elif not any(a['kind']==st['factory'] and not a.get('queue') and not a.get('emp') for a in self.live):return
        c['bill']=desired
        if c.get('previous')!=desired:
            self.intel_log('secure-order',desired,self.cash)
            c['previous']=desired

    def decide_build(self,channel):
        if channel=='main' and self.advance_budget():
            k=self.offsite['follow'].get('bill')
            if k and self.ops.stats[k]['factory']=='Base':return k
        return super().decide_build(channel)

    def reserve_unit(self,b,hold):
        if self.advance_budget():
            item=self.offsite['follow'].get('bill')
            if item and self.ops.stats[item]['factory']==b['kind']:
                self.buy(b,item)
                return True
        return super().reserve_unit(b,hold)

    def buy(self,u,k,keep=0):
        c=self.offsite.get('follow') if self.safety&(ECONOMY|AIR_WING) else None
        if c and k=='Gunship' and self.safety&AIR_WING and c['blocked'] and self.income and not (
            self.scare or self.crisis or self.anti_ship and self.naval_contact):
            # Permit a reconnaissance pair, not an endless stream of aircraft
            # to the same threat. Saturation requires other investment first.
            if self.income<2 or not self.count['Academy']:
                if self.n(k) or c['losses'] or self.n('Scout') or self.n('Lander'):return False
            elif self.n(k)>=2 and not (self.n('Cruiser') or self.n('Gun') or self.cash>5000):return False
            if len(c['losses'])>=2 and self.now-c['losses'][-1][0]<85:return False
        if k=='Shipyard' and self.safety&ECONOMY and self.cash>=self.ops.stats[k]['cost'] and (
                k in self.s['trainable'] and self.no_site.get(k,-1)<=self.now):
            if not self.find_port():return False
        if not c or not c['secure'] or not c['bill']:return super().buy(u,k,keep)
        bill=c['bill']
        if k==bill:keep=0
        elif (k=='Engineer' and not self.n(k) and self.target_house and
              self.target_house[-1] in ('Refinery','Factory','Airfield','Academy','Lab') and
              self.now-c.get('capture',-999)>48 and self.cash>=self.ops.stats[k]['cost']):
            # A visible, lightly defended enemy mine can pay off sooner than
            # a new one. Allow a single capture attempt, then resume saving.
            if not super().buy(u,k,0):return False
            c['capture']=self.now
            return True
        elif k not in ('Hauler','MCV') and not self.crisis_supply(k):
            cost=self.ops.stats[k]['cost']
            if k=='Wall' and self.rail_bid:cost=max(cost,self.rail_bid[2])
            if self.cash-cost<self.ops.stats[bill]['cost']:return False
        if not super().buy(u,k,keep):return False
        if k==bill:
            c['bill']=None
            c['previous']=None
            if k=='Refinery':c.pop('site',None)
            self.intel_log('order-paid',k,self.cash)
        return True

    def find_port(self):
        # Once the HQ has crossed the map the starting port can be hundreds
        # of cells beyond construction range. Check today's coastline first.
        target=self.ops.anchor
        bases=sorted(self.bases,key=lambda a:dist(a['at'],target))
        nearby=[b for b in self.live if b['kind']=='Refinery' or b.get('anchored')]
        for b in bases+sorted(nearby,key=lambda a:dist(a['at'],target))[:4]:
            legal=sites('Shipyard',b['at'],radius=46 if b['kind']=='Base' else 22,limit=12)
            if legal:
                self.offsite['port']=min(legal,key=lambda p:dist(p,target))
                return True
        self.no_site['Shipyard']=self.now+45
        self.offsite.pop('port',None)
        return False

    def air_zones(self,c):
        zones=[(p,r+3.8) for p,t,r,k in c['guns'].values() if r>0]
        for i,(t,p) in enumerate(c['losses']):
            if any(dist(p,q)<26 for t2,q in c['losses'][:i]) and not any(
                   dist(p,a)<r for a,r in zones):zones.append((p,19.))
        return zones

    @staticmethod
    def segment_gap(a,b,p):
        x,z=b[0]-a[0],b[1]-a[1]
        f=max(0.,min(1.,((p[0]-a[0])*x+(p[1]-a[1])*z)/max(.01,x*x+z*z)))
        return dist(p,(a[0]+f*x,a[1]+f*z))

    def wing_path(self,u,goal,zones):
        """A straight move may clip the battery even when its endpoint is safe."""
        a=u['at']
        goal=self.ops.bounds(goal)
        obstacles=[(dist(a,p)-r,p,r) for p,r in zones if self.segment_gap(a,goal,p)<r or dist(a,p)<=r+.7]
        if not obstacles:return goal
        delta,center,r=min(obstacles,key=lambda v:v[0])
        if delta<1.:
            # Get clear first. Pick another direction near a map edge.
            far=heading(center,a if dist(center,a)>1 else self.home,r+10)
            far=self.ops.bounds(far)
            if dist(far,center)>r+3 and all(dist(far,p)>v for p,v in zones):return far
        choices=[]
        for j in range(16):
            q=self.ops.bounds([center[0]+(r+7)*cos(j*pi/8),center[1]+(r+7)*sin(j*pi/8)])
            if dist(q,a)<3 or any(dist(q,p)<v+1 for p,v in zones):continue
            danger=sum(max(0.,min(dist(a,p),v)-self.segment_gap(a,q,p)) for p,v in zones)
            after=max(0.,r-self.segment_gap(q,goal,center))
            choices.append((dist(a,q)+dist(q,goal)+danger*50+after*.95,q))
        if choices:return min(choices,key=lambda v:v[0])[1]
        return self.ops.bounds(heading(center,a,r+12))

    def scout_pad(self,u,c,zones):
        # Check the flanks of a protected coast first, then the rest of the
        # resource network. A unit which got there already clears the errand.
        held={v['mine'] for v in self.refs}
        reach=self.ops.stats[u['kind']]['sight']-2
        for m in self.mines:
            i,p=m['mine'],m['pad']
            if dist(p,u['at'])<=reach:c['visited'][i]=self.now
        job=c['route'].get(u['id'])
        if job and job[2]>self.now and self.now-c['visited'].get(job[0],-999)>15 and (
             all(dist(job[1],p)>r+1 for p,r in zones)):
            if dist(u['at'],job[1])>5:return job[1]
            c['visited'][job[0]]=self.now
        options=[]
        for m in self.mines:
            i,p=m['mine'],m['pad']
            if i in held or self.now-c['visited'].get(i,-999)<34:continue
            if any(dist(p,v['at'])<12 for v in self.live if v.get('ready')):continue
            # Stand off at the far lip so the resource tile stays in sight.
            q=p
            for center,r in zones:
                if dist(q,center)<r+4:
                    q=self.ops.bounds(heading(center,q if dist(q,center)>0 else self.home,r+5))
            if dist(p,q)>reach or any(dist(q,a)<v for a,v in zones):continue
            clue=min([dist(p,pos)+(self.now-last)*.46 for k,pos,last,wet in self.ops.sites.values()]+[145])
            near=min(120,self.now-c['visited'].get(i,-999))
            options.append((clue*.65+dist(u['at'],q)*.53-near*.7,i,q))
        if not options:return
        _,i,q=min(options,key=lambda v:v[0])
        c['route'][u['id']]=(i,q,self.now+dist(u['at'],q)/8+17)
        self.intel_log('flank-scout',u['id'],i)
        return q

    def manage_wing(self):
        c=self.offsite.get('follow')
        if not c or not c['blocked'] or self.s.get('blitz'):return
        flyers=[u for u in self.army if u['kind']=='Gunship' and u['id'] not in self.used and
                not u.get('emp') and u.get('order') not in ('salvo','dive')]
        if not flyers:return
        zones=self.air_zones(c)
        if not zones:return
        # Mobile AA close to home deserves an intercept by available ground
        # units, not an automatic withdrawal of every aircraft everywhere.
        protect=bool(self.scare or self.crisis or self.guard_alarm)
        if protect and not c['coast']:return
        known=[p for k,p,t,w in self.ops.sites.values() if k in PRODUCTION and self.now-t<=55]
        at=known[0] if known else self.ops.anchor
        if not c['coast'] and not c['losses'] and not any(dist(at,p)<r+18 for p,r in zones):return
        # Keep a single spotter. Replacements join the wing rather than
        # re-entering the last known fire arc one at a time.
        ids={u['id'] for u in flyers}
        c['route']={uid:v for uid,v in c['route'].items() if uid in ids}
        if c.get('scout') not in ids:
            c['scout']=max(flyers,key=lambda u:hp(u)*90-dist(at,u['at']))['id']
        watch=c['scout']
        centers=self.bases+self.refs
        base=nearest(centers,at) if centers else None
        rally=base['at'] if base else self.home
        group=[v for v in flyers if v['id']!=watch]
        together=sum(dist(v['at'],rally)<26 for v in group)
        if together>=3 and self.now>=c['out']:
            c['out']=self.now+max(22.,dist(at,rally)/8+16)
            c['detachment']=[v['id'] for v in group if dist(v['at'],rally)<26]
            self.intel_log('wing-sortie',together)
        arm=self.ops.stats['Gunship']
        for u in flyers:
            pos=u['at']
            uid=u['id']
            if protect and any(gap(e,u)<27 for e,p,d in self.hotspots):continue
            self.used.add(uid)
            if any(dist(pos,p)<=r+.7 for p,r in zones):
                self.move(u,self.wing_path(u,pos,zones),'move',1.4)
                continue
            close=[v for v in flyers if gap(v,u)<19]
            raid=bool(uid in c.get('detachment',()) and self.now<c['out'] and len(close)>1)
            candidates=[]
            for e in self.s['enemy']:
                if not can_damage(arm,e,self.ops.enemies) or e['id'] in c['guns']:continue
                priority={'Hauler':24,'Refinery':23,'Engineer':17,'MCV':13,'Base':11,'Plant':10,
                          'Airfield':10,'Shipyard':10,'Factory':9,'Lab':9,'Academy':9}.get(e['kind'],0)
                if not priority and not raid:continue
                if gap(u,e)>(63 if raid else 29):continue
                if any(dist(p,e['at'])<r+1.5 or self.segment_gap(pos,e['at'],p)<r for p,r in zones):continue
                candidates.append((gap(u,e)-priority,e))
            if candidates:
                self.attack(u,min(candidates,key=lambda v:v[0])[1])
                continue
            goal=None
            if raid:
                soft=[p for p in known if all(dist(p,q)>r+2 for q,r in zones)]
                if soft:goal=min(soft,key=lambda p:dist(pos,p))
            if uid==watch and not protect:goal=self.scout_pad(u,c,zones)
            if goal is None:goal=rally
            if dist(pos,goal)>5:self.move(u,self.wing_path(u,goal,zones),'move',1.6)
            elif u.get('order') in ('attack','advance'):self.move(u,pos,'move')
