"""Coastal recon, feints, island staging and marine raids.
No enemy cargo, orders, true visibility grid, opponent name or hidden funds.
"""
from math import dist, exp
from functools import lru_cache
from operations import direction,can_damage
from botkit import data

CARGO=('Rocket','Rifle','Mortar','Tank','Sapper','Engineer','Gun','Skyguard','Marksman','Hero','Warden')
PRIZE=('Shipyard','Refinery','Airfield','Barracks','Factory','Plant','Academy','Lab')
FIGHTERS=('Frigate','Cruiser','Carrier','Cutter','Sub','Gunship','Bomber','Mariner')
ROLES=('none','survey','feint','land','island')

@lru_cache(maxsize=4)
def shorelines(name):
    g=data(name+'-grid')
    ground,water=g['ground'],g['water']
    x0,z0=g['origin']
    rows=len(ground)
    cols=len(ground[0])
    points=[]
    # Use only public terrain. Ground and water are different pathfinder layers.
    # Leave a margin so the game can pick the nearest legal tile on unloading.
    rays=tuple((ux*d,uz*d) for d in (2,4,6,8) for ux,uz in ((1,0),(0,1),(-1,0),(0,-1)))
    for r in range(9,rows-9,3):
        for c in range(9,cols-9,3):
            if ground[r][c]!='1':continue
            for dx,dz in rays:
                if water[r+dz][c+dx]=='1':
                    points.append(((c+x0,r+z0),(c+x0+dx,r+z0+dz)))
                    break
    return points

def sea_tile(g,pt):
    x,z=(int(a+(.5 if a>=0 else -.5)) for a in pt)
    c,r=x-g['origin'][0],z-g['origin'][1]
    return 0<=c<g['width'] and 0<=r<g['height'] and g['water'][r][c]=='1'

@lru_cache(maxsize=8192)
def approach_shore(name,x,z,origin_x,origin_z):
    # A non-ground obstacle is not sea. A public shoreline always contains
    # legal ship cells, even when a target lies deep inside the continent.
    rows=shorelines(name)
    return min((sea for _,sea in rows), key=lambda p:
               dist((x,z),p)+.145*dist((origin_x,origin_z),p),default=None)

def coastal(ops,name,goal,start,region=None,avoid=None):
    pts=shorelines(name)
    if not pts:return None
    def rank(pair):
        land,sea=pair
        return dist(land,goal)+.12*dist(sea,start)+(70 if avoid and dist(land,avoid)<11 else 0)
    # Select the beach on the intended landmass, not a nearby rock.
    return min((pair for pair in pts if not region or ops.island(pair[0])==region),
               key=rank,default=None)

def midpoint(a,b,t):
    return [x+(y-x)*t for x,y in zip(a,b)]

def velocity(a,b):
    return direction(a,b) if dist(a,b)>.1 else (0,0)

