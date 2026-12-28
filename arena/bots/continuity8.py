"""Seat-local economics for remote construction, repairs and defense."""
from math import dist
from Phoenix import gap, hp, nearest
from botkit import sites

SUSTAIN=8192
RELIEF=16384

class Continuity:
    """Keep the builder until an order has actually been placed."""

    def is_watching(self,flag):
        return self.safety&flag and not self.s.get('blitz')

    def held_rig(self,truck):
        if self.pending['Refinery'] and truck.get('anchored'):return True
        if not self.extension:return False
        site,began=self.extension
        if any(b.get('mine')==site for b in self.refs):return False
        if self.now-began>82 and not self.pending['Refinery']:return False
        # Reserve only one project. A worker on its way across the map
        # can be reassigned if the last producing mine really went dry.
        if dist(truck['at'],self.mines[site]['pad'])>16:return False
        return bool(self.pending['Refinery'] or self.income and self.do_expand)

    def staff(self):
        if not self.is_watching(SUSTAIN):return super().staff()
        assigned={m[0]for m in self.fugitives.values()}
        gaps=[u for u in self.refs if not u.get('worker') and u['mine'] not in assigned and u['id'] not in self.sold]
        if not gaps or self.pending['Hauler']:return 0
        u=min(gaps,key=lambda b:sum(gap(b,v)<16 for v in self.contacts))
        if any(e['kind']=='MCV' and gap(u,e)<11 for e in self.contacts):return 0
        free=[a for a in self.live if a['kind']=='Hauler' and a.get('order')!='mine' and
              a['id'] not in self.fugitives and a['id'] not in self.using and not a.get('emp')]
        spare=nearest([a for a in free if not self.held_rig(a)],u['at'])
        if spare and (gap(u,spare)<48 or not self.income and self.cash<650):
            if spare.get('anchored'):self.order(spare,'use')
            else:self.orders.append(dict(cmd='mine',units=[spare['id']],mine=u['mine']))
            if self.extension and self.extension[0]==u['mine']:self.extension=None
            return 0
        # An idle captured refinery is also a producer. A worker built
        # locally arrives sooner than one dispatched from across the map.
        if not u.get('queue') and not u.get('emp') and self.buy(u,'Hauler'):
            self.explain('replace',u['mine'])
            return 0
        return self.ops.stats['Hauler']['cost']

    def project_pad(self,b,center,attempts):
        """The intended pad can disappear. Search other real construction
        zones before cancelling the fully paid kit, even beyond the HQ."""
        if not self.is_watching(SUSTAIN) or not attempts:return center
        held={u['mine']for u in self.refs}
        roots=self.bases+self.refs+[u for u in self.live if u.get('anchored')]
        pads=[m for m in self.mines if m['mine'] not in held and
              any(dist(v['at'],m['pad'])<46 for v in roots)]
        def rank(m):
            p=m['pad']
            near=sum(dist(e['at'],p)<24 for e in self.contacts)
            return near,dist(p,center),m['mine']
        # Bounded queries. With no available pad, the normal refund
        # deadline still applies and other production can resume.
        for m in sorted(pads,key=rank)[:4]:
            if sites('Refinery',m['pad'],radius=2,limit=1):
                self.extension=(m['mine'],self.now)
                return m['pad']
        return center

    def settle_workers(self):
        if not self.is_watching(SUSTAIN):return
        local={a['id']:a for a in self.live if a['kind']=='Hauler'}
        # Being assigned to a remote pad is different from running the
        # short mine route. Do not budget that stream during the approach.
        working=sum(r.get('worker') in local and gap(local[r['worker']],r)<17 for r in self.refs)
        if working<self.income:
            self.income=working
            self.stream=working*25+self.supply*6

    def maintenance(self):
        """Bound continuous repair cost per structure and in aggregate."""
        h=self.offsite.setdefault('upkeep',dict(records={},last=self.now,flip=-999.))
        elapsed=max(0,min(2,self.now-h['last']))
        h['last']=self.now
        recent=h['records']
        choices=[]
        current=[]
        for u in self.live:
            key=u['id']
            if not u.get('can_sell') or key in self.sold:continue
            kind=u['kind']
            fixing=u.get('repair')
            if fixing:current.append(u)
            if hp(u)>.97 and not fixing:continue
            record=recent.setdefault(key,dict(cost=0.,stop=-1.,t=self.now,hit=-999.))
            record['t']=self.now
            if fixing:
                # One repair tick costs 9 every 0.5 seconds. Estimate only
                # from this seat and measure recent commitment with decay.
                record['cost']+=elapsed*18
            else:record['cost']=max(0.,record['cost']-elapsed*3.)
            if self.damage.get(key,0)>0:record['hit']=self.now
            mine=kind=='Refinery' and u.get('worker')
            power=kind=='Plant' and self.spare_power<self.ops.stats[kind]['power']
            yard=kind=='Base' and self.any_yard==1
            alone=self.s['holdings']==1 and u.get('keeps_in_play')
            hard=kind in ('Turret','Bastion','Citadel','Sam')
            only=kind in ('Factory','Airfield','Barracks','Shipyard') and self.count[kind]==1
            fight=self.now-record['hit']<6
            vital=bool(only and u.get('queue') or power or mine or yard)
            life=bool(alone or (yard or mine and self.income<=1) and hp(u)<.48 and fight)
            # A finishing factory, the last yard and a productive mine can
            # justify spending more. Do not pay indefinitely for empty docks.
            value=2850 if yard else self.ops.stats[kind]['cost']
            limit=(.3 if vital else .2 if hard else .13)*value
            if not life:
                if record['cost']>=limit:
                    if fixing:record['stop']=self.now+25
                    continue
                if self.down or record['stop']>self.now:continue
                if self.income<=1 and self.cash<1500 and not (vital or hard and fight):continue
                if self.cash<(430 if fixing else 790):continue
                if kind=='Wall' or (not fixing and hp(u)>=.75) or hp(u)>.9:continue
                if not (vital or hard or only or u.get('queue') or self.cash>=3200):continue
            if self.cash<9:continue
            weight=90*life+18*vital+10*bool(mine)+8*(hard and fight)+4*only+5*bool(fixing)+9*(1-hp(u))
            choices.append((weight,key,u,life))
        h['records']={k:v for k,v in recent.items() if self.now-v['t']<95}
        # With one mine, two repairs can consume more than the whole flow.
        # During a long purchase plan, wait unless the asset is in danger.
        money=self.income*25+self.supply*6
        slots=min(3,int((money*.54+max(0,self.cash-2100)/80)//18))
        if self.cash>1050 and self.income:slots=max(1,slots)
        if self.income<2 and self.advance_budget() and self.cash<3000:slots=0
        wanted={}
        for _,key,u,life in sorted(choices,key=lambda x:(-x[0],x[1])):
            if life or len(wanted)<slots:wanted[key]=u
        for u in current:
            if u['id'] in wanted:continue
            self.order(u,'repair')
            recent[u['id']]['stop']=max(self.now+7,recent[u['id']]['stop'])
            if self.now-h['flip']>12:
                self.intel_log('upkeep-stop',u['kind'],u['id'],int(recent[u['id']]['cost']))
                h['flip']=self.now
        for u in wanted.values():
            if not u.get('repair'):self.order(u,'repair')

    def observe_contacts(self,s):
        if self.safety&RELIEF and not s.get('blitz'):
            # Capture can reverse ownership twice without changing the ID.
            # Mark only a refinery actually seen on the other side first.
            sites=self.offsite.setdefault('taken',{})
            current=set()
            for u in s['own']:
                if u['kind']!='Refinery':continue
                i=u['id']
                current.add(i)
                if i in self.roster_seen:sites[i]=s['seconds']
            for i in list(sites):
                if i not in current or s['seconds']-sites[i]>150:del sites[i]
        return super().observe_contacts(s)

    def salvage_capture(self):
        # A vulnerable outpost actively being retaken may be worth more
        # sold. Never liquidate a home mine on the basis of a scout or fog.
        taken=self.offsite.get('taken',{})
        if not taken or self.s['holdings']<=1 or self.pending['Refinery']:return
        for u in self.refs:
            if u['id'] not in taken or u['id'] in self.sold or not u.get('can_sell') or not u.get('sale_value'):continue
            if not any(r.get('worker') and r['id']!=u['id'] for r in self.refs):continue
            if any(gap(b,u)<30 for b in self.bases):continue
            e=nearest([v for v in self.s['enemy'] if v['kind']=='Engineer'],u['at'])
            if not e or gap(e,u)>6 or e.get('emp'):continue
            if any(gap(v,e)<9 and v['kind'] in ('Rifle','Scout','Tank','Marksman','Hero','Turret')
                   and not v.get('emp') and hp(v)>.28 for v in self.live):continue
            self.order(u,'sell')
            self.sold.add(u['id'])
            self.intel_log('deny-retake',u['id'],u['sale_value'])
            self.last_liquidation=self.now
            return True

    def nearby_raids(self):
        if self.now<42:return []
        targets=[u for u in self.live if u['kind'] in ('Refinery','Base','Hauler','Factory','Airfield',
                       'Shipyard','Barracks','Lab','Academy','Plant') and u['id'] not in self.sold]
        if not targets:return []
        raiders=[]
        for e in self.s['enemy']:
            k=e['kind']
            if k not in ('Tank','Gun','Siege','Bombard','Flak','MCV','Engineer','Sapper','Scout'):continue
            if e.get('sea') or e.get('emp'):continue
            u=nearest(targets,e['at'])
            d=gap(e,u)
            if d>(19 if k in ('Scout','Engineer','Sapper','MCV') else 32):continue
            if k=='MCV' and not (u['kind']=='Hauler' or self.guard_alarm or self.scare):continue
            raiders.append((d-10*(u['kind'] in ('Refinery','Hauler','Base')),e,u))
        return sorted(raiders,key=lambda q:q[0])

    def local_response(self):
        if not self.is_watching(RELIEF):return
        self.salvage_capture()
        raids=self.nearby_raids()
        if not raids:return
        # A fleet attacking a distant fortress cannot intercept a tank at
        # our own mine. Only count weapons that can reach this engagement.
        hard=('Tank','Gun','Siege','Bombard','Flak','MCV')
        history=self.offsite.setdefault('muster',[])
        history[:]=[r for r in history if self.now-r[0]<40]
        for _,e,asset in raids:
            armor=e['kind'] in hard
            if not armor and self.now<75:continue
            if e['kind']=='MCV' and self.now<128 and self.n('Rocket')>=2:continue
            kind='Rocket' if armor else 'Rifle'
            stops=('Tank','Rocket','Hero','Sapper','Gunship','Siege') if armor else ('Tank','Rifle','Marksman','Hero','Scout','Gunship','Turret')
            nearby=sum(1 if u['kind']==kind else 2 for u in self.live if u['kind'] in stops and
                       not u.get('emp') and hp(u)>.28 and gap(e,u)<26)
            want=min(4,2+sum(1 for _,v,b in raids if v is not e and v['kind'] in hard and gap(v,e)<20)) if armor else 1
            if nearby>=want or self.pending[kind] or sum(dist(e['at'],p)<38 for t,p in history)>=want:continue
            posts=[u for u in self.live if u['kind']=='Barracks' and not u.get('queue') and
                   u['id'] not in self.sold and not u.get('emp') and gap(u,e)<52]
            b=nearest(posts,e['at'])
            if not b or self.cash<self.ops.stats[kind]['cost'] or kind not in self.s['trainable']:continue
            if any(q.get('actor')==b['id']for q in self.orders):continue
            # Use the same engine legality, cost and pending count checks
            # as purchases. Bypass the strategic production preference for
            # one short local emergency order, without issuing twice.
            if self.direct_response(b,kind):
                history.append((self.now,e['at']))
                self.intel_log('local-response',e['kind'],asset['kind'],b['id'],kind)
                return

    def guard_response(self):
        if not self.is_watching(RELIEF):return
        for _,e,asset in self.nearby_raids()[:3]:
            armor=e['kind'] not in ('Scout','Engineer','Sapper')
            allowed=('Rocket','Tank','Hero','Siege') if armor else ('Rifle','Scout','Tank','Marksman','Hero')
            defense=[a for a in self.army if a['kind'] in allowed and a['id'] not in self.used
                     and not a.get('emp') and gap(a,e)<(43 if armor else 24) and
                     a.get('order') not in ('board','garrison','crush','dive','salvo')]
            for u in sorted(defense,key=lambda v:gap(v,e))[:3]:
                evade=self.ops.sidestep(self.s,u) if u['kind'] in ('Rifle','Rocket','Marksman') else None
                if evade:self.move(u,evade,'move')
                else:self.attack(u,e)
                self.used.add(u['id'])
