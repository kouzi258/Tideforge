"""A protected reinvestment cycle when the enemy can hold a line.

Expansion, science, and production share a building queue. Reserve only the
next payment. Military forces can interrupt it under confirmed pressure.
"""
from math import dist
from Phoenix import heading,gap,hp,nearest

class Development:
    def __init__(self,development=0,**opts):
        super().__init__(**opts)
        self.development=development
        self.developing=False
        self.institution=None
        self.escrow=0
        self.mobilize=False
        self.bridge_works=False
        self.long_siege=False
        self.new_fort=-1000.
        self.cycle_from=-1000.
        self.last_investment=None
        self.campaign_anchor=None
        self.last_raid=-1000.
        self.last_intrusion=-1000.
        self.saved_objective=None

    def industrial_cycle(self):
        self.escrow=0
        self.institution=None
        self.developing=False
        self.mobilize=False
        self.bridge_works=False
        mode=self.development
        if not mode or self.now<40 or self.down or not self.income or not self.any_yard:return
        # A threat far from home should not interrupt the whole budget.
        intruder=sum(self.ops.enemies[e['kind']]['cost']*hp(e) for e in self.contacts
                if e['kind'] in ('Rocket','Tank','Gun','Mortar','Gunship','Hero','Bombard','Engineer','MCV','Cruiser','Siege','Barrage')
                and any(gap(e,a)<22 for a in self.bases+self.refs))
        if (intruder>=800 or self.mine_risk>.55 or self.wound>55 or self.scare and self.local_force>1300):
            self.last_intrusion=self.now
        if self.naval_contact and self.n('Mariner')==0 and not self.light_fleet:return
        if self.remote and not self.n('Gunship') or self.overseas or self.maritime and not self.ops.sites:return
        if not self.big and self.now<165:return
        n=self.n
        tech=self.s['technology']
        air=self.air_risk>.54
        urgency=intruder>1400 or self.down or self.now-self.last_intrusion<6
        self.long_siege=bool(self.now-self.siege_seen<60 or self.airdenied or self.garrisoned>=3 or
                         self.now>210 and (self.intel_due or self.ops.sites))
        self.mobilize=(self.big and not urgency and self.now>75 and self.now<260 and self.income>=1 or
                       self.long_siege and self.income>=2) and not air
        if urgency or (self.now<65 and (self.cash<3400 or self.garrisoned<2)) or self.anti_ship and not self.light_fleet:return
        if not self.big and (not self.long_siege or self.now<190):return
        if mode==1 and (not self.long_siege or self.now<112):return
        if mode>=5 and not self.long_siege and self.now<142:return
        if air and not self.aa_committed() and self.count['Barracks']:return
        self.developing=True
        if self.cycle_from<0:self.cycle_from=self.now
        self.bridge_works=mode in (3,4) and self.long_siege and self.income>=2
        # Protect the second source before committing the sole queue to
        # a 55-second research project, unless a new pad cannot be reached.
        early_science=mode in (4,5) and self.income and (self.garrisoned>=3 or self.now>120)
        if self.income<2 and self.now>65 and not early_science:
            self.do_expand=True
            if self.now-self.cycle_from<114 or self.extension and self.now-self.extension[1]<46:
                if not self.pending['Refinery']:
                    self.institution='Refinery'
                return
        if not self.long_siege and self.now<119:return
        if not n('Academy'):self.institution='Academy'
        elif not n('Factory') and self.count['Academy']:self.institution='Factory'
        elif tech>=2 and not n('Lab') and (self.income>=2 or self.now>215) and (
              mode!=1 or n('Gun') or self.now>270):self.institution='Lab'
        elif tech>=3 and self.count['Factory'] and n('Bombard')<2:self.institution='Bombard'
        elif tech>=2 and self.count['Factory'] and n('Gun')<2:self.institution='Gun'
        elif self.income<3 and self.now>160 and not self.pending['Refinery']:
            self.do_expand=True
            self.institution='Refinery'
        elif mode in (2,4) and tech==3 and not n('Orbital') and self.income>=2 and self.now>230:
            self.institution='Orbital'
            self.super_fund=True
        if self.institution and self.no_site.get(self.institution,-1)>self.now:
            self.institution=None

    def budget_line(self,channel,land,grid):
        k=self.institution
        if not self.developing or not k:return None
        if channel=='defense':return None
        if k in ('Bombard','Gun','Orbital'):return None
        if k=='Refinery' and not self.mine_hint:return None
        if k=='Factory' and not land:return None
        v=self.ops.stats[k]
        if any(not self.count[p] for p in v['requires']):return None
        if grid+v['power']<0:return 'Plant' if not self.pending['Plant'] else None
        return k

    def ensure_payment(self,keep):
        if not self.developing:return keep
        k=self.institution
        if not k or k=='Refinery' and not (self.mine_hint or self.extension and self.now-self.extension[1]<62):return keep
        if k not in ('Bombard','Gun') and self.pending[k]:return keep
        if k in ('Academy','Lab','Factory') and self.pending['Refinery'] and self.income<2:return keep
        self.escrow=self.ops.stats[k]['cost']
        if k=='Refinery' and not self.mine_hint:
            self.escrow=min(max(keep,650),1850)
        if k!=self.last_investment:
            self.intel_log('save',k,self.escrow)
            self.last_investment=k
        return max(keep,self.escrow)

    def industry_choice(self,b,options,keep):
        k=options[0]
        if self.developing and self.escrow:
            if k==self.institution:return 0
            if k in ('Interceptor','Skyguard','Mariner','Seeker') and not self.n(k):return keep
            if k=='Engineer' and self.income<=1 and not self.supply and not self.n('Engineer') and self.cash>750:return keep
            if k in ('MCV','Hauler'):return keep
            keep=max(keep,self.escrow)
        return keep

    def worksite(self,k):
        if not self.bridge_works or not self.front_online or not self.outpost or k!='Factory':return None
        _,p,aim,_=self.outpost
        if any(gap(h,{'at':p})<18 and h['kind'] in ('Bombard','Tank','Gun','Siege','Turret')for h in self.contacts):return None
        return heading(p,aim,-12)