class Expedition:
    def __init__(self,transport='auto',embark_at=40,wait_island=22,**opts):
        super().__init__(**opts)
        self.transport=transport
        self.embark_at=embark_at
        self.wait_island=wait_island
        self.ship_mode='none'
        self.next_option=-1000.
        self.passage_count=0
        self.dock_intent='none'
        self.boat_tickets=[]
        self.voyages={}
        self.marine_lock={}
        self.watches={}
        self.hazard=0.
        self.boats_seen={}
        self.boat_events=[]
        self.shore_cover={}
        self.unload_marks={}
        self.masked_ferry=set()
        self.suspicions={}
        self.dispatched=-1000.
        self.last_crew=-1000.
        self.last_cover=-1000.
        self.insertion={}
        self.forward_beach=None
        self.decoy_window=-1000.
        self.seaside={}
        self.sail_order='none'
        self.landing_count=0
        self.boat_seen_at=-1000.
        self.intercept_at=None
        self.boarding_signals={}
        self.beach_history={}
        self.wings_seen={}
        self.beach_body=None
        self.decoy_coast=None
        self.decoy_objective=None
        self.next_support=-100.
        self.patrol_target={}
        self.last_pulse={}
        self.just_landed={}

    def boat_log(self,event,*args):
        if len(self.boat_events)<140:self.boat_events.append([self.now,event,*args])

    def observe_sea(self):
        # Track motion. No inspection of passengers, orders, slots or manifests.
        now=self.now
        self.hazard=0.
        self.intercept_at=None
        self.incoming_transport=None
        self.alarm_beach=None
        self.beach_body=None
        evidence=self.boats_seen
        visible={v['id'] for v in self.s['enemy']}
        # Seeing troops disappear at a dock raises suspicion. Losing sight
        # of the entire dock does not tell us who boarded.
        prior=self.beach_history
        self.beach_history={v['id']:(v['kind'],v['at'],now) for v in self.s['enemy'] if v['kind'] in CARGO}
        self.boarding_signals={i:x for i,x in self.boarding_signals.items() if now-x<74}
        self.just_landed={i:x for i,x in self.just_landed.items() if x>now}
        for u in self.s['enemy']:
            if u['kind'] not in ('Lander','Lift'):continue
            uid=u['id']
            p=u['at']
            prev=evidence.get(uid)
            old=prev[0] if prev and now-prev[1]<=3 else p
            v=velocity(old,p)
            evidence[uid]=(p,now,v)
            if not prev or now-prev[1]>20:self.boat_log('sight',uid,[round(x)for x in p])
            self.boat_seen_at=now
            assets=[b for b in self.core if b['kind'] not in ('Hauler','MCV')]
            if not assets:continue
            obj=min(assets,key=lambda a:dist(p,a['at']))
            d=dist(obj['at'],p)
            guarding=sum(e['kind'] in FIGHTERS and dist(p,e['at'])<24 for e in self.contacts)
            closing=dist(old,obj['at'])>d+.08
            if prev and now-prev[1]<2:
                lost=sum(i not in visible and dist(pos,old)<7 and now-at<2 for i,(_,pos,at) in prior.items())
                if lost:
                    self.boarding_signals[uid]=now
                    self.boat_log('possible-load',uid,lost)
            risk=.22+.21*closing+.20*(d<22)+.12*min(2,guarding)+.14*(uid in self.boarding_signals)
            risk=min(.82,risk)  # No manifest. A full recall requires an actual landing.
            if d>54:risk*=.23
            first=self.suspicions.setdefault(uid,now)
            # Recent new bodies near a tracked boat warrant a full response.
            # Nearby standing garrisons and stale sightings do not.
            for e in self.contacts:
                if e['kind'] in CARGO and e['id'] not in prior and dist(e['at'],p)<12 and first<now:
                    self.just_landed[e['id']]=now+6
            new=[e for e in self.contacts if e['kind'] in CARGO and
                 dist(e['at'],p)<16 and (e['id'] in self.just_landed or
                    self.first_contact.get(e['id'],-100)>=max(now-5,first-1))]
            if (len(new)>=2 or any(u['kind']=='Engineer' for u in new)) and d<43:
                if not self.unload_marks.get(uid,0)>now:
                    self.boat_log('beach-contact',uid,[u['kind']for u in new])
                self.unload_marks[uid]=now+10
            if self.unload_marks.get(uid,0)>now:risk=1.
            if risk>self.hazard:
                self.hazard=min(1.,risk)
                self.incoming_transport=u
                self.intercept_at=obj['at']
                self.alarm_beach=p
                if new and risk>=.9:
                    self.beach_body=min(new,key=lambda u:(u['kind']!='Engineer',dist(u['at'],obj['at'])))
        self.boats_seen={u:q for u,q in evidence.items() if now-q[1]<45}
        if not self.incoming_transport and self.boats_seen and now-self.boat_seen_at<8:
            self.hazard=.14
        # A cargo craft or an isolated shipyard is a search lead. It is not
        # proof that a heavy strike fleet is on the way.
        if self.boats_seen and now-self.sea_signal>80 and not self.naval_contact:
            self.anti_ship=False
            if not self.overseas:
                self.sea_dominant=False
                self.maritime=False
        self.hotspots=[p for p in self.hotspots if p[0]['kind'] not in ('Lander','Lift')]
        if self.incoming_transport and not self.hotspots and self.hazard<.85:
            self.scare=self.crisis=self.hold=False
            self.last_ground=min(self.last_ground,now-self.cfg['memory']-1)
    
    def maritime_policy(self):
        self.observe_sea()
        if self.transport!='auto':
            mode=self.transport
        elif not self.proactive or self.scare or self.down:
            mode='none'
        elif self.sail_order!='none':
            mode=self.sail_order
        elif self.intel_due and self.income>=2 and self.posture in (2,3) and self.intent==2:
            mode='survey'
        elif self.overseas and self.income and self.cash>=3200:
            mode='land'
        else:mode='none'
        budget=(self.cash>=3450 or self.income>=2 and self.cash>=1350 or self.n('Shipyard') and self.cash>=1100)
        free=self.transport!='auto' or (self.income>0 and budget and not self.scare and not self.anti_ship and
                      not self.down and self.proactive and (self.any_yard or self.n('Shipyard')))
        ready=(free and self.now>=self.embark_at and not self.n('Lander') and
               self.now-self.dispatched>135 and self.maritime_window())
        if self.transport=='auto' and self.dock_intent=='none' and ready:mode=self.choose_expedition(mode)
        if mode=='island' and not self.ops.book['islands']:mode='land'
        if mode not in ROLES:raise ValueError(mode)
        self.ship_mode=mode
        if ready and mode!='none':
            if self.dock_intent=='none':
                self.boat_log('intent',mode,self.income,self.cash)
                self.last_crew=self.now
                self.dock_intent=mode
        if self.now-self.last_crew>68 and self.transport=='auto' and not self.n('Lander'):self.dock_intent='none'

    def choose_expedition(self,mode):
        if self.now<self.next_option:return 'none'
        if self.model in ('off',None):return mode
        from helm_net import read_model
        terms=read_model(self.model).get('expedition')
        if not terms:return mode
        import sea_value
        values=sea_value.evaluate(terms,sea_value.encode(self))
        # Reconsider on a strategic clock. Cheap polling would turn any
        # threshold into a nearly certain commitment within seconds.
        self.next_option=self.now+terms.get('interval',45)
        self.passage_count+=1
        choice=sea_value.decision(values,self.ops.book['islands'],mode,terms['margin'],terms['trust'])
        self.boat_log('option',choice,mode,[round(v,4) for v in values])
        return choice

    def assign_cover(self):
        v=self.incoming_transport
        if not v or not self.intercept_at or self.hazard<.36:return
        if self.beach_body and self.hazard>.89:v=self.beach_body
        crew=[]
        for u in self.army:
            if u['id'] in self.used or u.get('engaged') or u.get('aboard') or u.get('emp'):continue
            if not can_damage(self.ops.stats[u['kind']],v,self.ops.enemies):continue
            if u['kind'] in ('Gunship','Rocket','Tank','Mortar','Gun','Skyguard','Flak','Hero','Scout','Rifle'):
                d=dist(u['at'],self.intercept_at)
                if d<39 or self.hazard>.89 and d<67:crew.append((d,u['id'],u))
        quota=1 if self.hazard<.50 else 2 if self.hazard<.9 else 5
        chosen=sorted(crew)[:quota]
        if chosen and self.now-self.last_cover>=7:
            self.boat_log('screen',v['id'],round(self.hazard,2),len(chosen))
            self.last_cover=self.now
        for d,i,u in chosen:
            self.used.add(i)
            p=v['at']
            if dist(u['at'],p)<u.get('range',0)+1 or u['kind']=='Gunship':
                self.attack(u,v)
            else:
                post=midpoint(self.intercept_at,p,min(.77,9/max(1,dist(p,self.intercept_at))))
                if not self.ops.accessible(u,post):post=self.intercept_at
                self.move(u,post,'advance')

    def signal_flank(self,boat,trip,land,coast):
        if trip.get('signal') or self.scare or self.down:return
        # Estimate line of sight from publicly seen positions and unit sight
        # ranges. This is an arrival estimate, never a query of the other POV.
        arrival=dist(boat['at'],coast)/max(1,self.ops.stats['Lander']['speed'])
        observers=[v for v in self.s['enemy'] if dist(boat['at'],v['at'])<
                   self.ops.enemies.get(v['kind'],{}).get('sight',12)+5]
        if not observers and arrival>6.0:return
        targets=[]
        for eid,(k,p,t,sea) in self.ops.sites.items():
            if sea or k not in PRIZE+('Base',) or dist(p,land)<15:continue
            risk=sum(max(0.,22-dist(q,p))*exp(-(self.now-seen)/33.)
                     for e,q,seen,h,wet in self.roster_seen.values()
                     if e in ('Tank','House','Gun','Turret','Bastion','Citadel'))
            targets.append((risk+.033*dist(self.hub,p)-6*(k in ('Refinery','Plant'))-.06*dist(land,p),p))
        goal=min(targets)[1] if targets else self.anchor_mine['unload']
        if dist(goal,land)<14:goal=self.enemy
        self.decoy_objective=goal
        self.decoy_coast=land
        self.decoy_window=self.now+min(28,19+arrival)
        self.boat_log('signal',boat['id'],[round(x) for x in goal],len(observers),round(arrival,1))
        trip['signal']=True

    def diversion(self):
        if self.now>=self.decoy_window or self.scare or self.down or not self.decoy_objective:return
        goal=self.decoy_objective
        lead=[]
        for u in self.army:
            if u['id'] in self.used or u.get('engaged') or u.get('emp') or u.get('aboard'):continue
            if u['kind'] not in ('Tank','Rocket','Gun','Gunship','Hero','Sapper','Mortar','Barrage'):continue
            if not self.ops.accessible(u,goal) or u.get('order') in ('rush','dive','board','crush','garrison'):continue
            eta=dist(u['at'],goal)/max(1,self.ops.stats[u['kind']]['speed'])
            if eta<self.decoy_window-self.now+9:lead.append((eta,u['id'],u))
        count=0
        for _,uid,u in sorted(lead)[:5]:
            mark=self.pick(u)
            if mark:self.fight(u,mark)
            else:self.move(u,goal,'advance')
            self.used.add(uid)
            count+=1
        if count and self.now-self.next_support>=9:
            self.boat_log('flank',count,[round(z)for z in goal])
            self.next_support=self.now

    def sweep_coast(self,boat):
        points=[m['load'] for m in self.mines if m['sea']]+list(self.ops.book['ports'])
        # Public coastline for island landings plus recent sightings of a
        # migrating base or a fleet. Survey routes avoid known firing zones.
        for v in self.ops.book['islands']:
            p=v['at']
            seam=coastal(self.ops,self.s['map'],p,boat['at'],self.ops.island(p))
            if seam:points.append(seam[1])
        for k,p,t,h,wet in self.roster_seen.values():
            if wet and self.now-t<64 and k in ('Shipyard','Refinery','MCV','Base','Hauler'):points.append(p)
        def value(p):
            key=tuple(round(z/8) for z in p)
            last=max(self.seaside.get(key,-160),self.checked.get(tuple(round(z/7) for z in p),-160))
            attention=0.
            if self.locating:
                import recon
                mine=min(self.mines,key=lambda v:dist(v['load'],p))
                if dist(mine['load'],p)<12:attention+=18*recon.search_score(self,mine)
            for k,q,t,h,w in self.roster_seen.values():
                if self.now-t>70:continue
                weight=max(0,27-dist(p,q))*exp((t-self.now)/35)
                if k in FIGHTERS+('Turret','Bastion','Citadel','Tank','Rocket'):attention-=3.1*weight
                if k in ('Shipyard','Refinery','MCV','Base','Hauler'):attention+=1.5*weight
            return min(185,self.now-last)+attention-.32*dist(p,boat['at'])-.17*dist(p,self.enemy)
        goal=max(points,key=value)
        self.seaside[tuple(round(z/8) for z in goal)]=self.now
        return list(goal)

    def destination(self,boat,island=False):
        src=boat['at']
        goal=self.anchor_mine['pad']
        if island:
            view=self.ops.book['islands']
            alt=[p['at'] for p in view if self.ops.island(p['at']) not in (self.ops.mainland,0)]
            if not alt:
                alt=[m['pad'] for m in self.mines if not m['sea'] and self.ops.offshore(m['pad'])]
            if not alt:return None
            goal=min(alt,key=lambda a:dist(a,src)+.84*dist(a,self.enemy)+sum(
                max(0,58-dist(e['at'],a))*2 for e in self.contacts))
        else:
            unscreened=[]
            for uid,(kind,p,t,sea) in self.ops.sites.items():
                if kind not in PRIZE+('Base',) or sea:continue
                risk=sum(max(0,23-dist(p,q))*exp(-(self.now-at)/35)
                     for k,q,at,h,w in self.roster_seen.values() if k in ('Turret','Bastion','Citadel','House','Tank'))
                unscreened.append((risk+.045*dist(p,src)-6*(kind in ('Refinery','Plant')),uid,p))
            if unscreened:goal=min(unscreened)[2]
        region=self.ops.island(goal) or self.ops.mainland
        pair=coastal(self.ops,self.s['map'],goal,src,region)
        if not pair:return None
        return [*pair,goal]

    def sail(self,boat,p):
        if boat.get('order')=='move' and dist(p,boat.get('dest',p))<2 and boat.get('moving'):return
        if dist(boat['at'],p)>2.8:
            self.orders.append(dict(cmd='move',units=[boat['id']],at=self.ops.bounds(p)))
            
    def passengers(self,boat,trip):
        costs=self.ops.stats['Lander']['passenger_cost']
        ids=trip.get('picked',[])
        if ids:
            crew=[u for u in self.live if u['id'] in ids and not u.get('emp') and u.get('order')!='board']
        else:
            crew=[u for u in self.live if u['kind'] in CARGO and not u.get('emp') and not u.get('engaged')
                  and u.get('order') not in ('board','rush','dive','garrison','engineer','salvo')
                  and self.ops.island(u['at'])==self.ops.mainland and dist(u['at'],boat['at'])<(130 if self.big else 80)]
        priority={'Engineer':-15,'Mortar':-10,'Tank':-7,'Rocket':-5,'Gun':-8,'Skyguard':1,'Sapper':-3}
        crew.sort(key=lambda u:dist(boat['at'],u['at'])*.35+priority.get(u['kind'],0))
        free=boat.get('free_seats',8)
        chosen=[]
        grunts=len(self.army)
        for u in crew:
            slots=costs.get(u['kind'],0)
            if 0<slots<=free and (ids or self.transport!='auto' or grunts>4 or u['kind']=='Engineer'):
                chosen.append(u['id'])
                free-=slots
                if u['kind']!='Engineer':grunts-=1
        if chosen:
            self.orders.append(dict(cmd='board',units=chosen,target=boat['id']))
            trip['picked']=chosen
            trip['phase']='await'
            trip['marked']=self.now
            self.boat_log('board',boat['id'],chosen)
            return True
        return False

    def release_convoy(self,trip):
        for uid in trip['picked']:
            self.marine_lock.pop(uid,None)
            self.insertion.pop(uid,None)
        trip['picked']=[]

    def convoy(self,boat,trip):
        now=self.now
        uid=boat['id']
        mode=trip['mode']
        phase=trip['phase']
        aboard=list(boat.get('passengers',[]))
        if boat.get('emp'):return
        if phase=='gather':
            if self.passengers(boat,trip):return
            if now-trip['marked']<16:return
            trip.update(phase='out',mode='survey',marked=now)
            self.boat_log('sail-light',uid)
        if phase=='await':
            loading=any(u['id'] in trip['picked'] and u.get('order')=='board' for u in self.own)
            if loading and now-trip['marked']<26:return
            if not aboard:
                self.release_convoy(trip)
                trip.update(phase='out',mode='survey',marked=now)
                self.boat_log('boarding-failed',uid)
            else:
                trip.update(phase='out',picked=aboard,marked=now)
                self.boat_log('loaded',uid,len(aboard))
            return
        if phase=='camp':
            land,coast,goal=trip['route']
            for u in self.live:
                if u['id'] not in trip['picked']:continue
                if dist(u['at'],goal)>4:self.move(u,goal,'move')
                elif u.get('order')!='hold':self.orders.append(dict(cmd='hold',units=[u['id']]))
            danger=any(dist(e['at'],land)<14 for e in self.contacts)
            if now-trip['marked']>=self.wait_island or danger:
                trip.update(phase='gather',marked=now,islet=False,route=None)
                self.boat_log('leave-island',uid)
            return
        if phase=='unloading':
            if boat.get('order')=='unload' and now-trip['marked']<84:return
            if aboard:
                if now-trip['marked']<3:return
                trip['tries']+=1
                a,sea,goal=trip['route']
                alt=coastal(self.ops,self.s['map'],goal,boat['at'],self.ops.island(a),a)
                if alt and trip['tries']<4:
                    trip.update(phase='out',route=[*alt,goal],marked=now)
                else:trip.update(phase='out',route=None,islet=False,marked=now,tries=0)
                return
            fresh=[u for u in self.live if u['id'] in trip['picked']]
            if not fresh:
                self.release_convoy(trip)
                trip.update(phase='patrol',marked=now)
                return
            land,sea,goal=trip['route']
            self.landing_count+=1
            self.boat_log('island-cache' if trip['islet'] else 'landed',uid,len(fresh),
                          [round(z)for z in land])
            if trip['islet']:
                trip.update(phase='camp',marked=now)
                return
            self.release_convoy(trip)
            for u in fresh:
                self.insertion[u['id']]=(list(goal),now+34)
                self.move(u,goal,'advance' if u['kind']!='Engineer' else 'move')
            trip.update(phase='patrol',marked=now)
            return
        if phase in ('out','show'):
            if mode=='survey' and not aboard:
                trip.update(phase='patrol',marked=now-4)
                return
            if not trip['route']:
                trip['route']=self.destination(boat,trip['islet'])
                if not trip['route'] and trip['islet']:
                    trip['islet']=False
                    trip['route']=self.destination(boat)
                if not trip['route']:
                    trip['phase']='patrol'
                    return
            land,sea,goal=trip['route']
            d=dist(boat['at'],sea)
            if phase=='out':
                if not trip['islet'] and mode in ('feint','land','island'):
                    self.signal_flank(boat,trip,land,sea)
                if now-trip['marked']>160 or boat['hp']<boat['max_hp']*.25 and not aboard:
                    trip.update(phase='patrol',marked=now)
                    return
                if d>5.3:
                    self.sail(boat,sea)
                    return
                self.boat_log('approach',uid,mode,list(sea))
                if aboard:
                    self.order(boat,'use',at=list(land))
                    trip.update(phase='unloading',marked=now)
                else:
                    trip.update(phase='show',marked=now)
                    if mode=='feint':self.decoy_window=max(self.decoy_window,now+14)
                return
            if now-trip['marked']<(5 if mode=='feint' else 2) and boat['hp']>.68*boat['max_hp']:return
            trip.update(phase='patrol',marked=now)
        if trip['phase']=='patrol':
            if aboard:
                trip.update(phase='out',route=None,islet=False,marked=now)
                return
            if boat.get('moving') and now-trip['marked']<58:return
            if now-trip['marked']<3:return
            p=self.sweep_coast(boat)
            self.sail(boat,p)
            self.boat_log('patrol',uid,p)
            trip['marked']=now

    def transports(self):
        now=self.now
        active=[u for u in self.live if u['kind']=='Lander']
        self.marine_lock={}
        self.voyages={uid:d for uid,d in self.voyages.items() if any(u['id']==uid for u in active)}
        for u in active:
            uid=u['id']
            if uid not in self.voyages:
                mode=self.boat_tickets.pop(0) if self.boat_tickets else 'survey'
                self.voyages[uid]=dict(mode=mode,phase='gather' if mode in ('land','island') else 'out',
                      marked=now,picked=[],route=None,islet=mode=='island',tries=0)
                self.boat_log('sail',uid,mode)
            trip=self.voyages[uid]
            self.convoy(u,trip)
            for i in trip['picked']:self.marine_lock[i]=uid
        self.insertion={i:x for i,x in self.insertion.items() if x[1]>now}
        for u in self.live:
            uid=u['id']
            if uid not in self.insertion or u.get('emp'):continue
            p,end=self.insertion[uid]
            if u['kind']=='Engineer':
                options=[e for e in self.s['enemy'] if e['ready'] and e['kind'] in PRIZE]
                if options:
                    target=min(options,key=lambda e:dist(u['at'],e['at'])-6*(e['kind']=='Refinery'))
                    if u.get('order')!='engineer':self.grouped['engineer',target['id']].append(uid)
                else:self.move(u,p,'move')
            else:
                target=self.pick(u)
                if target:self.fight(u,target)
                elif not u.get('engaged'):self.move(u,p)
            self.marine_lock[uid]=0

    def protect_transfers(self):
        self.transports()
        self.live=[u for u in self.live if u['id'] not in self.marine_lock]
        self.army=[u for u in self.army if u['id'] not in self.marine_lock]

    def react(self,s,ops):
        quick=super().react(s,ops)
        if not self.marine_lock or s.get('blitz'):return quick
        result=[]
        for order in quick:
            if order.get('actor') in self.marine_lock:continue
            if 'units' in order:
                ids=[i for i in order['units'] if i not in self.marine_lock]
                if not ids:continue
                order=dict(order,units=ids)
            result.append(order)
        return result
