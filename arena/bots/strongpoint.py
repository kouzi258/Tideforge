"""Evaluate a fortified route against taking and protecting open ground.

Only public geometry, current contacts and this seat's remembered sightings.
No player identities, opposing queues, enemy passenger lists or absolute slots.
"""
from math import dist, cos, sin, pi
from Phoenix import gap, hp, heading, nearest
from operations import can_damage, direction
from minescreen import enclosure, fence_tiles, tile

BYPASS = 1 << 15
OUTPOST = 1 << 16
GROUND = 1 << 17
RESERVE = 1 << 18
GATE = 1 << 19
PATROL = 1 << 20
PICKET = 1 << 21
RECOVER = 1 << 22
INVEST = 1 << 23
FLEX = 1 << 24
PIVOT = 1 << 25
COLUMN = 1 << 26
CAMP = 1 << 27
GATEHOUSE = 1 << 28
AIR_WATCH = 1 << 29
MARGIN = 1 << 30
LAND = GATEHOUSE | AIR_WATCH | CAMP | PIVOT | COLUMN | BYPASS | OUTPOST | GROUND | RESERVE | PATROL | PICKET | RECOVER | INVEST | FLEX
WORKS = ('Turret','House','Bastion','Citadel')
FOOT = ('Rifle','Rocket','Skyguard','Mortar')
MOBILE = ('Tank','Siege','Hero','Scout','Rifle','Rocket','Skyguard','Flak','Sapper','Marksman')
INDIRECT = ('Mortar','Gun','Barrage','Bombard')
BUSY = ('board','crush','rush','garrison','dive','salvo','ground','build_fort')
SHIELD = ('Base','Refinery','Hauler','Factory','Airfield','Barracks','Academy','Lab')

def line_at(a,b,f):
    return [a[0]+(b[0]-a[0])*f,a[1]+(b[1]-a[1])*f]

def fixed_arc(enemy,kind):
    # The public roster gives the garrison range bonus. The particular
    # passengers are unknown. Expect AT infantry behind an occupied window.
    if kind=='House':return enemy['Rocket']['weapon']['range']+3
    return enemy[kind]['weapon']['range']

def select_points(ops,home,away,mines):
    """Rank a contested pad and a blockhouse covering traffic to it.
    Use the map's connected components, not the unit's current vision."""
    land=ops.island(home)
    pads=[m for m in mines if not m['sea'] and ops.island(m['pad'])==land and land]
    if not pads:return None,None
    def cost(m):
        p=m['pad']
        return max(dist(p,home),dist(p,away))+.4*abs(dist(p,home)-dist(p,away))
    mid=min(pads,key=cost)
    cross=mid['pad']
    choices=[a for a in ops.book.get('towns',()) if ops.island(a)==land]
    if not choices:return mid['mine'],None
    def score(a):
        d=dist(a,home)
        near=min(dist(a,m['pad']) for m in pads)
        route=dist(a,cross)
        guard=max((max(0,24-dist(a,m['at']))*(3 if m['service']=='supply' else .8)
                   for m in ops.book.get('facilities',()) if not m['sea']),default=0)
        # Pay a race penalty when our opponent starts closer. Do not send
        # the squad all the way through the far side's production area.
        return .46*route+.12*d+.19*max(0,d-dist(a,away))-guard-.9*max(0,26-near)
    point=min(choices,key=score)
    if dist(point,away)<.56*dist(point,home):return mid['mine'],None
    return mid['mine'],point

