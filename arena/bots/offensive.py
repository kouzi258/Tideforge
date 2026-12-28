"""Sustain a distant push with forward industry and an escorted gun line."""
from math import dist
from Phoenix import gap,nearest,heading,hp

# Operational variations are evaluated on paired development matches only.
class Offensive:
    def __init__(self,operations=0,sweep_method=0,**opts):
        super().__init__(**opts)
        self.operations=operations
        self.sweep_method=sweep_method
        self.heavy_target=None
        self.exposure=-1000.
        self.air_shield=-1000.
        self.rapid_push=False
        self.long_range=False
        self.late_stage=None
        self.live_hull=-1000.
        self.objective=None
        self.camp_site=None
        self.siege_purse=None
        self.advance_mode=False
        self.standoff=False
        self.last_halt=-1000.
        self.impulse=0.
        self.current_camp=None
        self.camp_warning=-1000.
        self.previous_bill=None
        self.forward_rig=None
        self.forward_at=None
        self.sent_at=-1000.
        self.last_rig=-1000.

    def finance(self):
        super().finance()
        self.late_finance()
        self.siege_purse=None
        self.standoff=False
        self.advance_mode=False
        self.camp_site=None
        self.objective=None
        if not self.operations or self.now<42 or not self.big:return
        targets=[(k,p,t) for k,p,t,sea in self.ops.sites.values()
                 if not sea and self.ops.on_land(p) and self.now-t<165 and
                   k in ('Base','Refinery','Plant','Factory','Barracks','Turret','Airfield','Academy','Lab','Bastion','Citadel','Orbital')]
        def reward(v):
            k,p,t=v
            risk=0 if k in ('Refinery','Turret','Bastion','Airfield','Factory') else 10
            return dist(self.hub,p)+risk+.13*(self.now-t)
        if targets:self.objective=min(targets,key=reward)[1]
        p=self.objective or self.enemy
        if self.remote or self.overseas or self.sea_dominant or self.down:return
        pressure=(self.local_force>1200 and self.scare or self.mine_risk>.68 or self.wound>70)
        if pressure:self.camp_warning=self.now
        if self.now-self.camp_warning<6:return
        self.standoff=bool(self.objective and (self.now-self.siege_seen<70 or self.now>128) or
                           self.now>228 and self.ops.visited)
        self.advance_mode=bool(self.income and (self.standoff or self.cash>3600 and self.now>=52))
        if not self.advance_mode:return
        if self.operations in (1,3,4,5):
            posts=[v for v in self.live if (v['kind'] in ('Barracks','Factory','Base','Refinery')
                  or v['kind']=='Hauler' and v.get('anchored')) and self.ops.on_land(v['at'])
                  and self.span*.57>dist(p,v['at'])>21]
            if posts:self.camp_site=nearest(posts,p)['at']
        # Launch one production project at a time, only for a reachable front.
        if self.operations not in (2,3,4,5) or self.s['technology']<1:return
        n=self.n
        t=self.s['technology']
        safe=self.income>=2 or self.stream>38 or self.cash>4200
        if not safe and (self.now<180 or not self.standoff):return
        if self.anti_ship or self.air_risk>.62 and not self.aa_committed():return
        goal=None
        if not n('Factory') and not n('Academy') and not n('Tank') and self.cash>3700:goal='Factory'
        elif not n('Academy') and not self.pending['Refinery']:goal='Academy'
        elif not n('Factory'):goal='Factory'
        elif t>=3 and n('Bombard')<1+int(self.income>=2):goal='Bombard'
        elif t>=2 and n('Gun')<1:goal='Gun'
        elif t>=2 and not n('Lab') and self.now>135 and safe:goal='Lab'
        elif t>=3 and n('Bombard')<3:goal='Bombard'
        elif not n('Tank') and not self.pending['Academy'] and self.mobile_value<2800:goal='Tank'
        elif self.camp_site and self.income>=2 and n('Factory')<2 and not any(
             u['kind']=='Factory' and dist(u['at'],self.camp_site)<40 for u in self.live):goal='Factory'
        if goal is None or self.pending[goal]:return
        spec=self.ops.stats[goal]
        if any(not self.count[r] for r in spec['requires']):return
        if spec['class']=='building':
            if not self.bases:return
            if self.industrial()+spec['power']<0:
                if self.pending['Plant']:return
                goal='Plant'
        elif not self.count['Factory']:return
        self.siege_purse=goal
        if self.previous_bill!=goal:
            self.intel_log('mobilize',goal,self.cash)
            self.previous_bill=goal

    def navigate(self):
        # A second yard can travel while the first keeps both construction
        # queues. Give it the short inland route to an occupied observation
        # post, or to a midpoint just outside a known enemy gun line.
        if self.operations in (4,5) and self.big and self.count['Base'] and self.now>34:
            rig=next((u for u in self.live if u['kind']=='MCV' and (self.forward_rig==u['id'] and self.now-self.sent_at<=104 or
                     self.forward_rig is None and self.now-self.sent_at>74 and u['id'] not in self.journey
                     and not self.route_order and hp(u)>.85)),None)
            if rig:
                if self.forward_rig is None:
                    p=self.objective or self.enemy
                    ratio=.33 if self.operations==4 else .22
                    town=[u['at'] for u in self.live if u['kind']=='House' and u.get('passengers') and
                          self.span*.55>dist(p,u['at'])>33]
                    stop=(heading(min(town,key=lambda q:abs(dist(p,q)-64)),rig['at'],14) if town else
                          heading(p,rig['at'],max(45,self.span*ratio)))
                    self.forward_rig=rig['id']
                    self.forward_at=self.ops.bounds(stop)
                    self.sent_at=self.now
                    self.motion_log('transfer','forward',rig['id'],[round(z)for z in stop],round(dist(stop,rig['at'])))
                if not rig.get('emp') and not rig.get('rooted'):
                    threatened=hp(rig)<.66 or any(e['kind'] in ('Gun','Tank','Rocket','Bastion','Turret','Sapper') and
                              gap(e,rig)<16 for e in self.contacts)
                    if threatened or dist(rig['at'],self.forward_at)<7 or self.now-self.sent_at>90:
                        self.ops.deploy(self.s,rig,self.orders)
                    else:self.steer(rig,self.forward_at)
                self.reserve_rig(rig)
                return
        if self.forward_rig is not None:
            base=next((u for u in self.own if u['id']==self.forward_rig),None)
            if not base or base['kind']=='Base' and base['ready'] or self.now-self.sent_at>104:
                if base and base['kind']=='Base':
                    self.motion_log('dock','forward',base['id'],[round(z) for z in base['at']],int(base['hp']))
                self.forward_rig=None
                self.ride_ready=max(self.ride_ready,self.now+30)
            elif not self.route_order:return
        return super().navigate()

    def budget_line(self,channel,land,grid):
        if self.heavy_target:
            k=self.heavy_target
            if channel=='main' and k in ('Factory','Lab','Plant','Academy') and not self.pending[k] and self.no_site.get(k,-1)<=self.now:
                return k
            if channel=='defense' and k=='Orbital' and grid>=40 and not self.n(k):return k
        k=self.siege_purse
        if k and channel=='main' and land and k in ('Factory','Plant','Academy','Lab') and not self.pending[k]:
            if self.no_site.get(k,-1)<=self.now:return k
        return super().budget_line(channel,land,grid)

    def worksite(self,k):
        if self.camp_site and k in ('Barracks','Factory','Turret','Bastion','Sam'):
            p=self.camp_site
            return heading(p,self.objective or self.enemy,-9 if k in ('Factory','Barracks') else 7)
        return super().worksite(k)

    def reinforce_post(self,lane):
        if self.advance_mode and self.front_online and self.outpost and lane=='main' and self.income>=2 and self.cash>2200 and self.n('Factory')<2 and not self.pending['Factory']:
            if not any(u['kind']=='Factory' and dist(u['at'],self.outpost[1])<32 for u in self.live):
                return 'Factory'
        return super().reinforce_post(lane)

    def buy(self,u,k,keep=0):
        if self.long_range and self.adapt:
            under_fire=self.mine_risk>.3 or self.scare or self.crisis
            if k=='Gunship' and self.now-self.air_shield<42 and self.count[k]>=int(under_fire or self.air_risk>.55):
                return False
            if k in ('Cruiser','Frigate','Sub','Carrier') and self.estimate['ships']<660 and not self.naval_contact:
                if k in ('Frigate','Sub') or self.n('Cruiser')+self.n('Carrier')>=2:return False
            if self.heavy_target and k!=self.heavy_target and not self.pending[self.heavy_target]:
                # Keep cash for one finishable purchase, not every possible upgrade.
                optional=k in ('Turret','Sam','Bastion','Citadel','Gunship','Lab','Gun','Tank','Bomber',
                    'Airfield','Shipyard','Siege','Mortar','Marksman','Skyguard','Medic','Rifle','Rocket','Scout','Sapper','MCV','Cruiser')
                if k=='Sam' and self.air_risk>.4 and not self.n('Sam'):optional=False
                if k in ('Rocket','Rifle','Tank') and self.mobile_value<950:optional=False
                if k=='MCV' and not self.any_yard:optional=False
                if optional and not under_fire:keep=max(keep,self.ops.stats[self.heavy_target]['cost'])
        saving=self.siege_purse
        if self.advance_mode and not self.scare and not self.guard_alarm:
            if k in ('Turret','Bastion','Citadel') and self.n('Turret') and not self.front_online and self.cash<3300:return False
            if saving and not self.pending[saving] and k!=saving:
                discretionary=k in ('Turret','Bastion','Citadel','Orbital','Tank','Gunship','Scout','Mortar','Hero','Marksman','Rifle','Rocket','Siege','Barrage','Bombard','Gun')
                if k in ('Rifle','Rocket') and len(self.army)<4 and not self.garrisoned:discretionary=False
                if discretionary:keep=max(keep,self.ops.stats[saving]['cost'])
            if self.operations in (2,3,4,5) and k in ('Rifle','Rocket','Marksman','Mortar') and self.standoff:
                if self.n('Rifle')+self.n('Rocket')+self.n('Marksman')+self.n('Mortar')>=9 and self.cash<1800:return False
        return super().buy(u,k,keep)

    def industry_choice(self,b,choices,keep):
        if b['kind']=='Factory' and self.heavy_target in ('Gun','Bombard') and not self.pending[self.heavy_target]:
            choices[:]=[self.heavy_target]
            return 0
        if (self.operations in (4,5) and self.big and b['kind']=='Factory' and self.now-self.last_rig>100
                and self.cash>7200 and not self.scare and not self.pending['MCV'] and self.count['Base']==1
                and not self.count['MCV'] and self.income and self.now<180 and not self.route_order):
            choices[:]=['MCV']
            self.last_rig=self.now
            return 0
        if b['kind']=='Factory' and self.siege_purse in ('Tank','Gun','Bombard') and not self.pending[self.siege_purse]:
            choices[:]=[self.siege_purse]
            return 0
        return super().industry_choice(b,choices,keep)

    def move_column(self,fronts):
        super().move_column(fronts)
        if self.operations not in (1,3,4,5) or not self.standoff or not self.objective:return
        p=self.objective
        guns=[u for u in fronts if u['kind'] in ('Gun','Bombard','Mortar','Barrage')
              and dist(u['at'],p)<min(139.,self.span*.48) and self.ops.accessible(u,p) and not u.get('emp')]
        if not guns:return
        def sort(u):
            k=u['kind']
            return (dist(u['at'],p)-self.ops.stats[k]['weapon']['range']-12*(k=='Bombard'),u['id'])
        leader=min(guns,key=sort)
        near=dist(leader['at'],p)
        backup=[v for v in fronts if v['kind'] in ('Tank','Siege','Rocket','Hero','Rifle','Flak','Marksman','Skyguard')
                and dist(v['at'],leader['at'])<=48 and self.ops.accessible(v,leader['at'])]
        escort=[v for v in backup if dist(v['at'],leader['at'])<20]
        # Never pull a contact out of a fight, nor require the entire army
        # to come home. Only uncommitted troops in this immediate area wait.
        if self.current_camp is None or dist(self.current_camp,p)>30:
            self.current_camp=p
            self.last_halt=self.now
        wait=near>35 and len(escort)<2 and self.now-self.last_halt<12 and self.now>self.impulse
        if not wait and self.now>self.impulse:
            self.impulse=self.now+27
            self.last_halt=self.impulse
            self.intel_log('assault',len(backup)+len(guns),[round(x)for x in p])
        for u in guns+backup:
            uid=u['id']
            if uid in self.used or u.get('engaged') or u.get('emp') or u.get('aboard'):continue
            if any(gap(u,e)<11 for e in self.dangerous):continue
            d=dist(u['at'],p)
            if u in guns:
                reach=self.ops.stats[u['kind']]['weapon']['range']
                if d<reach:continue
                if wait and d<=near+6:aim=u['at']
                else:aim=heading(p,u['at'],reach-2.5)
            else:
                if d<14:continue
                aim=heading(p,leader['at'],max(9,min(near-7,near*.89)))
                if d+6<dist(aim,p):aim=u['at']
            if not self.ops.accessible(u,aim):continue
            if dist(u['at'],aim)>3:self.move(u,aim,'advance')
            elif u.get('moving'):self.orders.append(dict(cmd='hold',units=[uid]))
            self.used.add(uid)

    def late_finance(self):
        self.long_range=False
        self.heavy_target=None
        self.rapid_push=False
        mode=self.sweep_method
        if not mode or not self.adapt or self.now<50:return
        if self.airdenied:self.air_shield=self.now
        if self.estimate['fort']>=700 or self.fort_line or self.enemy_static:self.exposure=self.now
        if self.naval_contact or self.estimate['ships']>=900:self.live_hull=self.now
        inland=any(not wet and k in ('Refinery','Base','Factory','Barracks','Turret','Sam','Bastion') for k,p,t,wet in self.ops.sites.values())
        if not self.big or self.down or self.remote or self.overseas:return
        if not inland and self.now-max(self.air_shield,self.exposure)>25:return
        if not self.income or self.now-self.live_hull<28 and not self.n('Mariner') and self.naval_contact:return
        long_defense=self.now>165 and (self.now-self.exposure<60 or self.now-self.air_shield<58)
        late=self.now>300 and self.income>=2 and self.any_yard
        early=mode in (3,4) and self.now>=76 and self.income>=2 and self.cash>6100 and self.now-self.exposure<40
        self.long_range=bool(long_defense or late or early)
        if not self.long_range:return
        self.rapid_push=mode>=2
        if mode==1 or self.crisis and self.local_force>890 or self.scare or self.mine_risk>.3:return
        if self.income<2 and self.cash<4500:return
        if not self.n('Refinery') or not self.any_yard or self.cash<450 and self.mobile_value<1200:return
        if self.air_risk>.64 and self.aa_committed()<2:return
        n=self.n
        tech=self.s['technology']
        # Keep the current stream of units while tech is already in progress.
        k=None
        if not n('Factory') and not self.pending['Academy']:k='Factory'
        elif not n('Academy'):k='Academy'
        elif tech>=2 and not n('Lab') and (self.now>220 or self.cash>5100 or n('Gun')):k='Lab'
        elif tech>=3 and n('Bombard')<1:k='Bombard'
        elif tech>=3 and self.income>=3 and self.now>290 and self.mobile_value>1800 and not n('Orbital'):k='Orbital'
        elif tech>=3 and n('Bombard')<3:k='Bombard'
        elif tech>=2 and n('Gun')<2:k='Gun'
        if not k or self.pending[k]:return
        spec=self.ops.stats[k]
        if any(not self.count[r] for r in spec['requires']):return
        if k in ('Gun','Bombard'):
            if not self.count['Factory']:return
            if self.mobile_value<520 and self.estimate['ground']>2800:return
        else:
            lane='defense' if k=='Orbital' else 'main'
            if not any(not any(v['lane']==lane for v in b['queue']) for b in self.bases):return
            if self.industrial()+spec['power']<0:
                if self.pending['Plant']:return
                k='Plant'
        if self.no_site.get(k,-1)>self.now:return
        if self.late_stage!=k:
            self.intel_log('pivot',k,self.cash)
            self.late_stage=k
        self.heavy_target=k

    def breach_fire(self,fronts):
        # Keep indirect-fire units near their maximum range. Avoid movement
        # orders that overwrite shots, salvo orders or contact micro.
        if not self.rapid_push and not (self.sweep_method==4 and self.big and self.now>65):return
        if self.scare and self.local_force>1350:return
        goals=[(k,p,t) for k,p,t,wet in self.ops.sites.values() if not wet and self.now-t<115 and
               k in ('Turret','Bastion','Citadel','Airfield','Factory','Refinery','Plant','Sam','Barracks','Base','Orbital')]
        if not goals:return
        for u in fronts:
            k=u['kind']
            uid=u['id']
            if uid in self.used or u.get('engaged') or u.get('emp') or u.get('aboard'):continue
            if k not in ('Gun','Bombard','Mortar','Barrage'):continue
            chosen=min(goals,key=lambda g:dist(g[1],u['at'])+.20*(self.now-g[2])-
                         (9 if g[0] in ('Refinery','Factory','Plant','Turret','Bastion','Airfield')else 0))
            d=dist(u['at'],chosen[1])
            reach=self.ops.stats[k]['weapon']['range']
            if d<reach-1 or d>200 or any(gap(u,v)<10 for v in self.dangerous):continue
            dest=heading(chosen[1],u['at'],reach-2)
            if not self.ops.accessible(u,dest):continue
            if dist(u['at'],dest)>2:self.move(u,dest,'advance',4)
            self.used.add(uid)