class Strongpoint:
    def ground_state(self):
        if 'land' not in self.offsite:
            goal,post=select_points(self.ops,self.s['home'],self.enemy,self.mines)
            self.offsite['land']=dict(goal=goal,post=post,screen={},garrison={},bypass={},
                forts={},last=-999.,supply=-999.,fallback=-999.,rally=-999.,guard={},
                order=-999.,bill=None,seen={},search={},visit={},lost=[],force={})
        return self.offsite['land']

    def read_front(self):
        super().read_front()
        if self.safety&LAND and not self.s.get('blitz'):self.read_ground()

    def read_ground(self):
        c=self.ground_state()
        now=self.now
        # A house may be abandoned, converted, or destroyed. A neutral or
        # friendly sighting cancels immediately. A tower obeys normal fog.
        forts=c['forts']
        for u in self.live+self.s['neutral']:
            if u['kind']=='House':forts.pop(u['id'],None)
        for uid,(k,p,t,sea) in self.ops.sites.items():
            if k in WORKS:forts[uid]=(k,p,t)
        for u in self.s['enemy']:
            if u['kind'] in WORKS:forts[u['id']]=(u['kind'],u['at'],now)
        for uid,(k,p,t) in list(forts.items()):
            if k!='House' and uid not in self.ops.sites and uid not in self.ops.contact:
                del forts[uid]
            elif k=='House' and now>t and (now-t>115 or
                any(dist(p,u['at'])<8.5 for u in self.live)):
                del forts[uid]
        c['known']=len(forts)
        if forts:c['last']=now
        c['bill']=None
        c['army']=sum(u['kind'] in ('Tank','Gun','Siege','Barrage','Bombard')
                      for u in self.army if not u.get('emp'))
        c['contest']=bool(self.big and self.income and not self.down and
            (forts or self.overseas or self.hunted or self.stranded))
        c['escalate']=bool(c['contest'] and not (self.crisis or self.scare or self.guard_alarm
                or self.mine_risk>.4 or self.wound>30 or self.anti_ship and self.naval_contact
                and not self.light_fleet and not self.n('Mariner') or self.air_risk>.53 and not self.aa_committed()))
        if self.safety&GROUND and c['escalate'] and self.now>=58:
            if self.income<3:self.do_expand=True
            f=self.offsite.get('follow')
            if f and not f['secure'] and self.any_yard and self.income<3:
                f.update(secure=True,front=True)

        if self.safety&INVEST:self.invest_line(c)

    def take_ground(self):
        c=self.offsite.get('land')
        if not c:return
        # No information from a hidden building. March to a public point
        # and request garrison only after the API exposes legal seats.
        if self.safety&PICKET:self.mind_drill(c)
        if self.safety&PATROL:self.search_ground(c)
        if self.safety&OUTPOST and c['post']:self.watch_crossing(c)
        if self.safety&GATEHOUSE:self.defend_door(c)
        if self.safety&RESERVE and c['contest']:self.keep_line(c)
        if self.safety&RECOVER:self.regroup_outside(c)

    def watch_crossing(self,c):
        p=c['post']
        now=self.now
        group=c['garrison']
        if c.get('closed'):
            if self.safety&RECOVER and 'denied' in c:self.rally_after_denial(c,p)
            return
        if any(dist(p,q)<fixed_arc(self.ops.enemies,k)+2.5 for k,q,t in c['forts'].values()):
            c['closed']=True
            self.intel_log('crossing-denied',list(p))
            if self.safety&RECOVER:
                c['denied']=now
                self.rally_after_denial(c,p)
            return
        h=next((v for v in self.live+self.s['neutral'] if v['kind']=='House'
                and v.get('ready') and not v.get('fort') and dist(v['at'],p)<1.2),None)
        if h and h.get('passengers'):
            if not c.get('held'):
                c['held']=now
                self.intel_log('crossing-held',h['id'],len(h['passengers']))
            if (now-c['held']<80 or self.now-c.get('supply',-999)<18 or
                any(dist(p,b['at'])<31 for b in self.refs) or any(gap(v,h)<28 for v in self.contacts)):
                self.garrison_time[h['id']]=now
            elif now-c['held']>115:
                if self.safety&RECOVER and not self.down and self.now-self.release.get(h['id'],-999)>55 and not h.get('emp'):
                    self.order(h,'use')
                    self.release[h['id']]=now
                    self.intel_log('leave-post',h['id'])
                c['closed']=True
                return
        if self.scare or self.crisis or self.guard_alarm or self.down and now>25:return
        deadline=55 if self.big else 20
        if now>deadline:return
        if not c.get('sent') and now<6:
            if not self.big and dist(p,self.s['home'])>dist(p,self.enemy)+6:return
            if not self.big and self.posture in (0,3):return
            units=[u for u in self.army if u['id'] not in self.used and u['kind'] in ('Rifle','Rocket')
                   and not u.get('emp') and self.ops.accessible(u,p)]
            if len(units)<4:return
            n=2 if self.big and self.posture not in (0,3) and len(units)>=6 else 1
            rockets=1
            if self.big and self.safety&FLEX:rockets,n=self.race_size(c,p,units,n)
            for k,count in (('Rocket',rockets),('Rifle',n)):
                pts=sorted((u for u in units if u['kind']==k),key=lambda x:dist(x['at'],p))
                for u in pts[:count]:group[u['id']]=now
            c['sent']=True
            self.intel_log('crossing-patrol',list(p),len(group))
        if not group:return
        if self.safety&PATROL and not c.get('probe_only'):self.crossing_cover(c,p,group)
        incoming=sum(u['order']=='garrison' and u.get('target')==h['id'] for u in self.army) if h else 0
        seats=h.get('free_seats',max(0,6-incoming)) if h else 0
        for u in self.army:
            uid=u['id']
            if uid not in group or uid in self.used or u.get('emp') or u.get('rooted'):continue
            if u['order']=='garrison':
                self.used.add(uid)
                continue
            if u['order'] in BUSY:continue
            close=dist(u['at'],p)
            if close>11 and (u.get('engaged') or any(gap(u,e)<9 for e in self.dangerous)):continue
            if h and seats>0:
                self.grouped['garrison',h['id']].append(uid)
                seats-=1
            elif close>=6 and not h:self.move(u,p,'move',1.5)
            else:continue
            self.used.add(uid)

    def act(self,s):
        commands=super().act(s)
        if s.get('blitz') or not self.safety&BYPASS:return commands
        c=self.offsite.get('land')
        if not c:return commands
        for v in s['enemy']:
            if v['kind'] in WORKS:c['forts'][v['id']]=(v['kind'],v['at'],s['seconds'])
        if not c['forts']:return commands
        return self.route_around(s,commands,c)

    def breach_strength(self,units,target,k,p,obstacles):
        # Estimate the exchange at this specific battery. Gun range counts,
        # queued tanks and troops on the opposite coast do not.
        st=self.ops.enemies[k]
        health=target['hp'] if target else st['hp']
        armor=st['armor']
        danger=0.
        for kind,center,_ in obstacles.values():
            if dist(center,p)>fixed_arc(self.ops.enemies,kind)+5:continue
            w=self.ops.enemies[kind]['weapon']
            danger+=165 if kind=='House' else max(45,w['base_damage']/max(.2,w['interval']))
        dps=mass=0.
        for u in units:
            if dist(p,u['at'])>fixed_arc(self.ops.enemies,k)+9 or u.get('emp'):continue
            own=self.ops.stats[u['kind']]
            w=own['weapon']
            hit=w['vs'].get(armor,{}).get('direct',0)
            if not hit:continue
            dps+=hit/max(.2,w['interval'])
            mass+=u['hp']*(.25 if own.get('infantry') else 1.)
        return dps>0 and (health<=max(90,dps*.85) or (dps>=65 and dps*mass>1.9*health*danger))

    def bypass_point(self,u,post,radius,key,goal,delay,c):
        p=u['at']
        gap0=dist(p,post)
        dx,dz=direction(post,p)
        if gap0<.1:dx,dz=direction(post,self.s['home'])
        x,z=direction(post,goal)
        # Keep one shoulder around a known arc, avoiding indecision at its
        # edge. Leave radially first when already well within firing range.
        last=c['bypass'].get(u['id'])
        side=last[2] if last and last[0]==key and delay<last[1]+11 else (1 if z*dx-x*dz>=0 else -1)
        angle=0 if gap0<radius-.8 else (.48 if gap0<radius+2.5 else .85)
        safe=radius+5.5
        for a in (angle*side,-angle*side,0,side*1.25,-side*1.25):
            v=self.ops.bounds([post[0]+safe*(dx*cos(a)-dz*sin(a)),post[1]+safe*(dz*cos(a)+dx*sin(a))])
            if dist(v,post)<radius+1.3 or not self.ops.accessible(u,v):continue
            if any(uid!=key and dist(v,q)<fixed_arc(self.ops.enemies,k)+2.3 for uid,(k,q,t) in c['forts'].items()):continue
            c['bypass'][u['id']]=(key,delay,side)
            return v
        return None

    def route_around(self,s,commands,c):
        now=s['seconds']
        contacts={v['id']:v for v in s['enemy']}
        blocked=set()
        plans={}
        for q in commands:
            for uid in q.get('units',()):
                if q['cmd'] in ('attack','move','advance','patrol') and not q.get('queue'):plans[uid]=q
                else:blocked.add(uid)
        team=[u for u in s['own'] if u['kind'] in MOBILE+INDIRECT and u['ready'] and not u.get('aboard')]
        risks={}
        replace={}
        for u in team:
            uid=u['id']
            if uid in blocked or u.get('emp') or u.get('rooted') or u.get('order') in BUSY:continue
            q=plans.get(uid,{})
            action=q.get('cmd',u.get('order'))
            if action not in ('advance','move','attack','patrol') and not u.get('engaged'):continue
            p=u['at']
            target=contacts.get(q.get('target',u.get('target')))
            goal=q.get('at') or (target['at'] if target else u.get('dest',p))
            for key,(k,anchor,t) in c['forts'].items():
                r=fixed_arc(self.ops.enemies,k)
                d=dist(p,anchor)
                if d>r+5.7:continue
                if u['kind'] in INDIRECT and u.get('range',0)>r+1.5 and d>r+1:continue
                if d>r+.9 and self.segment_gap(p,goal,anchor)>r+1.6:continue
                if action=='move' and dist(goal,anchor)>d+.8 and self.segment_gap(p,goal,anchor)>=d-.15:continue
                if target and target['kind'] not in WORKS and d>r+1 and gap(u,target)<u.get('range',0)+.5:continue
                if key not in risks:
                    risks[key]=self.breach_strength(team,contacts.get(key),k,anchor,c['forts'])
                if risks[key]:continue
                point=self.bypass_point(u,anchor,r,key,goal,now,c)
                if point:
                    replace[uid]=point
                    if now-c.get('report',-999)>8:
                        self.intel_log('go-around',u['kind'],k,uid,key)
                        c['report']=now
                    break
        if not replace:return commands
        out=[]
        for q in commands:
            if 'units' in q:
                keep=[i for i in q['units'] if i not in replace]
                if not keep:continue
                if len(keep)<len(q['units']):q=dict(q,units=keep)
            out.append(q)
        for u in team:
            uid=u['id']
            if uid not in replace:continue
            p=replace[uid]
            if u.get('order')=='move' and u.get('moving') and dist(p,u.get('dest',p))<3:continue
            if len(out)<64:out.append(dict(cmd='move',units=[uid],at=p))
        return out

    def keep_line(self,c):
        """Send a reaction force to a real incursion. A static contact alone
        never justifies turning every gun back to a distant refinery."""
        threats=self.nearby_raids()
        for _,e,target in threats[:2]:
            if target['kind'] not in ('Hauler','Refinery','Factory','Base'):continue
            if e['kind'] in ('Engineer','Sapper') or e.get('sea'):continue
            if target['kind']=='Hauler' and target.get('mine') is None and not self.refs:continue
            if min(gap(e,target),*(gap(r,e) for r in self.refs),100)>20:continue
            flyers=[u for u in self.army if u['kind']=='Gunship' and hp(u)>.38 and
                u['id'] not in self.used and not u.get('emp') and u.get('order') not in BUSY
                and gap(e,u)/max(1.,u.get('travel_speed',1))<19 and
                can_damage(self.ops.stats['Gunship'],e,self.ops.enemies)]
            if not flyers:break
            guns=self.offsite.get('follow',{}).get('guns',{})
            danger=[(p,r) for p,t,r,k in guns.values()]
            for u in sorted(flyers,key=lambda u:gap(e,u))[:2]:
                if any(self.segment_gap(u['at'],e['at'],p)<r+2 for p,r in danger):continue
                self.attack(u,e)
                self.used.add(u['id'])
                if self.now-c.get('relief',-999)>12:
                    self.intel_log('wing-relief',u['id'],e['kind'],target['kind'])
                    c['relief']=self.now
            break
        if c['goal'] is None or self.guard_alarm or self.crisis or self.scare or self.down:return
        now=self.now
        pad=self.mines[c['goal']]['pad']
        if now>395 or any(dist(pad,p)<fixed_arc(self.ops.enemies,k)+6
                          for k,p,_ in c['forts'].values()):return
        # Hold a useful crossroads with one armour unit. Leave the scouts
        # free. Release the reserve for a decisive push, or to avoid an empty
        # rear for the whole game after the last ground contact.
        exposed=[e for e in self.ops.active if e['kind'] in SHIELD and not e.get('sea')
               and not any(dist(e['at'],p)<fixed_arc(self.ops.enemies,k)+5
                           for k,p,_ in c['forts'].values())]
        if exposed and (self.mobile_value>2400 or len(exposed)>1):return
        yard=next((u for u in self.live if u['kind'] in ('Base','MCV','Refinery')
                          and dist(u['at'],pad)<32),None)
        incoming=(self.extension and self.extension[0]==c['goal']) or yard
        if not incoming and (now>225 or self.n('Tank')>=4 or self.count['Gun']):return
        guards=[u for u in self.army if u['kind'] in ('Tank','Siege','Rocket') and
                u['id'] not in self.used and not u.get('emp') and u.get('order') not in BUSY
                and hp(u)>.26 and self.ops.accessible(u,pad) and not
                (u.get('engaged') and dist(u['at'],pad)>25)]
        if not guards:return
        # Never leave the only defender of an exposed first mine to
        # administer an empty flag halfway across the map.
        def value(u):
            d=dist(u['at'],pad)
            return d/(u.get('travel_speed') or 5.)+12*(u['kind']=='Rocket')-35*(u['id'] in c['guard'])
        units=[u for u in sorted(guards,key=value) if dist(u['at'],pad)<62 or
            (u['kind']!='Rocket' and (self.n('Tank')>=2 or incoming))][:2 if incoming else 1]
        if not units:return
        prior=c['guard']
        c['guard']={u['id']:now for u in units}
        for i,u in enumerate(units):
            uid=u['id']
            tower=self.ops.stats[u['kind']]
            targets=[e for e in self.contacts if e['kind'] not in WORKS and
                     dist(e['at'],pad)<21 and can_damage(tower,e,self.ops.enemies)
                     and not any(dist(e['at'],p)<fixed_arc(self.ops.enemies,k)+2
                                 for k,p,t in c['forts'].values())]
            if targets:
                foe=min(targets,key=lambda v:gap(v,u)-6*(v['kind'] in ('Engineer','Scout','Hauler','Rocket')))
                self.attack(u,foe)
            else:
                post=heading(pad,self.enemy,7 if not i else -7)
                if not self.ops.accessible(u,post):post=pad
                if dist(post,u['at'])>3.8:self.move(u,post,'advance',1.5)
                elif u['order']!='hold':self.orders.append(dict(cmd='hold',units=[uid]))
            if uid not in prior:self.intel_log('screen-pad',uid,c['goal'])
            self.used.add(uid)

    def plan_followup(self):
        super().plan_followup()
        if not self.safety&GROUND or not self.advance_budget() or not self.bases:return
        c=self.offsite.get('land')
        if not c or not c['escalate']:return
        f=self.offsite['follow']
        pad=self.mine_hint
        mid=self.mines[c['goal']]['pad'] if c['goal'] is not None else None
        # Saving for a mine requires a pad the yard can actually supply.
        # A coastal contact is not proof that the opposing *army* is afloat.
        safe=bool(pad and self.do_expand and not self.pending['Refinery'] and
                  not any(dist(pad,p)<max(19,fixed_arc(self.ops.enemies,k)+6)
                          for k,p,t in c['forts'].values()) and
                  not any(dist(pad,v['at'])<24 for v in self.dangerous))
        mid_ok=safe and mid and dist(pad,mid)<3
        holding=bool(self.count['Factory'] or self.n('Tank')>=2 or self.count['Gun'])
        armored=bool(any(k in ('Tank','Siege','MCV','Scout') and self.now-t<65
                          for k,p,t,h,sea in self.roster_seen.values()))
        shore=bool(f['coast'] and self.naval_contact)
        # Keep emergency AA and anti-ship orders ahead of this entire chain.
        if self.air_risk>.45 and self.aa_committed()<self.aa_budget or self.anti_ship and shore:return
        plant=self.n('Plant')>self.count['Plant']
        n=self.n
        item=None
        if safe and (self.income<2 or self.income<3 and (holding or mid_ok or not armored)):
            item='Refinery'
        elif self.income<2:return
        elif not n('Factory') and self.land_access() and not shore and (armored or not f['coast'] or
                    self.airdenied or bool(c['forts'])):
            item='Factory'
        elif self.count['Factory'] and n('Tank')<1+int(armored) and (armored or not f['coast']):
            item='Tank'
        elif self.count['Factory'] and not n('Scout') and self.intel_due and not self.sea_dominant and (
                self.recruited['Scout']<3 or self.rich and self.recruited['Scout']<5):
            item='Scout'
        elif self.count['Academy'] and self.count['Factory'] and n('Gun')<1 and any(
                        k in ('Turret','House') and not self.ops.offshore(p) for k,p,t in c['forts'].values()):
            item='Gun'
        if not item:return
        st=self.ops.stats[item]
        if self.industrial()+st['power']<0:
            if plant:return
            item='Plant'
            st=self.ops.stats[item]
        if self.no_site.get(item,-1)>self.now or any(not self.count[r] for r in st['requires']):return
        if self.cash>=st['cost'] and item not in self.s['trainable']:return
        if st['factory']=='Base':
            if not any(not any(q['lane']=='main' for q in u['queue']) for u in self.bases):return
        elif not any(u['kind']==st['factory'] and not u.get('queue') and not u.get('emp') for u in self.live):return
        if c.get('previous')!=item:
            self.intel_log('ground-order',item,self.cash,self.income)
            c['previous']=item
        f['bill']=item
        c['bill']=item

    def crossing_cover(self,c,post,group):
        if self.now>(43 if self.big else 15):return
        if not any(u['id'] in group for u in self.army) and not c.get('held'):return
        vehicles=[u for u in self.army if u['kind']=='Tank' and u['id'] not in self.used
                    and hp(u)>.38 and u.get('order') not in BUSY and self.ops.accessible(u,post)]
        escort=nearest(vehicles,post)
        if not escort:return
        if self.now-c.get('held',self.now)>6:return
        targets=[v for v in self.contacts if v['kind'] in ('Scout','Rifle','Rocket','Engineer','MCV','Tank','Sapper')
                and (dist(v['at'],post)<19 or gap(escort,v)<10)]
        if targets:
            target=min(targets,key=lambda v:gap(v,escort)-5*(v['kind'] in ('Scout','Rocket')))
            self.attack(escort,target)
        else:
            goal=heading(post,self.s['home'],6)
            self.move(escort,goal if self.ops.accessible(escort,goal) else post,'advance')
        self.used.add(escort['id'])

    def search_ground(self,c):
        # Track the last public course of a folding yard. The scout may pass
        # a defended position and must not keep circling the last turret as
        # if observing it again were a new lead about the enemy's economy.
        if not self.big or self.now<20:return
        now=self.now
        for v in self.s['enemy']:
            if v['kind']!='MCV':continue
            dx,dz=self.ops.incoming.get(v['id'],(0.,0.))
            if abs(dx)+abs(dz)>.1:c['course']=(v['at'],[dx,dz],now)
        scout=next((u for u in self.army if u['kind']=='Scout' and u['id'] not in self.used
              and not u.get('emp') and hp(u)>.3 and u.get('order') not in BUSY),None)
        if not scout:return
        p=scout['at']
        if self.crisis and any(dist(p,v['at'])<30 for v in self.core):return
        # An unopposed shot at workers or a target already in firing range
        # is worth keeping, even when the flank patrol is overdue.
        if any(gap(scout,v)<13 and v['kind'] in ('Hauler','Refinery','Engineer','Scout',
                  'Rocket','Rifle','Tank','Gunship','Flak','Sapper','Hero') for v in self.s['enemy']):return
        course=c.get('course')
        if course and now-course[2]>55:course=None
        tower=next((uid for uid,(k,q,t) in c['forts'].items() if dist(q,p)<24),None)
        uid=scout['id']
        leg=c['search'].get(uid)
        if leg:
            goal,until=leg
            if dist(p,goal)<12 or until<=now:
                c['search'].pop(uid,None)
                c['visit'][tuple(goal)]=now
                return
        elif course or tower is not None or self.dry_eyes>35 and c['contest']:
            if now-c.get('patrol',-999)<13:return
            options=[]
            for m in self.mines:
                q=m['pad']
                if dist(q,p)<22 or any(r.get('mine')==m['mine'] for r in self.refs):continue
                if not self.ops.accessible(scout,q):continue
                if any(dist(q,pos)<fixed_arc(self.ops.enemies,k)+6 for k,pos,t in c['forts'].values()):continue
                age=now-max(self.surveyed.get(m['mine'],-120),c['visit'].get(tuple(q),-120))
                if age<29:continue
                line=0.
                if course:
                    origin,d,when=course
                    x,z=direction(origin,q)
                    line=50*(d[0]*x+d[1]*z)-.17*dist(origin,q)
                danger=sum(max(0,20-dist(q,u['at'])) for u in self.dangerous)
                nearby=sum(dist(q,pos)<29 for k,pos,t,h,sea in self.roster_seen.values()
                         if k in ('MCV','Base','Refinery','Hauler') and now-t<70)
                reward=min(45,age*.55)+line+min(2,nearby)*17.-danger*2
                options.append((reward-.14*dist(p,q)-.08*dist(self.enemy,q),m['mine'],q))
            if not options:return
            score,index,goal=max(options)
            c['patrol']=now
            c['search'][uid]=(goal,now+min(42.,10+dist(p,goal)/9.))
            self.intel_log('flank-survey',uid,index,int(course is not None))
        else:return
        self.move(scout,goal,'move')
        self.used.add(uid)

    def lane(self,ref):
        m=self.mines[ref['mine']]
        return enclosure(self.ops.ground,m,fence_tiles(self.own,m))

    def settle_workers(self):
        super().settle_workers()
        if not self.safety&GATE or not self.income or not any(u['kind']=='Wall' for u in self.own):return
        trucks={a['id']:a for a in self.live if a['kind']=='Hauler'}
        productive=0
        for r in self.refs:
            u=trucks.get(r.get('worker'))
            if not u or gap(u,r)>=17:continue
            inside=self.lane(r)
            if not inside or tile(u['at']) in inside:productive+=1
        if productive<self.income:
            self.income=productive
            self.stream=25*productive+6*self.supply

    def prepare_rail(self):
        super().prepare_rail()
        if not self.safety&GATE or not self.rail_bid:return
        idx,run,price=self.rail_bid
        ref=next((r for r in self.refs if r.get('mine')==idx),None)
        if not ref or not ref.get('worker'):return
        truck=next((u for u in self.live if u['id']==ref['worker']),None)
        if not truck:return
        m=self.mines[idx]
        enclosed=enclosure(self.ops.ground,m,fence_tiles(self.own,m)|{tile(p) for p in run})
        if enclosed and tile(truck['at']) not in enclosed:self.rail_bid=None

    def staff(self):
        if not self.safety&GATE or not self.refs:return super().staff()
        workers={a['id']:a for a in self.live if a['kind']=='Hauler'}
        covered=set(info[0] for info in self.fugitives.values())
        for r in self.refs:
            idx=r.get('mine')
            if idx is None or idx in covered or r['id'] in self.sold or r.get('emp'):continue
            m=self.mines[idx]
            if m['sea']:continue
            area=self.lane(r)
            if not area:continue
            worker=workers.get(r.get('worker'))
            if worker:
                if tile(worker['at']) in area:continue
                if worker['id'] not in self.using and worker['id'] not in self.fugitives:
                    self.orders.append(dict(cmd='stop',units=[worker['id']]))
                    self.using.add(worker['id'])
                    self.intel_log('worker-outside',idx,worker['id'])
                return 0
            if r.get('queue') or self.pending['Hauler']:continue
            spare=[u for u in workers.values() if u.get('order')!='mine' and not u.get('emp') and
                u['id'] not in self.fugitives and u['id'] not in self.using and not self.held_rig(u)]
            inside=next((u for u in spare if tile(u['at']) in area),None)
            if inside:
                if inside.get('anchored'):self.order(inside,'use')
                else:self.orders.append(dict(cmd='mine',units=[inside['id']],mine=idx))
                self.using.add(inside['id'])
                return 0
            danger=[v for v in self.s['enemy'] if not v.get('emp') and
                v['kind'] in ('MCV','Tank','Siege','Scout','Gunship','Gun','Barrage','Rocket','Cruiser')
                and dist(m['load'],v['at'])<v.get('range',self.ops.enemies[v['kind']]['weapon']['range'])+6]
            if danger:
                if not self.income and self.cash<650 and not spare:return super().staff()
                return 0
            # A fresh worker from the refinery starts at the unloading tile,
            # inside the wall. Never assign the truck on the outside by distance.
            if self.buy(r,'Hauler'):
                self.intel_log('inner-worker',idx)
                return 0
            if not self.income and self.cash<self.ops.stats['Hauler']['cost'] and spare:
                u=nearest(spare,r['at'])
                blocks=fence_tiles(self.own,m)
                gaps=[w for w in self.live if w['kind']=='Wall' and w.get('can_sell')
                     and w['id'] not in self.sold and tile(w['at']) in blocks
                     and not enclosure(self.ops.ground,m,blocks-{tile(w['at'])})]
                wall=nearest(gaps,u['at'])
                if wall:
                    self.order(wall,'sell')
                    self.sold.add(wall['id'])
                    self.rail_after=max(self.rail_after,self.now+12)
                    self.intel_log('open-lane',idx,wall['id'])
                    return 0
            return self.ops.stats['Hauler']['cost']
        return super().staff()

    def mind_drill(self,c):
        """Hold one local weapon while a stopped mine would stop all purchases.
        Choose the mine by actual delivery, not the yard's current location."""
        if not self.refs or self.income>1 or self.now>244 or self.supply>1:return
        if self.now>136 and self.cash>1550 and self.n('Hauler')>1:return
        ref=next((u for u in self.refs if u.get('worker') and not u.get('emp') and
                  u['id'] not in self.sold and u.get('mine') is not None),None)
        if not ref:return
        mineral=self.mines[ref['mine']]
        if mineral['sea']:return
        point=line_at(mineral['load'],mineral['unload'],.5)
        if self.wealth['power']>=self.wealth['used'] and any(u['kind'] in ('Turret','Bastion','Citadel')
               and not u.get('emp') and hp(u)>.43 and u['id'] not in self.sold and
               max(dist(u['at'],mineral[k])for k in ('load','unload'))<u.get('range',0)
               for u in self.live):return
        # Keep a rocket near the cut-off point. A tank crossing the map
        # with a scouting party must not turn back for an unobserved threat.
        if self.safety&GATEHOUSE and not self.big:return
        last=c.get('picket')
        team=[u for u in self.army if u['kind'] in ('Rocket','Tank','Hero','Sapper')
              and u['id'] not in self.used and not u.get('emp') and hp(u)>.32
              and u['order'] not in BUSY and self.ops.accessible(u,point) and
              (not u.get('engaged') or dist(point,u['at'])<19)
              and dist(point,u['at'])<(55 if u['kind']=='Rocket' else 25)]
        if not team:return
        def cost(u):
            return dist(point,u['at'])-30*(last==u['id'])+18*(u['kind']!='Rocket')
        guard=min(team,key=cost)
        if self.safety&GATEHOUSE and self.leave_firing_line(guard):return
        uid=guard['id']
        if last!=uid:
            c['picket']=uid
            self.intel_log('last-drill',ref['mine'],uid,guard['kind'])
        spec=self.ops.stats[guard['kind']]
        foes=[e for e in self.s['enemy'] if e['kind'] not in WORKS and
               dist(point,e['at'])<20 and can_damage(spec,e,self.ops.enemies)]
        if foes:
            chosen=min(foes,key=lambda e:gap(e,guard)+.4*dist(point,e['at'])-
                       7*(e['kind'] in ('Scout','Tank','MCV','Engineer')))
            self.attack(guard,chosen)
        else:
            site=heading(point,self.enemy,6)
            if not self.ops.accessible(guard,site):site=point
            if dist(site,guard['at'])>3.:self.move(guard,site,'advance',1.5)
            elif guard['order']!='hold':self.orders.append(dict(cmd='hold',units=[uid]))
        self.used.add(uid)

    def rescue_drill(self):
        """An unfunded rebuild is not a plan. Find a legal sale package
        that restarts a staffed line in the same simultaneous command batch."""
        if self.income or self.supply or self.n('Hauler') or self.packing or self.fugitives:return False
        if not self.refs or self.now<32 or self.now-self.last_liquidation<6:return False
        price=self.ops.stats['Hauler']['cost']
        need=price-self.cash
        if need<=0:return False
        source=self.target_producer('Hauler')
        if not source or source.get('mine') is None or source.get('worker'):return False
        if any(dist(source['at'],u['at'])<max(22,u.get('range',0)+6)
               for u in self.s['enemy'] if not u.get('emp') and u['kind'] not in ('Hauler','Station')):return False
        # Preserve the only yard, last factory, and all active defences.
        # Sacrifice a barracks only with a yard able to replace it.
        medium=('Barracks','Plant','Airfield','Depot','Shipyard','Turret','Sam','Bastion','Wall','Factory')
        crew=[]
        power=self.industrial()
        for u in self.live:
            k=u['kind']
            if k not in medium or not u.get('can_sell') or not u.get('sale_value') or u.get('queue'):continue
            if u['id'] in self.sold or u.get('emp') or u.get('repair') or u.get('occupied_slots'):continue
            if k=='Plant' and any(w[0]=='Plant'for w in crew):continue
            if k!='Wall' and self.count[k]>1 and sum(w[0]==k for w in crew)>=self.count[k]-1:continue
            if k=='Wall' and sum(w[0]=='Wall'for w in crew)>=10:continue
            if k in ('Airfield','Shipyard','Factory') and self.count[k]<=1:continue
            if k=='Barracks' and self.count[k]<2 and not self.bases:continue
            if k=='Sam' and self.air_risk>.20:continue
            if k in ('Turret','Sam','Bastion') and (self.scare or gap(u,source)<16):continue
            if any(gap(u,e)<20 for e in self.contacts):continue
            weight=self.ops.stats[k]['cost']
            if k=='Barracks' and self.count[k]==1:weight+=500
            if k in ('Turret','Sam','Bastion'):weight+=300
            crew.append((k,weight,u))
        if sum(u['sale_value'] for _,_,u in crew)<need:return False
        # Keep the least lost construction value at each useful credit and
        # power total. Action counts include the immediate replacement order.
        plans={(0,power):(0,())}
        for k,weight,u in crew:
            delta=self.ops.stats[k]['power']+15*int(k=='Plant' and 'grid'in self.s['protocols']['learned'])
            for (gain,net),(cost,ids) in list(plans.items()):
                if len(ids)>=10 or gain>=need and net>=0:continue
                key=(min(need,gain+u['sale_value']),net-delta)
                choice=(cost+weight,(*ids,u['id']))
                if key not in plans or choice<plans[key]:plans[key]=choice
        best=min((x for (gain,net),x in plans.items()if gain>=need and net>=0),default=None)
        if not best:return False
        package=best[1]
        if len(package)+len(self.orders)>56:return False
        by_id={u['id']:u for _,_,u in crew}
        for i in package:
            self.order(by_id[i],'sell')
            self.sold.add(i)
            self.cash+=by_id[i]['sale_value']
        self.order(source,'train',kind='Hauler')
        self.pending['Hauler']+=1
        self.cash-=price
        self.refitted=True
        self.last_liquidation=self.now
        self.intel_log('restart-drill',source['mine'],[by_id[i]['kind']for i in package],self.cash)
        return True

    def economy(self):
        if self.is_watching(PICKET) and self.rescue_drill():return
        return super().economy()

    def claim_pad(self):
        if not self.safety&INVEST:return super().claim_pad()
        f=self.offsite['follow']
        # Checking every half second should not perpetually postpone a
        # two-second cooldown when no pad was reachable on the last pass.
        if 'site' not in f and self.now<f['probe']:return False
        return super().claim_pad()

    def after_contact(self):
        if not self.safety&INVEST:return super().after_contact()
        previous=self.offsite.get('follow',{}).get('site')
        super().after_contact()
        if previous is not None:
            # This is a nomination, never permission to build. claim_pad
            # has to recheck power, visible danger and legal construction.
            self.ground_state()['nominate']=previous

    def invest_line(self,c):
        if not self.big or self.now<64 or not self.income or not self.any_yard:return
        if self.income>=3 or self.fleet_reserve or self.scare or self.crisis or self.guard_alarm:return
        if self.wound>30 or self.mine_risk>.38 or self.air_risk>.51 and not self.aa_committed():return
        if self.anti_ship and self.naval_contact and not self.light_fleet and not self.n('Mariner'):return
        f=self.offsite.get('follow')
        if not f:return
        # A safe second income is valuable even if the scout has not yet
        # identified the fort. Do not hoard during an uncovered rush.
        guard=c.get('picket')
        secure=any(u['kind'] in ('Turret','Bastion','Citadel') or u['id']==guard
                   for u in self.live if not u.get('emp') and any(gap(u,r)<18 for r in self.refs))
        if not c['escalate'] and not (self.income==1 and self.now>85 and
                  (secure or self.n('Tank')>1 or self.mobile_value>2450)):return
        if self.pending['Refinery']:return
        c['escalate']=True
        f.update(front=True,secure=True)
        self.do_expand=True
        prior=c.get('nominate')
        if prior is not None and not any(r['mine']==prior for r in self.refs):
            f.setdefault('site',prior)

    def buy(self,u,k,keep=0):
        if self.is_watching(CAMP):
            land=self.offsite.get('land',{})
            if k=='Turret' and land.get('post_order')==self.now:
                if not super().buy(u,k,0):return False
                land['post_at']=self.now
                self.intel_log('protect-pad',land['goal'],u['id'])
                return True
            if (k=='Hauler' and self.extension and self.refs and not self.down and
                all(r.get('worker') for r in self.refs) and
                any(dist(v['at'],self.mines[self.extension[0]]['pad'])<24 for v in self.bases)):
                # A temporary obstruction does not justify a second link
                # to a yard already in range. Worker losses still take precedence.
                return False
        if not self.is_watching(INVEST):return super().buy(u,k,keep)
        c=self.offsite.get('land',{})
        f=self.offsite.get('follow',{})
        # Do not save twice for conflicting projects. If an affordable
        # active land order is ready, put any older *non-emergency*
        # purchase behind it for this particular transaction.
        priority=(c.get('bill')==k and f.get('bill')==k and f.get('secure') and
                  not self.fleet_reserve and not self.guard_alarm and not self.scare)
        if not priority:return super().buy(u,k,keep)
        old=self.commitment
        competing=bool(old and old['bill']!=k)
        reserve=old['reserve'] if competing else 0
        if competing:old['reserve']=0
        payment=self.payment
        if payment!=k:self.payment=None
        try:return super().buy(u,k,0)
        finally:
            if payment!=k:self.payment=payment
            if competing and self.commitment is old:old['reserve']=reserve

    def rally_after_denial(self,c,p):
        # Releasing the squad without cancelling yesterday's move order
        # would send it straight through the very position we just found.
        if self.now>c['denied']+12:return
        home=self.s['home']
        goal=self.mines[c['goal']]['pad'] if c['goal'] is not None else home
        fallback=heading(p,home,26)
        for u in self.army:
            uid=u['id']
            if uid not in c['garrison'] or uid in self.used or u.get('emp') or u.get('rooted'):continue
            if u['order'] in BUSY and u['order']!='garrison':continue
            # Leave the arc first, then cover a mineral approach on the
            # home side instead of repeatedly probing the same windows.
            at=u['at']
            land=heading(goal,home,14)
            if dist(p,at)<22:land=heading(p,at,27)
            elif self.segment_gap(at,land,p)<21:land=fallback
            if not self.ops.accessible(u,land):land=fallback
            if not self.ops.accessible(u,land):continue
            if dist(land,at)>3.5:self.move(u,land,'move',1.6)
            self.used.add(uid)

    def regroup_outside(self,c):
        # Force an actual pause after repeated approaches with no battery
        # among the attackers. Never split a supported siege or overrule
        # a nearby rescue order to gather an army at an empty waypoint.
        if self.now>375 or self.scare or self.crisis or self.guard_alarm or self.down:return
        if not c['forts'] or not c['bypass'] or c['goal'] is None:return
        pad=self.mines[c['goal']]['pad']
        if any(dist(pad,v['at'])<26 for v in self.dangerous):return
        ranks=[u for u in self.army if u['kind'] in ('Rifle','Rocket','Tank','Sapper','Siege','Flak')
               and not (u.get('emp') or u.get('engaged') or u.get('rooted'))
               and u['order'] not in BUSY and u['id'] not in self.used and self.ops.accessible(u,pad)]
        if len(ranks)>=7 or any(u['kind'] in INDIRECT and self.ops.accessible(u,pad) for u in self.army):return
        for u in ranks:
            uid=u['id']
            retry=c['bypass'].get(uid)
            if not retry or self.now>retry[1]+15 or retry[0] not in c['forts']:continue
            kind,anchor,t=c['forts'][retry[0]]
            if any(gap(u,v)<19 for v in self.contacts if v['kind'] not in WORKS):continue
            # A real exposed economy remains a better target.
            if any(gap(u,v)<32 and v['kind'] in SHIELD for v in self.ops.active):continue
            r=fixed_arc(self.ops.enemies,kind)
            if not r+1<dist(u['at'],anchor)<r+32:continue
            aim=heading(anchor,u['at'],r+14.)
            if self.segment_gap(u['at'],pad,anchor)>r+5 and dist(pad,u['at'])<70:
                aim=heading(pad,self.s['home'],10)
            if not self.ops.accessible(u,aim):continue
            if dist(aim,u['at'])>4:self.move(u,aim,'advance')
            elif u['order']!='hold':self.orders.append(dict(cmd='hold',units=[uid]))
            if self.now-c.get('pause',-999)>11:
                self.intel_log('outside-arc',u['kind'],uid,kind)
                c['pause']=self.now
            self.used.add(uid)

    def race_size(self,c,post,units,n):
        # How much of the first force to risk depends on arrival time.
        # Compare the two publicly known starting speeds and distances.
        # A prediction can change the stake, never certify a vacant post.
        here,there=self.s['home'],self.enemy
        def arrival(home,roster):
            return (dist(home,post)-7.)/(roster['Rifle']['speed']*1.6)
        ours=arrival(here,self.ops.stats)
        theirs=arrival(there,self.ops.enemies)
        margin=theirs-ours
        wing=self.posture in (0,3)
        c['margin']=round(margin,1)
        if margin < -5 and wing:
            # Keep the tank for the attack and scout the crossroads with
            # a lone rifle instead of betting half a platoon on late arrival.
            c['probe_only']=True
            return 0,1
        if margin < -2.1:
            c['probe_only']=True
            return 1,1
        if margin>3 and not wing and len(units)>=6:return 1,2
        return 1,n

    def claim(self):
        if self.is_watching(FLEX) and not self.down and not self.guard_alarm and not self.target_house:
            c=self.offsite.get('land')
            if c and c.get('held') and not c.get('closed') and self.now<245:
                self.protected_prize(c)
        return super().claim()

    def protected_prize(self,c):
        post=c['post']
        cover=next((u for u in self.live if u['kind']=='House' and dist(u['at'],post)<1.2 and
                    u.get('passengers') and not u.get('emp')),None)
        if not cover:return
        station=next((u for u in self.s['neutral']+self.s['enemy'] if u['kind']=='Station' and
                     u.get('service')=='supply' and u['ready'] and dist(u['at'],post)<18),None)
        if not station:return
        where=station['at']
        if any(dist(where,v['at'])<18 for v in self.dangerous):return
        free=[]
        for u in self.live:
            if u['kind']!='Engineer' or u.get('emp'):continue
            if u.get('target')==station['id'] and u['order']=='engineer':return
            plan=self.eng_jobs.get(u['id'])
            if plan and dist(plan[0],where)<2:return
            if u['order']=='engineer' or plan and plan[1]>self.now:continue
            if any(gap(u,v)<16 and v['kind'] in SHIELD for v in self.contacts):continue
            if not self.ops.accessible(u,where):continue
            free.append(u)
        if not free:return
        u=nearest(free,where)
        self.eng_jobs[u['id']]=(where,self.now+max(38.,gap(u,station)/3+12))
        c['supply']=self.now
        self.intel_log('covered-engineer',u['id'],station['id'])

    def prospect(self):
        if self.is_watching(COLUMN) and not self.extension and self.refs and self.bases and self.do_expand:
            c=self.offsite.get('land')
            if c:self.escort_prospector(c)
        if self.is_watching(FLEX) and not self.extension and self.refs and self.bases and self.do_expand:
            c=self.offsite.get('land')
            if c and c['goal'] is not None and c['escalate']:self.escorted_mine(c)
        return super().prospect()

    def escorted_mine(self,c):
        goal=c['goal']
        if self.pending['Refinery'] or self.now-self.failed_at.get(goal,-999)<84:return
        if any(r['mine']==goal for r in self.refs):return
        if self.income<2 and (self.cash<3250 or not c.get('held')):return
        mid=self.mines[goal]['pad']
        if any(dist(mid,p)<fixed_arc(self.ops.enemies,k)+9 for k,p,t in c['forts'].values()):return
        if any(dist(mid,p)<24 for k,p,t,w in self.ops.sites.values()):return
        if any(dist(mid,u['at'])<28 for u in self.dangerous):return
        cover=[u for u in self.army if u['kind'] in ('Tank','Rocket','Siege','Hero','Scout')
               and dist(mid,u['at'])<40 and hp(u)>.44]
        if not cover or not any(u['kind'] not in ('Scout','Rocket') for u in cover) and len(cover)<2:return
        self.extension=(goal,self.now)
        self.intel_log('survey-behind-line',goal,len(cover))

    def works_under_fire(self,c,p,reach=26):
        # Short-lived movement reports can spoil a survey, but cannot
        # keep a site locked after a mobile enemy leaves the sector.
        if any(dist(p,q)<fixed_arc(self.ops.enemies,k)+8 for k,q,_ in c['forts'].values()):return True
        if any(dist(p,q)<18 for k,q,t,w in self.ops.sites.values()):return True
        if any(dist(p,u['at'])<reach for u in self.dangerous):return True
        return any(k in ('Tank','Gunship','MCV','Rocket','Gun','Siege','Sapper') and
                   self.now-t<=10 and dist(p,q)<reach-3 for k,q,t,h,w in self.roster_seen.values())

    def central_claim(self,c):
        """Check the ground around the deposit independently of the town.
        Ownership of a distant garrison does not imply sight of a mine."""
        goal=c['goal']
        if goal is None or any(r['mine']==goal for r in self.refs):return
        if self.now-self.failed_at.get(goal,-999)<84:return
        if not self.income or self.down or self.crisis or self.scare or self.guard_alarm:return
        if self.pending['Refinery'] or self.mine_risk>.37 or self.wound>28:return
        if self.fleet_reserve or self.air_risk>.47 and self.aa_committed()<self.aa_budget:return
        if self.anti_ship and self.naval_contact and not self.light_fleet and not self.n('Mariner'):return
        mid=self.mines[goal]['pad']
        if self.works_under_fire(c,mid):return
        # The forward screen must actually have arrived. A Scout is
        # valuable for vision, but cannot defend a forward investment.
        guard=[u for u in self.army if u['kind'] in ('Tank','Rocket','Siege','Hero')
                and not u.get('emp') and not u.get('carrier') and hp(u)>.44 and
                dist(mid,u['at'])<29 and not u.get('engaged') and self.ops.accessible(u,mid)]
        if not guard:return
        buildings=[u for u in self.live if u['kind']=='House' and not u.get('emp')
                   and u.get('passengers') and c['post'] and dist(u['at'],c['post'])<2]
        armoured=any(u['kind']!='Rocket' for u in guard)
        if not (armoured or buildings or len(guard)>1):return
        return mid,bool(buildings),armoured

    def rally_yard(self,goal,start):
        # A point on the line to the mine can be inside a rock. Compare
        # public clearings on the home side, leaving the ore lane free.
        # The engine still resolves real deployment sites upon arrival.
        mine=self.mines[goal]
        p=mine['pad']
        target=heading(p,start,13)
        grid=self.ops.ground
        raw=grid['ground']
        choices=[]
        for r in (12,16,20):
            for j in range(24):
                a=[round(p[0]+r*cos(j*pi/12)),round(p[1]+r*sin(j*pi/12))]
                if dist(a,start)>=dist(p,start)-2:continue
                if self.segment_gap(mine['load'],p,a)<9 or dist(mine['at'],a)<8:continue
                row,col=a[1]-grid['origin'][1],a[0]-grid['origin'][0]
                if row<3 or col<3 or row+3>=len(raw) or col+3>=grid['width']:continue
                if not all(raw[t][col-3:col+4]=='1111111' for t in range(row-3,row+4)):continue
                if self.ops.island(a)!=self.ops.island(p):continue
                choices.append(a)
        if choices:return min(choices,key=lambda a:dist(a,target))


    def can_finance_trip(self,start,target,escort,vehicle='MCV'):
        # A busy yard cannot place a kit while travelling. Count only
        # complete loads by the time it could unpack, plus a short wait.
        # No presumed captures, future miners or unobserved enemy money.
        st=self.ops.stats
        speed=st[vehicle]['speed']*(1.6 if self.big else 1.)
        eta=dist(start,target)/max(speed,1.)+(7 if vehicle=='MCV' else 4)
        horizon=min(63.,eta+16)
        funds=self.cash+int(horizon//10)*250*self.income+int(horizon//5)*30*self.supply
        cost=st['Refinery']['cost']
        if self.industrial()+st['Refinery']['power']<0 and not self.pending['Plant']:
            cost+=st['Plant']['cost']
        if vehicle=='Hauler' and self.n('Hauler')<=len(self.refs):
            cost+=st['Hauler']['cost']
        if self.income<2 and not escort and self.safety&CAMP:cost+=st['Turret']['cost']
        return funds>=cost

    def propose_move(self,yard,plan):
        move=super().propose_move(yard,plan)
        if (not self.is_watching(PIVOT) or self.roaming!='auto' or not self.big or
            self.now<22 or self.now>248 or yard['kind']!='Base' or hp(yard)<.68 or
            not self.refs or self.income>=3 or move=='support' or self.pending['Hauler']):return move
        c=self.offsite.get('land')
        # Give existing jobs a chance to finish. A second expansion can
        # be started after a refinery kit has actually been delivered.
        if not c or self.extension or self.offsite.get('follow',{}).get('site') is not None:return move
        ground=self.central_claim(c)
        if not ground:return move
        p,block,tank=ground
        start=yard['at']
        d=dist(p,start)
        if d<37 or d>self.span*.79:return move
        if any(u.get('anchored') and dist(p,u['at'])<30 for u in self.live):return move
        # A real target not covered by towers can be worth far more than
        # putting down another refinery. Retain the raid if it has support.
        raid=plan['raid']
        prey=any(k in ('Refinery','Airfield','Factory','Base') and self.now-t<38 and
                 dist(raid,q)<30 for k,q,t,w in self.ops.sites.values())
        battery=any(self.segment_gap(p,raid,q)<fixed_arc(self.ops.enemies,k)+4
                    for k,q,t in c['forts'].values())
        if move in ('gate','coast') and prey and not battery:return move
        if any(self.segment_gap(start,p,q)<fixed_arc(self.ops.enemies,k)+5
               for k,q,t in c['forts'].values()):return move
        if any(u['kind'] in ('Rocket','Gun','Tank','Siege','Sapper','Gunship') and
               self.segment_gap(start,p,u['at'])<21 for u in self.dangerous):return move
        # Leave enough time to replace a miner, lay the first walls or
        # build a flak counter. Never pack a yard just because it is idle.
        homeguard=any((v['kind'] in ('Turret','Bastion','Citadel','Tank','Rocket') or
                      v['kind']=='House' and v.get('passengers')) and not v.get('emp')
                      and any(gap(v,r)<21 for r in self.refs) for v in self.live)
        if move=='stay':
            if not (block and (homeguard or self.income>=2) and self.now>=37):return move
            if self.cash<980 and not tank or self.cash>4100:return move
            if self.pending['Factory'] or self.payment or self.fencing and self.rail_bid:return move
        if self.income==1 and not (homeguard or block and tank):return move
        if not tank and not block:return move
        destination=self.rally_yard(c['goal'],start)
        if not destination:return move
        if self.safety&MARGIN and not self.can_finance_trip(start,destination,tank):
            self.intel_log('delay-survey',c['goal'],self.cash,self.income)
            return move
        plan.update(expansion=destination,farm=c['goal'])
        c['convoy']=self.now
        self.intel_log('turn-to-mine',c['goal'],move,'post' if block else 'screen')
        return 'extend'

    def escort_prospector(self,c):
        if not self.big or not self.income or self.now>450 or self.pending['Hauler']:return
        if self.income>=4 or self.now<32:return
        if self.offsite.get('follow',{}).get('site') is not None:return
        ground=self.central_claim(c)
        if not ground:return
        p,block,tank=ground
        if self.income==1 and (self.cash<2850 or not block):return
        roots=self.bases+self.refs
        if any(dist(u['at'],p)<38 for u in roots):return
        # A working miner is never borrowed to build elsewhere. Only order
        # a long trip while the escort is present and no nearer paid pad
        # is waiting for the spare truck.
        if any(not u.get('worker') for u in self.refs):return
        if self.now-c.get('survey_at',-999)<94:return
        if self.income<3 and not tank and not block:return
        best=min(roots,key=lambda u:dist(u['at'],p))
        if dist(best['at'],p)>self.span*.75:return
        if self.safety&MARGIN and not self.can_finance_trip(best['at'],p,tank,'Hauler'):return
        if any(self.segment_gap(best['at'],p,q)<fixed_arc(self.ops.enemies,k)+4
               for k,q,t in c['forts'].values()):return
        self.extension=(c['goal'],self.now)
        c['survey_at']=self.now
        self.intel_log('escort-truck',c['goal'],self.income)

    def convoy_fund(self,c):
        # Keep part of the next deposit during a productive move. Budget
        # against our own current stream only. A stopped mine, a sighting
        # of armour at home or a dead escort releases the reserve.
        goal=c['goal']
        trip=self.route_order
        if (goal is None or not trip or trip['mode']!='extend' or trip['mine']!=goal
            or self.now-trip['at']>70 or self.bases or self.income>=3):return 0
        rig=next((u for u in self.live if u['id']==trip['id'] and u['kind']=='MCV'),None)
        if not rig or hp(rig)<.62 or not self.central_claim(c):return 0
        cost=self.ops.stats['Refinery']['cost']
        travel=min(44,dist(rig['at'],trip['point'])/max(rig.get('travel_speed',4.),2.)+4)
        return max(0,round(cost-travel*self.stream))

    def build_troops(self,hold,short):
        if not short and self.is_watching(PIVOT):
            c=self.offsite.get('land')
            if c and self.count['Rocket']+self.count['Tank']+self.count['Rifle']>=4:
                hold=max(hold,self.convoy_fund(c))
        return super().build_troops(hold,short)

    def support_camp(self,c):
        """A lone forward yard facing a trickle of infantry needs a
        firing position, not a second surveying truck from home."""
        goal=c['goal']
        if goal is None or self.income!=1 or self.now>300 or self.down:return
        if not self.bases or not self.refs or self.scare or self.guard_alarm:return
        if any(r['mine']==goal or not r.get('worker') for r in self.refs):return
        mine=self.mines[goal]
        p=mine['pad']
        if self.extension and self.extension[0]!=goal:return
        if not any(dist(u['at'],p)<24 for u in self.bases):return
        if self.fleet_reserve or self.air_risk>.47 and self.aa_committed()<self.aa_budget:return
        if self.mine_risk>.4 or self.wound>34:return
        if self.pending['Turret'] or self.pending['Refinery'] or self.now-c.get('post_at',-999)<70:return
        if self.no_site.get('Turret',-1)>self.now:return
        spec=self.ops.stats['Turret']
        if self.industrial()+spec['power']+self.ops.stats['Refinery']['power']<0:return
        if 'Turret' not in self.s['trainable'] or self.cash<spec['cost']+220:return
        if self.cash>=self.ops.stats['Refinery']['cost'] and not self.crisis:return
        if any(dist(p,v['at'])<17 and v['kind'] in ('Turret','Citadel','Bastion') for v in self.live):return
        if any(dist(p,q)<fixed_arc(self.ops.enemies,k)+7 for k,q,t in c['forts'].values()):return
        if any(v['kind'] in ('Gun','Barrage','Siege','Bombard','Gunship') and dist(p,v['at'])<35
               for v in self.dangerous):return
        armor=sum(1+int(v['kind']!='Rocket') for v in self.army if v['kind'] in ('Rocket','Tank','Siege','Hero')
                  and dist(v['at'],p)<22 and hp(v)>.4)
        if armor>=3:return
        if not self.crisis and armor>=2:return
        if self.now-self.last_route>58 and not self.crisis:return
        return True

    def decide_build(self,lane):
        choice=super().decide_build(lane)
        if lane!='defense' or not self.is_watching(CAMP) or choice not in ('Turret',None):return choice
        c=self.offsite.get('land')
        if c and self.support_camp(c):
            c['post_order']=self.now
            return 'Turret'
        return choice

    def landing_screen(self,b,k):
        urgent=super().landing_screen(b,k)
        if k!='Turret' or not self.is_watching(CAMP):return urgent
        c=self.offsite.get('land')
        if not c or self.now-c.get('post_at',-999)>33:return urgent
        mine=self.mines[c['goal']]
        if dist(b['at'],mine['pad'])>26:return urgent
        zone=[(64,mine['unload']),(38,mine['load']),(25,mine['pad']),(12,b['at'])]
        return urgent+zone

    def industrial_sites(self,k,points,attempts):
        choices=super().industrial_sites(k,points,attempts)
        if not self.is_watching(CAMP) or not attempts or k not in ('Airfield','Factory','Barracks'):return choices
        # The public survey intentionally hides an obstruction beyond
        # vision. A ready kit still in the queue is enough to know the
        # previous placement did not work. Remember it even if a probe
        # to the opposite side produced no sites on the following turn.
        c=self.offsite.get('land')
        if not c:return choices
        blocked=c.setdefault('retry',{})
        for place,time in list(blocked.items()):
            if self.now-time>11:del blocked[place]
        for (_,kind),(p,t) in self.last_site.items():
            if kind==k and p and self.now-t<11:blocked[k,tuple(p)]=t
        if not blocked:return choices
        fresh=[q for q in choices if (k,tuple(q)) not in blocked]
        return [q for q in fresh if not any(kind==k and dist(p,q)<4 for kind,p in blocked)] or fresh

    def defend_door(self,c):
        # The closest building can overlook a factory exit long before
        # either army reaches the contested town. One recent recruit may
        # secure that approach while the starting party continues moving.
        if self.now<10 or self.now>166 or not self.big:return
        if self.guard_alarm or self.down or self.scare or self.crisis:return
        if not self.refs or not self.income:return
        buildings=[u for u in self.live if u['kind'] in ('Barracks','Factory') and u.get('ready')]
        if not buildings:return
        if 'door' not in c:
            start=self.s['home']
            entrances=[q for q in self.ops.book['towns'] if q!=c.get('post') and
                dist(q,start)<42 and dist(q,self.enemy)<dist(start,self.enemy)-8 and
                any(dist(u['at'],q)<29 for u in buildings) and self.ops.island(start)==self.ops.island(q)]
            if not entrances:return
            c['door']=min(entrances,key=lambda q:min(dist(u['at'],q)for u in buildings))
        pt=c['door']
        if self.now<c.get('door_wait',-1):return
        if any(dist(pt,q)<fixed_arc(self.ops.enemies,k)+4 for k,q,t in c['forts'].values()):
            c['door_wait']=self.now+24
            return
        if not any(dist(u['at'],pt)<31 for u in buildings):return
        h=next((v for v in self.live+self.s['neutral'] if v['kind']=='House' and
               not v.get('fort') and v.get('ready') and dist(v['at'],pt)<1.2),None)
        if h and h.get('passengers'):
            if not c.get('local_held'):
                c['local_held']=self.now
                self.intel_log('gatehouse',h['id'],list(pt))
            if self.now<116 or any(gap(v,h)<48 for v in self.contacts):
                self.garrison_time[h['id']]=self.now
            return
        if self.now>74 or h and not h.get('free_seats',0):return
        if h:
            walking=next((u for u in self.army if u.get('order')=='garrison' and u.get('target')==h['id']),None)
            if walking:
                self.used.add(walking['id'])
                return
        if any(dist(v['at'],pt)<10 for v in self.dangerous):return
        force=[u for u in self.army if u['kind'] in ('Rocket','Rifle') and hp(u)>.54 and
               not u.get('emp') and not u.get('engaged') and not u.get('rooted')]
        if len(force)<3:return
        guard=[u for u in force if u['id'] not in self.used and u['id']!=c.get('picket') and
               u['id'] not in c['garrison'] and u['order'] not in BUSY and
               dist(u['at'],pt)<33 and self.ops.accessible(u,pt)]
        if not guard:return
        def rank(u):
            return (u['id']!=c.get('keeper'),u['kind']!='Rocket',dist(u['at'],pt))
        unit=min(guard,key=rank)
        uid=unit['id']
        if not h and dist(unit['at'],pt)<7:
            c['door_wait']=self.now+30
            return
        if c.get('keeper')!=uid:
            c['keeper']=uid
            self.intel_log('door-watch',uid,unit['kind'],list(pt))
        if h:self.grouped['garrison',h['id']].append(uid)
        else:self.move(unit,pt,'move',1.5)
        self.used.add(uid)

    def leave_firing_line(self,u):
        # A screen belongs to the fight if the enemy is already arriving.
        # Let the ordinary squad planner use targeting and weapon abilities.
        spec=self.ops.stats[u['kind']]
        return any(gap(u,e)<=spec['weapon']['range']+4.5 and not e.get('emp') and
                   can_damage(spec,e,self.ops.enemies) for e in self.dangerous)

    def hedge_flight(self):
        # One flexible order before first contact costs less than building
        # blind flak batteries. Use public starting capital and the remaining
        # budget compatible with sightings. Do not assume a particular opener.
        if self.aa_committed() or self.recruited['Skyguard'] or self.air_count>.2:return False
        if self.now<(28 if self.big else 20) or self.now>133:return False
        if not self.income or self.down or self.scare or self.guard_alarm or self.fleet_reserve:return False
        if self.cash<1150 or self.n('Rocket')<2 or self.n('Rifle')+self.n('Rocket')<4:return False
        if self.s.get('starting_cash',4000)<8400 and not self.airbase_only:return False
        if self.estimate['bank']<2150 and not self.airbase_only:return False
        if self.anti_ship and self.naval_contact and not self.light_fleet:return False
        return 'Skyguard' in self.s['trainable']

    def industry_choice(self,b,options,keep):
        if (self.is_watching(AIR_WATCH) and b['kind']=='Barracks' and options
            and options[0] in ('Rocket','Rifle') and self.hedge_flight()):
            self.aa_budget=max(1,self.aa_budget)
            options.insert(0,'Skyguard')
        return super().industry_choice(b,options,keep)
