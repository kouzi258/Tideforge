"""Runtime and intelligence contract of the desktop strategic controller.
Runs with only the standard library, like the deployed Bot.
"""
import sys,json,unittest,copy
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path[:0]=[str(ROOT/'arena/sdk'),str(ROOT/'arena/bots')]
import tideforge as tf,botkit,helm_net
from desktop_state import State
from Helm import Bot

class Guard(dict):
    """Allow only seat information. Any attempt to read the opponent ID fails."""
    def __getitem__(self,key):
        if key in ('match','opponent','final_economies','enemy_cash','labels','limit_ticks'):
            raise AssertionError(key)
        return super().__getitem__(key)
    def get(self,key,default=None):
        if key in ('match','opponent','final_economies','enemy_cash','labels','limit_ticks'):
            raise AssertionError(key)
        return super().get(key,default)

def entity(uid,k,p,**options):
    return dict(id=uid,kind=k,at=list(p),hp=500,max_hp=500,ready=True,in_vision=True,**options)

class TestHelm(unittest.TestCase):
    def setUp(self):
        self.env=tf.Env(ticks=10)
        self.s=self.env.reset(map='strait',faction='seawall',opponent='impossible_full',
                                   limit_seconds=222,starting_cash=19350,record=False)
        botkit._query=lambda method,q:getattr(self.env,method)(**q,side=0)
    def tearDown(self):
        self.env.close()
    def commander(self):
        b=Bot()
        b.act(Guard(self.s))
        return b
    def contacts(self,b,t,units,civilians=()):
        s=Guard(self.s,tick=int(t*20),seconds=t,enemy=units,neutral=list(civilians))
        b.s=s
        b.now=t
        b.observe_contacts(s)
        b.ops.update(s)
        b.assess()
        import recon
        recon.update(b)
    def post(self,mask=63):
        b=Bot(safety=32319|(mask<<15))
        actions=b.act(Guard(self.s))
        return b,b.ground_state(),actions

    def test_crossing_public_map_without_knowledge(self):
        b,c,out=self.post()
        self.assertEqual(b.mines[c['goal']]['pad'],[0,12])
        self.assertEqual(c['post'],[-18,-43])
        self.assertFalse(any(x['kind']=='House'for x in self.s['neutral']))
        self.assertFalse([a for a in out if a['cmd']=='garrison'])
        group=set(c['garrison'])
        self.assertTrue(1<len(group)<=3)
        self.assertTrue(group.issubset({uid for a in out if a['cmd']=='move'for uid in a['units']}))
        # On an exhausted seat, no enemy cash, identities or private timers
        # are available, even if the game is being played by a human.
        self.assertTrue(any(u['kind']=='Rocket'and u['id'] in group for u in b.army))
        self.assertTrue(any(u['kind']=='Rocket'and u['id'] not in group for u in b.army))
        alone=Bot(safety=32319)
        alone.act(Guard(self.s))
        self.assertNotIn('land',alone.offsite)

    def test_crossing_last_space_and_revealed_garrison(self):
        b,c,_=self.post(3)
        b.now=23.
        house=entity(301,'House',c['post'],free_seats=1,passengers=[])
        b.used.clear();b.grouped.clear()
        b.s=Guard(self.s,neutral=[house])
        b.watch_crossing(c)
        self.assertEqual(len(b.grouped['garrison',301]),1)
        b.used.clear();b.grouped.clear()
        house['free_seats']=0
        b.watch_crossing(c)
        self.assertFalse(b.grouped)
        b.s=Guard(self.s,enemy=[house],neutral=[])
        b.read_ground()
        b.watch_crossing(c)
        self.assertIn(301,c['forts'])
        self.assertFalse(b.grouped)
        b.s=Guard(self.s,neutral=[house])
        b.now+=1.
        b.read_ground()
        self.assertNotIn(301,c['forts'])

    def test_crossing_unseen_defence_does_not_follow_scout(self):
        b,c,_=self.post()
        p=c['post']
        house=entity(391,'House',p)
        b.s=Guard(self.s,enemy=[house])
        b.read_ground()
        b.s=Guard(self.s,enemy=[])
        b.now+=40.
        b.read_ground()
        self.assertIn(391,c['forts'])
        b.now+=90.
        b.read_ground()
        self.assertNotIn(391,c['forts'])

    def test_crossing_mixed_column_keeps_standoff_and_skill_orders(self):
        from math import dist
        b,c,_=self.post()
        p=c['post']
        arc=b.ops.enemies['Turret']['weapon']['range']
        tower=entity(412,'Turret',p)
        tower['hp']=tower['max_hp']=4000
        scout=entity(411,'Scout',[p[0]-arc,p[1]],order='advance')
        mortar=entity(413,'Bombard',[p[0]-arc-5,p[1]],order='advance',range=arc+7)
        launch=entity(414,'Rifle',[p[0]-arc,p[1]],order='rush')
        s=Guard(self.s,own=[scout,mortar,launch],enemy=[tower])
        c['forts']={412:('Turret',p,b.now)}
        mixed=dict(cmd='attack',units=[411,413,414],target=412)
        out=b.route_around(s,[mixed],c)
        self.assertEqual(out[0],dict(cmd='attack',units=[413,414],target=412))
        self.assertEqual(out[1]['cmd'],'move')
        self.assertGreater(dist(out[1]['at'],p),arc+1)
        self.assertEqual(mixed['units'],[411,413,414])
        # A nearly destroyed battery can be finished. Even a whole
        # column far across the island cannot help the lone scout now.
        tanks=[entity(800+i,'Tank',self.s['home']) for i in range(12)]
        self.assertFalse(b.breach_strength([scout,*tanks],tower,'Turret',p,c['forts']))
        tower['hp']=3
        self.assertTrue(b.breach_strength([scout],tower,'Turret',p,c['forts']))

    def inside(self,truck=None):
        from minescreen import layout,tile
        b,c,_=self.post(16)
        m=b.mines[0]
        lines=layout(m,3,3)
        walls=[entity(510+i,'Wall',p,can_sell=True)for i,p in enumerate([q for line in lines for q in line])]
        truck=entity(509,'Hauler',truck or [-175,-4],order='stop')
        ref=entity(508,'Refinery',m['pad'],worker=None,mine=0,queue=[])
        b.own=b.live=[ref,truck]+walls
        b.refs=[ref];b.refs[0]['worker']=None
        b.orders=[];b.using.clear();b.sold.clear();b.pending.clear()
        b.income=b.supply=0
        interior=b.lane(ref)
        self.assertIn(tile(m['unload']),interior)
        self.assertIn(tile(m['load']),interior)
        return b,truck,ref

    def test_crossing_enclosed_income_and_handoff(self):
        from unittest.mock import patch
        b,truck,ref=self.inside()
        b.income,b.supply=1,1
        truck['order']='mine';ref['worker']=truck['id']
        b.settle_workers()
        self.assertEqual((b.income,b.stream),(0,6))
        self.assertEqual(b.staff(),0)
        self.assertEqual(b.orders,[dict(cmd='stop',units=[truck['id']])])
        ref['worker']=None;truck['order']='stop'
        b.orders.clear();b.using.clear()
        with patch.object(b,'buy',return_value=True)as buy:
            b.staff()
            buy.assert_called_once_with(ref,'Hauler')
            self.assertEqual(b.orders,[])
        truck['at']=b.mines[0]['unload']
        with patch.object(b,'buy',return_value=False)as buy:
            b.staff()
            buy.assert_not_called()
            self.assertEqual(b.orders,[dict(cmd='mine',units=[truck['id']],mine=0)])

    def test_crossing_last_mine_without_cash_reopens_one_gate(self):
        from unittest.mock import patch
        b,truck,ref=self.inside()
        b.cash=100
        with patch.object(b,'buy',return_value=False):
            b.staff()
        self.assertEqual(len(b.orders),1)
        self.assertEqual(b.orders[0]['cmd'],'sell')
        b.own=[u for u in b.own if u['id']!=b.orders[0]['actor']]
        self.assertFalse(b.lane(ref))
        self.assertGreater(b.rail_after,b.now)

    def test_crossing_one_guard_no_mining_chase(self):
        from strongpoint import PICKET
        b,c,_=self.post()
        b.safety|=PICKET
        b.now=67
        b.used.clear();b.orders.clear()
        m=b.mines[0]
        r=entity(302,'Rocket',[-151,15],order='stop')
        ref=entity(303,'Refinery',m['pad'],mine=0,worker=604)
        b.refs=[ref];b.live=[r,ref];b.income=1;b.army=[r]
        far=entity(304,'Scout',[-138,0])
        b.s=Guard(self.s,enemy=[far])
        b.mind_drill(c)
        self.assertEqual(b.used,{302})
        self.assertEqual(b.orders[0]['cmd'],'advance')
        b.used.clear();b.orders.clear()
        far['at']=[-173,-6]
        b.mind_drill(c)
        self.assertIn(302,b.grouped['attack',304])
        b.used.clear();b.orders.clear()
        b.income=2
        b.mind_drill(c)
        self.assertFalse(b.used)

    def test_crossing_refund_requires_a_complete_recovery(self):
        from strongpoint import PICKET
        b,c,_=self.post()
        b.safety|=PICKET
        b.now=126.;b.cash=70;b.income=b.supply=0
        b.orders.clear();b.sold.clear();b.pending.clear()
        ref=entity(303,'Refinery',b.mines[0]['pad'],mine=0,worker=None,queue=[])
        b.own=b.live=[ref]
        b.refs=[ref]
        b.bases=[entity(304,'Base',[-160,22])]
        b.live+=b.bases
        b.spare_power=45
        b.count.clear()
        b.count.update(Barracks=1,Plant=1,Wall=6,Base=1,Refinery=1)
        for i,kind in enumerate(['Plant','Barracks']+['Wall']*6):
            price=b.ops.stats[kind]['cost']//2
            b.live.append(entity(601+i,kind,[-163,6],sale_value=price,can_sell=True))
        b.cash=0
        self.assertFalse(b.rescue_drill())
        self.assertEqual(b.orders,[])
        b.cash=70
        b.s=Guard(self.s,enemy=[entity(710,'Scout',[-180,-8])])
        self.assertFalse(b.rescue_drill())
        b.s=Guard(self.s,enemy=[])
        b.spare_power=29
        self.assertFalse(b.rescue_drill())
        b.spare_power=45
        self.assertTrue(b.rescue_drill())
        self.assertEqual(b.orders[-1],dict(cmd='train',actor=303,kind='Hauler'))
        actors=[a['actor']for a in b.orders[:-1]if a['cmd']=='sell']
        self.assertEqual(len(set(actors)),len(b.orders)-1)
        self.assertFalse(set(actors)&{303,304})
        self.assertGreaterEqual(b.cash,0)
        self.assertFalse(b.rescue_drill())

    def test_crossing_resumes_survey_after_cooldown(self):
        from unittest.mock import patch
        from strongpoint import INVEST
        b,c,_=self.post()
        b.safety|=INVEST
        m=b.mines[c['goal']]
        b.bases=[entity(331,'Base',[8,20])]
        b.refs=[entity(332,'Refinery',b.mines[0]['pad'],mine=0,worker=333)]
        b.live=b.bases+b.refs
        b.do_expand=True;b.pending.clear()
        b.now=222.
        f=b.offsite['follow']
        f.update(front=True,secure=True)
        with patch('consolidation.sites',return_value=[]) as survey:
            b.claim_pad()
            self.assertTrue(survey.called)
            self.assertEqual(f['probe'],224.)
        with patch('consolidation.sites',return_value=[m['pad']]) as survey:
            for t in (222.5,223.,223.5):
                b.now=t;b.claim_pad()
            survey.assert_not_called()
            b.now=224.
            self.assertTrue(b.claim_pad())
        self.assertEqual(f['site'],m['mine'])
        self.assertEqual(b.mine_hint,m['pad'])

    def test_crossing_lost_race_clears_walk_and_returns_to_ore(self):
        from strongpoint import RECOVER
        from math import dist
        b,c,_=self.post(3)
        b.safety|=RECOVER
        u=next(u for u in b.army if u['id'] in c['garrison'])
        p=c['post']
        u.update(order='move',at=[p[0]+8,p[1]+3],dest=p)
        b.army=[u];b.now=26.;b.orders.clear();b.used.clear()
        c['forts'][302]=('House',p,b.now)
        b.watch_crossing(c)
        self.assertEqual(b.orders[0]['cmd'],'move')
        self.assertGreater(dist(b.orders[0]['at'],p),23)
        b.now=41.;b.orders.clear();b.used.clear()
        b.watch_crossing(c)
        self.assertFalse(b.orders)

    def test_crossing_eta_changes_commitment_without_private_data(self):
        b,c,_=self.post()
        b.posture=0
        here=b.s['home'];there=b.enemy
        b.s=Guard(self.s,home=[174,-26]);b.enemy=[-174,26]
        self.assertEqual(b.race_size(c,c['post'],b.army,1),(0,1))
        self.assertTrue(c['probe_only'])
        b.s=Guard(self.s,home=here);b.enemy=there
        b.posture=2
        # Reverse the known faction speeds. A close first race should
        # still commit some anti-armour fire instead of always probing.
        a,e=b.ops.stats,b.ops.enemies
        b.ops.stats,b.ops.enemies=e,a
        try:
            other=b.race_size({},c['post'],b.army,2)
            self.assertEqual(other,(1,2))
        finally:b.ops.stats,b.ops.enemies=a,e

    def test_crossing_expansion_requires_a_screen_and_clear_pad(self):
        b,c,_=self.post()
        b.income=2
        b.now=205.
        b.extension=None
        b.refs=[entity(672,'Refinery',b.mines[0]['pad'],mine=0)]
        b.dangerous=[]
        b.escorted_mine(c)
        self.assertIsNone(b.extension)
        b.army=[entity(68,'Tank',[-15,16])]
        b.dangerous=[entity(70,'Tank',[-10,16])]
        b.escorted_mine(c)
        self.assertIsNone(b.extension)
        b.dangerous=[]
        b.escorted_mine(c)
        self.assertEqual(b.extension,(c['goal'],205.))

    def protected_crossing(self):
        b,c,_=self.post(4095)
        b.now=55.
        b.income=1
        b.cash=1100
        b.crisis=b.scare=b.down=b.guard_alarm=False
        b.extension=None
        b.air_risk=b.mine_risk=b.wound=b.fleet_reserve=0.
        b.payment=None
        b.roaming='auto'
        b.pending.clear()
        r=entity(801,'Refinery',b.mines[0]['pad'],worker=806,mine=0)
        yard=entity(802,'Base',[-170,24])
        b.bases=[yard]
        b.refs=[r]
        b.dangerous=[]
        b.army=[entity(803,'Rocket',[5,11]),entity(804,'Rocket',[-178,10])]
        b.live=[r,yard,*b.army,entity(805,'House',c['post'],passengers=[991])]
        b.ops.sites={}
        b.roster_seen={}
        b.span=352
        return b,c,yard

    def test_crossing_only_an_actual_guard_can_secure_a_deposit(self):
        b,c,yard=self.protected_crossing()
        self.assertTrue(b.central_claim(c))
        b.army[0]['at']=list(c['post'])
        self.assertIsNone(b.central_claim(c))
        b.army[0]['at']=[3,11]
        b.live.pop()
        self.assertIsNone(b.central_claim(c))
        b.army[0]['kind']='Tank'
        self.assertTrue(b.central_claim(c))
        b.dangerous=[entity(911,'Tank',[11,16])]
        self.assertIsNone(b.central_claim(c))
        b.dangerous=[]
        b.roster_seen[911]=('Tank',[11,16],47,500,False)
        self.assertIsNone(b.central_claim(c))
        b.now+=6
        self.assertTrue(b.central_claim(c))
        c['forts'][913]=('Turret',[6,15],48)
        self.assertIsNone(b.central_claim(c))

    def test_crossing_mcv_redirects_blind_trip_but_keeps_clear_raid(self):
        from unittest.mock import patch
        from consolidation import Consolidation
        b,c,yard=self.protected_crossing()
        plan=dict(raid=[184,2],farm=7,expansion=[-210,46])
        with patch.object(Consolidation,'propose_move',return_value='gate'):
            self.assertEqual(b.propose_move(yard,plan),'extend')
            self.assertEqual(plan['farm'],c['goal'])
            self.assertLess(plan['expansion'][0],0)
            b.ops.sites[110]=('Refinery',[180,2],50,False)
            self.assertEqual(b.propose_move(yard,plan),'gate')
            c['forts'][55]=('House',[146,2],54)
            self.assertEqual(b.propose_move(yard,plan),'extend')
            b.guard_alarm=True
            self.assertEqual(b.propose_move(yard,plan),'gate')
            b.guard_alarm=False
            b.extension=(7,b.now)
            self.assertEqual(b.propose_move(yard,plan),'gate')

    def test_crossing_miner_project_uses_surplus_and_checks_rear(self):
        b,c,yard=self.protected_crossing()
        b.escort_prospector(c)
        self.assertIsNone(b.extension)
        b.income=2
        b.refs[0]['worker']=0
        b.escort_prospector(c)
        self.assertIsNone(b.extension)
        b.refs[0]['worker']=805
        b.escort_prospector(c)
        self.assertEqual(b.extension,(c['goal'],b.now))
        b.extension=None
        b.escort_prospector(c)
        self.assertIsNone(b.extension)

    def test_crossing_moving_yard_savings_end_when_escort_dies(self):
        b,c,yard=self.protected_crossing()
        b.bases=[]
        yard['kind']='MCV'
        b.stream=25
        b.route_order=dict(mode='extend',at=43,point=[-12,12],mine=c['goal'],id=yard['id'])
        keep=b.convoy_fund(c)
        self.assertTrue(800<keep<2500)
        b.army.pop(0)
        self.assertEqual(b.convoy_fund(c),0)

    def test_crossing_yard_in_range_spends_on_the_lane_not_a_spare_rig(self):
        from unittest.mock import patch
        from consolidation import Consolidation
        from strongpoint import CAMP
        b,c,yard=self.protected_crossing()
        b.safety|=CAMP
        yard['at']=[-14,18]
        b.extension=(c['goal'],b.now)
        b.last_route=b.now-5
        b.s=Guard(self.s,trainable=['Turret'])
        b.industrial=lambda:32
        with patch.object(Consolidation,'buy',return_value=True) as inherited:
            self.assertFalse(b.buy(b.refs[0],'Hauler'))
            inherited.assert_not_called()
            b.refs[0]['worker']=None
            self.assertTrue(b.buy(b.refs[0],'Hauler'))
            self.assertFalse(b.support_camp(c))
            b.refs[0]['worker']=706
            self.assertTrue(b.support_camp(c))
            c['post_order']=b.now
            self.assertTrue(b.buy(yard,'Turret',2500))
            inherited.assert_called_with(yard,'Turret',0)
        self.assertFalse(b.support_camp(c))
        sector=b.landing_screen(yard,'Turret')
        self.assertEqual(sector[0][1],b.mines[c['goal']]['unload'])
        b.now+=45
        self.assertFalse(b.landing_screen(yard,'Turret'))

    def test_crossing_outpost_does_not_supersede_power_or_real_air_raid(self):
        from strongpoint import CAMP
        b,c,yard=self.protected_crossing()
        b.safety|=CAMP
        yard['at']=[-14,18]
        b.last_route=b.now-5
        b.s=Guard(self.s,trainable=['Turret'])
        b.industrial=lambda:0
        self.assertFalse(b.support_camp(c))
        b.industrial=lambda:32
        self.assertTrue(b.support_camp(c))
        b.dangerous=[entity(733,'Gunship',[12,21])]
        self.assertFalse(b.support_camp(c))
        b.dangerous=[]
        b.air_risk=.7
        b.aa_budget=3
        self.assertFalse(b.support_camp(c))

    def test_crossing_rejected_footprint_survives_a_blank_probe(self):
        from unittest.mock import patch
        from Helm import Logistics
        from strongpoint import CAMP
        b,c,yard=self.protected_crossing()
        b.safety|=CAMP
        p=[187,-37]
        alt=[176,-44]
        b.last_site={(yard['id'],'Airfield'):(p,b.now-2)}
        with patch.object(Logistics,'industrial_sites',side_effect=lambda k,pts,n:pts):
            self.assertEqual(b.industrial_sites('Airfield',[],1),[])
            b.last_site={(yard['id'],'Airfield'):(None,b.now)}
            b.now+=2
            self.assertEqual(b.industrial_sites('Airfield',[p,alt],2),[alt])
            self.assertEqual(b.industrial_sites('Airfield',[p],3),[])
            self.assertEqual(b.industrial_sites('Refinery',[p],3),[p])
            b.now+=12
            self.assertEqual(b.industrial_sites('Airfield',[p],4),[p])

    def test_crossing_door_guard_spares_the_ore_sentry_and_needs_sight(self):
        from strongpoint import GATEHOUSE
        b,c,yard=self.protected_crossing()
        b.safety|=GATEHOUSE
        b.own=[]
        b.used.clear();b.orders.clear();b.grouped.clear()
        post=[-146,15]
        g=entity(797,'Rocket',[-159,17],order='stop')
        rookie=entity(798,'Rifle',[-159,17],order='stop')
        c['picket']=804
        b.army+=[g,rookie]
        for u in b.army:u.setdefault('order','stop')
        b.live.extend([g,rookie,entity(799,'Barracks',[-161,25])])
        b.s=Guard(self.s,neutral=[])
        b.defend_door(c)
        self.assertEqual(c.get('keeper'),797)
        self.assertEqual(b.used,{797})
        self.assertFalse([k for k in b.grouped if k[0]=='garrison'])
        self.assertTrue(any(q['cmd']=='move'and q['at']==post for q in b.orders))
        b.used.clear()
        house=entity(781,'House',post,passengers=[],free_seats=1)
        b.s=Guard(self.s,neutral=[house])
        b.defend_door(c)
        self.assertEqual(b.grouped['garrison',781],[797])
        b.used.clear();b.grouped.clear()
        c['forts'][781]=('House',post,b.now)
        b.defend_door(c)
        self.assertFalse(b.used)
        self.assertFalse(b.grouped)

    def test_crossing_at_the_mine_do_not_pull_a_rocket_out_of_range(self):
        from strongpoint import GATEHOUSE
        b,c,yard=self.protected_crossing()
        b.safety|=GATEHOUSE
        b.orders.clear();b.used.clear()
        b.army=[entity(702,'Rocket',[-174,-4],order='attack')]
        threat=entity(888,'Tank',[-166,-5])
        b.dangerous=[threat]
        b.s=Guard(self.s,enemy=[threat])
        b.mind_drill(c)
        self.assertFalse(b.used)
        b.dangerous=[]
        b.s=Guard(self.s,enemy=[])
        b.mind_drill(c)
        self.assertEqual(b.used,{702})

    def test_crossing_one_air_guard_requires_a_plausible_budget(self):
        from strongpoint import AIR_WATCH
        b,c,yard=self.protected_crossing()
        b.safety|=AIR_WATCH
        b.air_count=0
        b.airbase_only=False
        b.air_risk=.04
        b.aa_budget=0
        b.cash=1230
        b.s=Guard(self.s,starting_cash=12100,trainable=['Skyguard'])
        b.count['Rocket']=4
        b.estimate=dict(b.estimate,bank=300)
        self.assertFalse(b.hedge_flight())
        b.estimate['bank']=7300
        self.assertTrue(b.hedge_flight())
        orders=['Rocket']
        b.industry_choice(dict(kind='Barracks'),orders,0)
        self.assertEqual(orders,['Skyguard','Rocket'])
        self.assertEqual(b.aa_budget,1)
        b.pending['Skyguard']=1
        self.assertFalse(b.hedge_flight())
        b.pending['Skyguard']=0
        b.s=Guard(self.s,starting_cash=4000,trainable=['Skyguard'])
        self.assertFalse(b.hedge_flight())
        b.recruited['Skyguard']=1
        b.airbase_only=True
        self.assertFalse(b.hedge_flight())

    def test_crossing_trip_counts_delivered_loads_and_risk_at_arrival(self):
        from strongpoint import MARGIN, PIVOT, CAMP
        from unittest.mock import patch
        from consolidation import Consolidation
        b,c,yard=self.protected_crossing()
        b.safety|=MARGIN|PIVOT|CAMP
        b.industrial=lambda:30
        b.supply=0
        plan=dict(raid=[183,2],farm=7,expansion=[-210,46])
        budget=b.ops.stats['Refinery']['cost']
        b.cash=200
        with patch.object(Consolidation,'propose_move',return_value='gate'):
            self.assertEqual(b.propose_move(yard,plan),'gate')
            self.assertEqual(plan['farm'],7)
            b.cash=budget
            self.assertEqual(b.propose_move(yard,plan),'extend')
        # Ignore future supply captures. A new power station or truck costs
        # actual money, even with the cash for the refinery already reserved.
        b.cash=budget-250
        self.assertTrue(b.can_finance_trip([0,0],[1,1],True))
        self.assertFalse(b.can_finance_trip([0,0],[1,1],True,'Hauler'))
        b.industrial=lambda:0
        self.assertFalse(b.can_finance_trip([0,0],[1,1],True))
        b.income=2
        self.assertTrue(b.can_finance_trip([0,0],[1,1],True))

    def test_crossing_soldiers_cannot_claim_supply(self):
        b,c,_=self.post()
        station=entity(76,'Station',[-6,-40],service='supply')
        house=entity(77,'House',c['post'],passengers=[81,82])
        engineer=entity(78,'Engineer',[-72,-47],order='stop')
        b.now=70;b.s=Guard(self.s,neutral=[station])
        b.live=[house]
        b.dangerous=[]
        b.protected_prize(c)
        self.assertFalse(b.eng_jobs)
        b.live.append(engineer)
        b.protected_prize(c)
        self.assertIn(78,b.eng_jobs)
        self.assertEqual(b.eng_jobs[78][0],station['at'])

    def test_beach_is_not_open_ocean(self):
        b=self.commander()
        b.safety=2
        b.bases=[entity(991,'Base',[1,2])]
        old=botkit._query
        queries=[]
        def place(kind,q):
            queries.append((kind,q))
            return [[9,3]]
        try:
            botkit._query=place
            self.assertTrue(b.land_access())
            self.assertTrue(b.land_access())
            self.assertEqual(len(queries),1)
            b.bases[0]['at']=[15,3]
            self.assertTrue(b.land_access())
            self.assertEqual(len(queries),2)
        finally:botkit._query=old

    def test_stranded_fleet(self):
        from operations import can_damage
        b=self.commander()
        b.safety=1
        b.count.clear()
        b.pending.clear()
        b.count['Shipyard']=1
        b.air_risk=.82
        dock=entity(30,'Shipyard',[0,0])
        air=entity(51,'Gunship',[3,5])
        b.contacts=[air]
        self.assertFalse(can_damage(b.ops.stats['Frigate'],air,b.ops.enemies))
        self.assertTrue(can_damage(b.ops.stats['Cutter'],air,b.ops.enemies))
        self.assertGreater(b.patrol_need(dock),0)
        b.reading['Sub']=1
        self.assertEqual(b.patrol_need(dock),0)
        b.count['Frigate']=1
        self.assertGreater(b.patrol_need(dock),0)

    def test_two_teasers_do_not_force_a_retreat(self):
        b=self.commander()
        b.safety=4
        b.now=95.
        b.any_yard=1
        yard=entity(70,'Base',[0,0])
        yard['hp']=1600
        yard['max_hp']=b.ops.stats['Base']['hp']
        b.contacts=[entity(71,'Scout',[4,1]),entity(72,'Scout',[4,0])]
        self.assertFalse(b.yard_at_risk(yard))
        b.contacts=[entity(73,'Tank',[3,1]),entity(74,'Tank',[4,0]),entity(75,'Tank',[5,0])]
        b.wound=50
        b.cover=[]
        b.shock=1600
        self.assertTrue(b.yard_at_risk(yard))
        yard['hp']=370
        self.assertFalse(b.yard_at_risk(yard))
        yard['hp']=1600
        b.any_yard=2
        self.assertFalse(b.yard_at_risk(yard))

    def test_opening_lane_cost_and_alarm(self):
        b=self.commander()
        b.portfolio=55
        b.count.clear()
        b.pending.clear()
        b.down=b.scare=b.guard_alarm=b.naval_contact=False
        b.air_risk=b.mine_risk=0
        b.now=3
        for funds,target in ((6419,False),(6420,'Airfield')):
            b.cash=funds
            b.lead_line=None
            q=[]
            b.opening_lane(q,True)
            self.assertEqual(q,['Refinery'] if target else [])
            self.assertEqual(b.lead_line,target)
        b.now=13
        b.count['Refinery']=1
        b.cash=3200
        q=[]
        b.opening_lane(q,True)
        self.assertEqual(q,['Plant','Airfield'])
        b.guard_alarm=True
        q=[]
        b.opening_lane(q,True)
        self.assertFalse(q)
        b.guard_alarm=False
        b.opening_lane(q,True)
        self.assertFalse(q)
        b.lead_line='Factory'
        b.opening_lane(q,True)
        self.assertFalse(q)
        self.assertFalse(b.lead_line)

    def test_priority_after_save_during_mine_construction(self):
        b=Bot(portfolio=39)
        s=self.s
        for _ in range(15):
            a=b.act(Guard(s))
            s,*_=self.env.step(a)
        self.assertEqual(b.lead_line,'Factory')
        self.assertTrue(b.pending['Refinery'])
        stash=json.loads(json.dumps(State(b,'Helm').read()))
        copybot=Bot()
        State(copybot,'Helm').write(stash,s)
        for _ in range(32):
            a=b.act(Guard(s))
            self.assertEqual(a,copybot.act(Guard(s)))
            s,*_=self.env.step(a)
        self.assertTrue(b.n('Factory'))
        self.assertEqual(b.n('Factory'),copybot.n('Factory'))

    def test_mortar_blocks_burning_water_but_not_land(self):
        from unittest.mock import patch
        b=self.commander()
        b.gale=True
        b.salvos=True
        b.live=[entity(801,'Mortar',[0,0],order='hold',cooldown=0)]
        b.s=Guard(self.s,enemy=[],last_seen_buildings=[dict(kind='Plant',at=[18,0],seen_tick=0)])
        b.contacts=[]
        b.aimed={}
        b.used=set()
        b.orders=[]
        with patch.object(b.ops,'on_land',return_value=False):
            b.batteries()
        self.assertFalse(b.orders)
        self.assertFalse(b.aimed)
        with patch.object(b.ops,'on_land',return_value=True):
            b.batteries()
        self.assertEqual(b.orders,[dict(actor=801,cmd='use',at=[18,0])])

    def test_industry_does_not_repeat_blind_site_probes(self):
        from unittest.mock import patch
        b=self.commander()
        b.ops.book=botkit.data('bay')
        b.safety=575
        b.now=100.
        opts=[[28,29],[27,24]]
        with patch('Helm.sites',return_value=[]):
            self.assertEqual(b.industrial_sites('Airfield',opts,0),opts)
            self.assertEqual(b.industrial_sites('Barracks',opts,0),[])
            self.assertEqual(b.industrial_sites('Factory',opts,0),[])
            b.now+=155
            self.assertEqual(b.industrial_sites('Factory',opts,0),opts)
            self.assertEqual(b.industrial_sites('Barracks',opts+[[32,16]],0),[[32,16]])

    def test_power_link_requires_blocked_shore_and_recovery_money(self):
        from unittest.mock import patch
        b=self.commander()
        b.ops.book=botkit.data('bay')
        b.safety=1599
        b.now,b.cash,b.income,b.any_yard=100.,3100,1,1
        b.count.clear()
        b.pending.clear()
        b.live=b.bases=[entity(501,'Base',[47,44])]
        b.scare=True
        b.orders=[]
        b.no_site={}
        self.assertIsNone(b.power_link())
        b.no_site.update(Airfield=125.)
        b.cash=1700
        self.assertIsNone(b.power_link())
        b.cash=3100
        def loc(k,*args,**kwargs):
            return [[30,38]] if k=='Plant' else [[28,29]]
        with patch('Helm.sites',side_effect=loc):
            self.assertEqual(b.power_link(),'Plant')
            self.assertIsNone(b.power_link())
            b.now+=7
            b.no_site['Barracks']=140.
            b.live=b.bases+[entity(502,'Plant',[30,38])]
            self.assertIsNone(b.power_link())
            self.assertNotIn('Barracks',b.no_site)
            self.assertNotIn('link',b.offsite)

    def coast_test_bot(self,flags=6144):
        b=self.commander()
        b.safety=63|flags
        # New two-source fixture, no recorded map positions or handles.
        b.now=262.
        b.s=Guard(self.s,tick=5240,seconds=b.now,trainable=['Gunship'],enemy=[])
        b.cash=1330
        b.income=b.any_yard=1
        b.scare=b.guard_alarm=b.crisis=b.down=b.anti_ship=b.hold=False
        b.air_risk=b.mine_risk=b.wound=0
        b.spare_power=30
        b.naval_contact=False
        b.overseas=b.remote=b.do_expand=True
        b.response='siege'
        b.mine_hint=None
        b.airdenied=True
        b.no_site.clear()
        b.bases=[entity(201,'Base',[60,15],queue=[])]
        b.refs=[entity(202,'Refinery',[46,16],worker=203,queue=[],mine=0)]
        b.mines=[dict(mine=0,pad=[46,16],sea=False),dict(mine=1,pad=[82,20],sea=True)]
        b.live=b.bases+b.refs+[entity(203,'Hauler',[48,17],order='mine'),entity(204,'Airfield',[55,23],queue=[])]
        b.pending.clear()
        b.count.clear()
        for u in b.live:b.count[u['kind']]+=1
        b.contacts=[]
        b.army=[]
        b.ops.sites={607:('Sam',[-20,45],12.,True)}
        b.roster_seen={607:('Sam',[-20,45],12.,1.,True)}
        b.ops.anchor=[-20,45]
        b.after_contact()
        return b

    def test_followup_unaffordable_site_outlives_the_aircraft(self):
        b=self.coast_test_bot(2048)
        b.extension=(1,87.)
        old=botkit._query
        try:
            botkit._query=lambda method,q:[[82,20]]
            self.assertEqual(b.prospect(),2500)
            self.assertEqual(b.mine_hint,[82,20])
            b.plan_followup()
            self.assertNotIn('Refinery',b.s['trainable'])
            self.assertEqual(b.offsite['follow']['bill'],'Refinery')
            self.assertEqual(b.decide_build('main'),'Refinery')
            self.assertFalse(b.buy(b.live[-1],'Gunship',0))
            b.cash=2500
            b.s['trainable'].append('Refinery')
            self.assertTrue(b.buy(b.bases[0],'Refinery',0))
            self.assertEqual(b.cash,0)
            self.assertIsNone(b.offsite['follow']['bill'])
        finally:botkit._query=old

    def test_followup_no_phantom_pad_or_indefinite_hold(self):
        b=self.coast_test_bot()
        old=botkit._query
        try:
            botkit._query=lambda method,q:[]
            b.offsite['follow']['site']=1
            self.assertFalse(b.claim_pad())
            self.assertNotIn('site',b.offsite['follow'])
            b.plan_followup()
            self.assertNotEqual(b.offsite['follow']['bill'],'Refinery')
            for danger in ('crisis','guard_alarm','scare','down'):
                setattr(b,danger,True)
                b.after_contact()
                self.assertFalse(b.advance_budget())
                self.assertIsNone(b.offsite['follow']['bill'])
                setattr(b,danger,False)
            b.after_contact()
            self.assertTrue(b.advance_budget())
        finally:botkit._query=old

    def test_followup_emergency_preserves_local_defence(self):
        b=self.coast_test_bot()
        b.mine_hint=b.mines[1]['pad']
        b.plan_followup()
        b.scare=True
        b.after_contact()
        self.assertTrue(b.buy(b.live[-1],'Gunship',0))

    def test_followup_durable_flak_memory_and_confirmed_clear(self):
        b=self.coast_test_bot()
        state=b.offsite['follow']
        self.assertIn(607,state['guns'])
        self.assertGreater(b.now-b.ops.sites[607][2],240)
        b.ops.sites.clear()
        b.airdenied=False
        b.after_contact()
        self.assertFalse(state['guns'])
        self.assertFalse(state['blocked'])

    def test_followup_respects_actual_weapon_targets(self):
        b=self.coast_test_bot()
        b.roster_seen={i:(kind,[.5*i,3],b.now,1.,False) for i,kind in
                       enumerate(('Frigate','Hero','Citadel','Cutter','Skyguard','Flak','Sam'),101)}
        b.ops.sites={i:(kind,p,t,w) for i,(kind,p,t,h,w) in b.roster_seen.items()}
        b.after_contact()
        self.assertEqual(set(b.offsite['follow']['guns']),{104,105,106,107})

    def test_followup_aircraft_do_not_retrace_a_lethal_chord(self):
        b=self.coast_test_bot()
        u=entity(306,'Gunship',[-62,45],order='stop')
        zones=b.air_zones(b.offsite['follow'])
        center,radius=zones[0]
        p=b.wing_path(u,[30,45],zones)
        self.assertGreaterEqual(b.segment_gap(u['at'],p,center),radius-.01)
        # Just outside the buffer must not result in an endless stop command.
        u['at']=[center[0]+radius+.3,center[1]]
        q=b.wing_path(u,u['at'],zones)
        self.assertGreater(b.segment_gap(q,q,center),radius+2.)
        u['at']=[-17,47]
        b.army=[u]
        b.manage_wing()
        self.assertIn(u['id'],b.used)
        self.assertTrue(any(a['cmd']=='move'and u['id']in a['units']for a in b.orders))

    def test_followup_does_not_split_reinforcements(self):
        b=self.coast_test_bot()
        b.army=[entity(310+i,'Gunship',[58+i,12],order='stop')for i in range(4)]
        b.manage_wing()
        c=b.offsite['follow']
        self.assertEqual(len(c['detachment']),3)
        self.assertNotIn(c['scout'],c['detachment'])
        self.assertTrue(all(u['id']in b.used for u in b.army))
        self.assertFalse(any(a.get('target')==607 for a in b.orders))
        state=json.loads(json.dumps(State(b,'Helm').read(),allow_nan=False))
        other=Bot()
        State(other,'Helm').write(state,b.s)
        self.assertEqual(other.offsite['follow'],c)

    def test_followup_uses_current_shipyard_coast(self):
        b=self.coast_test_bot()
        log=[]
        old=botkit._query
        def inspect(method,q):
            log.append(q['near'])
            return [[86,32]]
        try:
            botkit._query=inspect
            self.assertTrue(b.find_port())
            self.assertEqual(log[0],b.bases[0]['at'])
            self.assertEqual(b.offsite['port'],[86,32])
            botkit._query=lambda method,q:[]
            self.assertFalse(b.find_port())
            self.assertGreater(b.no_site['Shipyard'],b.now)
            self.assertNotIn('port',b.offsite)
        finally:botkit._query=old

    def supply_test_bot(self):
        b=self.coast_test_bot(6144|8192|16384)
        b.s['holdings']=4
        b.s['trainable']=['Rocket','Hauler','Rifle']
        b.sold.clear()
        b.fugitives.clear()
        b.using.clear()
        b.orders=[]
        b.supply=1
        b.extension=(1,b.now-66)
        b.live+=[entity(205,'Hauler',[90,21],order='stop',anchored=True)]
        return b

    def test_followup_captured_mine_does_not_steal_a_builder(self):
        b=self.supply_test_bot()
        b.refs.append(entity(206,'Refinery',[-90,61],worker=None,mine=2,queue=[]))
        b.live.append(b.refs[-1])
        b.pending['Refinery']=1
        b.cash=90
        b.staff()
        self.assertFalse(b.orders)
        self.assertEqual(b.extension[0],1)
        b.cash=650
        b.staff()
        self.assertEqual(b.orders,[dict(cmd='train',actor=206,kind='Hauler')])
        self.assertEqual(b.extension[0],1)

    def test_followup_free_truck_does_not_reset_other_order(self):
        b=self.supply_test_bot()
        b.refs.append(entity(206,'Refinery',[-90,61],worker=None,mine=2,queue=[]))
        b.live.append(entity(207,'Hauler',[-83,65],order='stop'))
        b.pending['Refinery']=1
        b.staff()
        self.assertEqual(b.orders,[dict(cmd='mine',units=[207],mine=2)])
        self.assertEqual(b.extension[0],1)
        b.pending.clear()
        b.extension=None
        self.assertFalse(b.held_rig(b.live[-2]))

    def test_followup_alternative_pad_after_range_loss(self):
        b=self.supply_test_bot()
        b.mines.append(dict(mine=2,pad=[63,46],sea=False))
        old=botkit._query
        try:
            botkit._query=lambda m,q:[q['near']]if q['near']==[63,46]else []
            self.assertEqual(b.project_pad(b.bases[0],[82,20],1),[63,46])
            self.assertEqual(b.extension[0],2)
        finally:botkit._query=old

    def test_followup_worker_in_transit_is_not_income(self):
        b=self.supply_test_bot()
        b.income=2
        b.refs.append(entity(206,'Refinery',[-90,61],worker=205,mine=2,queue=[]))
        b.settle_workers()
        self.assertEqual((b.income,b.stream),(1,31))

    def test_followup_debt_on_empty_dock(self):
        b=self.supply_test_bot()
        v=entity(206,'Shipyard',[89,20],can_sell=True,repair=True)
        v['hp']=200
        b.damage={}
        b.live.append(v)
        b.cash=700
        b.maintenance()
        self.assertEqual(b.orders,[dict(cmd='repair',actor=206)])
        b.orders=[]
        v['repair']=False
        b.now+=2.
        b.maintenance()
        self.assertEqual(b.orders,[])

    def test_followup_last_yard_repair_priority(self):
        b=self.supply_test_bot()
        v=b.bases[0]
        v.update(can_sell=True,hp=132,keeps_in_play=True)
        b.damage={v['id']:45}
        b.s['holdings']=1
        b.down=True
        b.cash=155
        b.maintenance()
        self.assertEqual(b.orders,[dict(cmd='repair',actor=v['id'])])

    def test_followup_isolated_armor_at_working_mine(self):
        b=self.supply_test_bot()
        b.live.append(entity(209,'Barracks',[55,11],queue=[]))
        b.s['enemy']=[entity(207,'Tank',[65,28],sea=False)]
        b.sea_dominant=True
        b.response='siege'
        b.local_response()
        self.assertEqual(b.orders,[dict(cmd='train',actor=209,kind='Rocket')])
        self.assertEqual(b.cash,1330-b.ops.stats['Rocket']['cost'])
        b.orders.clear()
        b.local_response()
        self.assertEqual(b.orders,[])

    def test_followup_no_mass_infantry_from_offshore_decoy(self):
        b=self.supply_test_bot()
        b.live.append(entity(209,'Barracks',[55,11],queue=[]))
        for kind,sea in [('Tank',True),('Cruiser',True),('Lander',False)]:
            b.s['enemy']=[entity(207,kind,[65,28],sea=sea)]
            b.local_response()
            self.assertFalse(b.orders)
        b.s['enemy']=[entity(207,'Tank',[65,28],sea=False)]
        b.live+=[entity(210+i,'Rocket',[60+i,25])for i in range(2)]
        b.local_response()
        self.assertFalse(b.orders)

    def test_followup_engineer_approaching_taken_refinery(self):
        b=self.supply_test_bot()
        u=entity(207,'Refinery',[-80,16],can_sell=True,sale_value=990,mine=2,queue=[])
        b.refs.append(u)
        b.live.append(u)
        b.s['enemy']=[entity(209,'Engineer',[-76,17])]
        b.salvage_capture()
        self.assertFalse(b.orders)
        b.offsite['taken']={207:b.now-57}
        b.s['enemy'][0]['kind']='Scout'
        b.salvage_capture()
        self.assertFalse(b.orders)
        b.s['enemy'][0]['kind']='Engineer'
        b.salvage_capture()
        self.assertEqual(b.orders,[dict(cmd='sell',actor=207)])

    def test_opportunity_is_dynamic(self):
        b=self.commander()
        b.portfolio=7
        b.cash=32000
        b.remote=b.naval_contact=b.sea_dominant=b.anti_ship=False
        b.opening_plan='auto'
        self.assertEqual(b.propose(),'workshop')
        b.overseas=False
        b.fleet_risk=0
        self.assertFalse(b.maritime_window())
        b.naval_contact=True
        self.assertTrue(b.maritime_window())
        b.cash=1700
        b.naval_contact=False
        self.assertFalse(b.can_expand_industry())

    def test_counter_releases_money_for_airfield(self):
        b=self.commander()
        b.now=115.
        b.purchase='counter'
        b.budget_plan='counter'
        b.count.update(Refinery=1,Plant=1)
        b.bases=[entity(89,'Base',self.s['home'])]
        b.refs=[entity(90,'Refinery',self.s['home'],worker=220)]
        b.income=1
        b.cash=1220
        b.spare_power=34
        b.down=False
        b.scare=False
        b.s['technology']=1
        b.pending.clear()
        b.count['Rocket']=3
        b.reading['Cruiser']=1
        b.surface=b.naval_contact=True
        b.estimate['ships']=1880
        b.guard_alarm=False
        b.goal_unit,b.payment=b.purchase_goal()
        self.assertEqual((b.goal_unit,b.payment),('Mariner','Airfield'))
        self.assertTrue(b.defer_basic('Rifle'))
        self.assertTrue(b.defer_basic('Rocket'))
        b.count['Airfield']=1
        b.live.append(entity(210,'Airfield',self.s['home']))
        b.cash=2700
        self.assertEqual(b.purchase_goal(),('Mariner','Academy'))
        b.count['Academy']=1
        b.s['technology']=2
        b.s['trainable'].append('Mariner')
        self.assertEqual(b.purchase_goal(),('Mariner','Mariner'))
        b.reading.clear()
        b.surface=b.naval_contact=False
        b.estimate['ships']=0
        self.assertNotEqual(b.desired_counter(),'Mariner')

    def test_cover_after_a_scout_leaves(self):
        b=self.commander()
        mine=b.mines[0]
        p=mine['load']
        b.now=45.
        b.sentry=2
        b.refs=[entity(100,'Refinery',mine['pad'],mine=0,worker=101)]
        truck=entity(101,'Hauler',p,mine=0)
        b.live=b.refs+[truck]
        b.s=Guard(b.s,enemy=[entity(102,'Scout',[p[0]+8,p[1]])])
        b.read_outpost()
        self.assertEqual(b.post_contact,102)
        b.now=46.
        truck['hp']-=60
        b.s=Guard(b.s,enemy=[])
        b.read_outpost()
        self.assertIsNotNone(b.post_at)
        self.assertIsNone(b.post_contact)
        b.now=59.
        b.read_outpost()
        rocket=entity(103,'Rocket',[p[0]+6,p[1]+4],order='stop',travel_speed=4.)
        decoy=entity(104,'Scout',p,order='stop',travel_speed=10.)
        b.used=set()
        b.orders=[]
        b.hold_outpost([rocket,decoy])
        self.assertEqual(b.used,{103})
        self.assertFalse(any(v['cmd']=='attack'for v in b.orders))
        b.now=67.
        b.read_outpost()
        self.assertIsNone(b.post_at)
        b.s=Guard(b.s,enemy=[entity(105,'Tank',[p[0]+8,p[1]])])
        b.sentry=3
        b.bases=b.refs
        b.count['Turret']=0
        b.read_outpost()
        self.assertTrue(b.post_power)
        b.now=69.
        b.s=Guard(b.s,enemy=[])
        b.live.append(entity(106,'Turret',[p[0]+4,p[1]]))
        b.read_outpost()
        self.assertIsNone(b.post_at)

    def test_line_change_does_not_empty_last_defence(self):
        b=self.commander()
        b.now=120.
        b.bases=[entity(110,'Base',self.s['home'])]
        b.refs=[entity(111,'Refinery',self.s['home'],worker=112)]
        b.pending.clear()
        b.income=1
        b.stream=25
        b.cash=530
        b.spare_power=30
        b.extension=None
        b.down=b.scare=b.guard_alarm=b.hold=b.overseas=b.stranded=False
        b.s['technology']=1
        b.count.update(Refinery=1,Plant=1,Airfield=0,Factory=0,Rifle=3,Rocket=3)
        b.foot_paid=1440
        b.line_paid=890
        b.mobile_value=920
        self.assertTrue(b.shift_signal())
        b.shift_plan='air'
        self.assertEqual(b.shift_invoice(),('Gunship','Airfield',1200))
        b.shift_producer='Airfield'
        b.shift_cost=1200
        self.assertFalse(b.buy(entity(155,'Barracks',self.s['home']),'Rifle'))
        b.count['Airfield']=1
        self.assertEqual(b.shift_invoice(),('Gunship','Gunship',1050))
        b.count['Airfield']=0
        b.scare=True
        b.cover=[]
        self.assertFalse(b.shift_signal())
        b.scare=False
        b.down=True
        self.assertFalse(b.shift_signal())

    def test_lost_intel_return_to_edge_of_sight_and_release(self):
        import recon
        b=self.commander()
        b.rescout=2
        b.now=90.
        b.estimate.update(stale=50,bank=2600,mobile=0)
        b.scare=b.guard_alarm=False
        b.ops.visited=True
        b.dangerous=[]
        b.routes={}
        b.used=set()
        b.orders=[]
        goal=self.s['enemy_home']
        b.ops.sites={800:('Factory',goal,37.,False)}
        car=entity(780,'Scout',[goal[0]*.55,goal[1]],travel_speed=10.,order='stop')
        b.count['Scout']=1
        b.mines=[]
        self.assertTrue(recon.blind(b))
        b.estimate['stale']=38
        self.assertFalse(recon.blind(b))
        b.estimate.update(stale=60,bank=900)
        self.assertFalse(recon.blind(b))
        b.estimate['bank']=1900
        b.rescout=1
        recon.investigate(b,[car])
        self.assertIsNone(b.verify_trip)
        b.now+=5
        b.rescout=2
        recon.investigate(b,[dict(car,queued_orders=1)])
        self.assertIsNone(b.verify_trip)
        b.now+=5
        recon.investigate(b,[car])
        self.assertIsNotNone(b.verify_trip)
        self.assertEqual(b.orders[0]['units'],[780])
        from math import dist
        distance=dist(b.orders[0]['at'],goal)
        self.assertGreater(distance,8)
        self.assertLess(distance,b.ops.stats['Scout']['sight'])
        b.used.clear()
        b.estimate['stale']=0
        b.now+=1
        recon.investigate(b,[car])
        self.assertIsNone(b.verify_trip)
        self.assertNotIn(780,b.used)
        self.assertNotIn(780,b.routes)

    def convoy(self):
        b=self.commander()
        b.transition='relay'
        b.now=104.
        b.bases=[]
        b.refs=[entity(111,'Refinery',self.s['home'],worker=112)]
        b.pending.clear()
        b.any_yard=b.income=1
        b.stream=25
        b.cash=630
        b.spare_power=27
        b.extension=None
        b.down=b.scare=b.guard_alarm=b.hold=b.overseas=b.stranded=False
        b.s['technology']=1
        b.count.update(Refinery=1,Plant=1,Airfield=0,Factory=0,Rifle=3,Rocket=3)
        b.foot_paid=1720
        b.mobile_value=1340
        b.air_risk=b.mine_risk=b.aa_value=0.
        b.airdenied=False
        b.route_order=dict(mode='gate',at=41.,until=162.,course=[self.s['enemy_home']],cool=-10.)
        return b

    def test_budget_survives_packing_but_cannot_train_at_sea(self):
        b=self.convoy()
        self.assertTrue(b.moving_line())
        b.review_investment()
        self.assertEqual(b.shift_cost,1200)
        self.assertEqual(b.shift_producer,'Airfield')
        self.assertIsNone(b.payment)
        self.assertIsNone(b.priority_build('main'))
        before=list(b.orders)
        self.assertFalse(b.buy(entity(155,'Barracks',self.s['home']),'Rifle'))
        self.assertEqual(before,b.orders)
        b.bases=[entity(110,'Base',self.s['home'])]
        b.route_order=None
        b.now+=18
        b.cash=1360
        b.review_investment()
        self.assertEqual((b.payment,b.goal_unit),('Airfield','Gunship'))
        b.income=0
        b.review_investment()
        self.assertIsNone(b.shift_plan)
        self.assertEqual(b.shift_cost,0)

    def test_dont_cancel_crush_or_land_inside_an_ambush(self):
        b=self.convoy()
        rig=entity(210,'MCV',self.s['home'])
        goal=self.s['enemy_home']
        trip=b.route_order
        b.guard_alarm=True
        self.assertTrue(b.shore_stop(rig,trip,goal))
        self.assertFalse(b.shore_stop(rig,dict(trip,cool=b.now-4),goal))
        self.assertFalse(b.shore_stop(rig,dict(trip,mode='extend'),goal))
        self.assertFalse(b.shore_stop(rig,trip,rig['at']))
        b.s=Guard(b.s,enemy=[entity(222,'Hauler',rig['at'])])
        self.assertFalse(b.shore_stop(rig,trip,goal))
        b.s=Guard(b.s,enemy=[])
        b.any_yard=2
        self.assertFalse(b.shore_stop(rig,trip,goal))
        self.assertFalse(b.moving_line())
        b.any_yard=1
        b.scare=True
        b.cover=[]
        self.assertFalse(b.moving_line())
        b.scare=False
        b.extension=(11,b.now)
        self.assertFalse(b.moving_line())

    def test_decoy_or_real_navy(self):
        b=self.commander()
        p=self.s['enemy_home']
        self.contacts(b,81,[entity(120,'Shipyard',p)])
        self.assertFalse(b.confirmed_navy)
        self.assertFalse(b.attack_fleet())
        self.contacts(b,83,[entity(121,'Frigate',p)])
        self.assertTrue(b.confirmed_navy)
        self.assertEqual(b.aa_value,0)
        self.contacts(b,86,[entity(122,'Cutter',p)])
        self.assertGreater(b.aa_value,0)
        self.contacts(b,250,[])
        self.assertFalse(b.attack_fleet())

    def test_outpost_is_not_confirmation_of_economy(self):
        import recon
        b=self.commander()
        p=self.s['enemy_home']
        self.contacts(b,80,[entity(123,'Turret',p)])
        recon.verify_presence(b)
        self.assertTrue(b.locating)
        fresh=next(m for m in b.mines if m['mine'] not in b.surveyed)
        self.assertGreater(recon.search_score(b,fresh),0)
        b.surveyed[fresh['mine']]=80
        self.assertLess(recon.search_score(b,fresh),0)
        self.contacts(b,91,[entity(124,'Refinery',p)])
        recon.verify_presence(b)
        self.assertFalse(b.locating)
        self.assertEqual(b.last_fix,91)
        self.assertEqual(recon.search_score(b,fresh),0)

    def test_close_armor_can_interrupt_saving(self):
        b=self.commander()
        b.purchase='counter'
        b.income=1
        b.cash=720
        b.payment='Airfield'
        b.count['Rocket']=2
        b.count['Rifle']=5
        b.down=False
        b.scare=True
        tank=entity(311,'Tank',self.s['home'])
        b.hotspots=[(tank,b.live[0],7)]
        self.assertFalse(b.defer_basic('Rocket'))
        b.hotspots=[(entity(312,'Gunship',self.s['home']),b.live[0],7)]
        self.assertTrue(b.defer_basic('Rocket'))

    def test_policy(self):
        m=helm_net.read_model('shipped')
        self.assertEqual(len(m['w']),40)
        self.assertEqual(len(m['actions']),120)
        self.assertEqual(len(m['features']),84)
        self.assertGreater(len(set(m['v'][0])),1)
        b=self.commander()
        self.assertEqual(b.reasons[0][1],'decision')
        self.assertEqual(b.estimate['bank'],19350)
        self.assertEqual(b.estimate['spent'],0)
        self.assertLessEqual(len(helm_net.encode(b)),84)
    def test_economy(self):
        b=self.commander()
        base=self.s['enemy_home']
        m=entity(110,'MCV',base,keeps_in_play=True)
        yard=entity(110,'Base',base,keeps_in_play=True)
        self.contacts(b,5,[m])
        self.contacts(b,6,[yard])
        self.contacts(b,7,[m])
        self.assertEqual(b.estimate['spent'],0)
        self.contacts(b,8,[m,entity(111,'Base',base,keeps_in_play=True)])
        self.assertEqual(b.estimate['spent'],b.ops.enemies['MCV']['cost'])
        refinery=entity(113,'Refinery',base,keeps_in_play=True)
        self.contacts(b,9,[refinery,entity(116,'Hauler',base)])
        self.assertEqual(b.estimate['spent'],2850+2500)
        self.contacts(b,9.5,[refinery,entity(116,'Hauler',base)])
        self.assertEqual(b.estimate['spent'],5350)
    def test_civic_intel(self):
        b=self.commander()
        p=self.s['enemy_home']
        house=entity(501,'House',p)
        hospital=entity(502,'Station',p,service='hospital')
        workshop=entity(503,'Station',p,service='workshop')
        post=entity(504,'Station',p,service='supply',first_claim_available=False)
        self.contacts(b,2,[house,hospital,workshop])
        self.assertTrue(b.enemy_static)
        self.assertEqual(b.estimate['stream'],0)
        self.assertEqual(b.estimate['earned'],0)
        self.contacts(b,3,[house,post])
        self.assertEqual(b.estimate['stream'],6)
        self.assertEqual(b.estimate['earned'],506)
        self.contacts(b,4,[],[house,post])
        self.assertFalse(b.enemy_static)
        self.assertEqual(b.estimate['stream'],0)
        self.contacts(b,5,[post])
        self.assertEqual(b.estimate['earned'],512)
        self.assertNotIn('House',botkit.roster(self.s['enemy_faction']))
    def test_ferry(self):
        b=self.commander()
        p=self.s['home']
        b.core=[entity(88,'Refinery',p,ready_marker=True)]
        b.overseas=False
        b.naval_contact=False
        for frame,d in enumerate((26,21,16,11)):
            hull=entity(510,'Lander',(p[0],p[1]+d),sea=True)
            self.contacts(b,10+frame,[hull])
            b.contacts=[hull]
            b.observe_sea()
            self.assertLess(b.hazard,.9)
            self.assertFalse(b.anti_ship)
        squad=[entity(521,'Engineer',p),entity(522,'Tank',p)]
        self.contacts(b,14,[hull]+squad)
        b.contacts=[hull]+squad
        b.observe_sea()
        self.assertEqual(b.hazard,1.)
        self.assertEqual(b.beach_body['kind'],'Engineer')
        self.assertTrue(any(q[1]=='beach-contact' for q in b.boat_events))
    def test_ore_pocket_has_two_exits_to_close(self):
        from minescreen import proposal,enclosure,tile
        grid=botkit.data('strait-grid')
        m=self.s['mines'][0]
        self.assertFalse(enclosure(grid,m,set()))
        # Legal development test pattern. Rocks close two outer sites.
        open_sites={(-177,-2),(-177,-4),(-177,-6),(-183,-6)}
        probe=lambda p:[p] if tile(p) in open_sites else []
        rails=proposal(grid,m,set(),probe,[-190,-6])
        self.assertEqual(rails[0],[[-183,-6]])
        self.assertEqual({tile(p)for r in rails for p in r},open_sites)
        area=enclosure(grid,m,open_sites)
        for p in (m['load'],m['unload']):
            self.assertIn(tile(p),area)
        self.assertNotIn((-175,-6),area)
        remaining=open_sites-{(-183,-6)}
        self.assertFalse(enclosure(grid,m,remaining))
        self.assertEqual(proposal(grid,m,remaining,probe),[[[-183,-6]]])
        self.assertEqual(proposal(grid,m,remaining,lambda p:[]),[])
        self.assertEqual(proposal(grid,dict(m,sea=True),set(),probe),[])
        self.assertFalse(enclosure(grid,m,{tile(m['unload'])}|open_sites))
    def test_ore_wall_evade_and_retreat(self):
        b=self.commander()
        b.fencing=2
        m=self.s['mines'][0]
        miner=entity(500,'Hauler',m['load'],mine=0)
        refinery=entity(501,'Refinery',m['pad'],mine=0,worker=500)
        rig=entity(502,'MCV',[-175,-6],order='crush',target=500,crush=3)
        walls=[entity(520+i,'Wall',p) for i,p in enumerate(
              ((-177,-6),(-177,-4),(-177,-2),(-183,-6)))]
        s=Guard(self.s,seconds=40,own=[refinery,miner]+walls,enemy=[rig])
        self.assertEqual(b.evade_workers(s),[])
        self.assertFalse(b.ore_secure(s,miner,[dict(rig,at=m['unload'])]))
        walls[-1]['ready']=False
        self.assertEqual(b.evade_workers(s)[0]['cmd'],'move')
        walls[-1]['ready']=True
        self.assertEqual(b.evade_workers(s),[])
        self.assertFalse(b.fugitives)
        b.s=Guard(self.s,own=[rig],enemy=[refinery,miner]+walls)
        b.contacts=[miner]
        self.assertIsNone(b.intercept_prize(rig,{},True))
        shot=dict(cmd='attack',target=500,units=[101])
        ram=dict(cmd='crush',target=500,units=[502])
        self.assertEqual(b.avoid_impossible_ram(b.s,[ram,shot]),[dict(cmd='stop',units=[502]),shot])
        b.s['enemy'].pop()
        self.assertEqual(b.intercept_prize(rig,{},True),miner)
        self.assertEqual(b.avoid_impossible_ram(b.s,[ram]),[ram])
    def test_wall_orders_keep_the_miner_working(self):
        # Run the real desktop controller without intervention on the first
        # large-map mine. The seed and model are fixed only for this scenario.
        s=self.env.reset(map='strait',faction='seawall',opponent='external',
                         limit_seconds=90,starting_cash=4000,record=False)
        b=Bot(model='off',fencing=2,roaming='stay')
        panels=0
        for i in range(84):
            orders=b.act(Guard(s))
            panels+=sum(a['cmd']=='wall'for a in orders)
            s,_,term,trunc,info=self.env.step(orders,ticks=10,enemy_actions=[])
            self.assertFalse(term or trunc)
            self.assertTrue(all(v['ok'] for v in s['results']),s['results'])
        self.assertEqual(panels,2)
        self.assertIn(0,b.secured)
        self.assertEqual(sum(v['kind']=='Wall'for v in s['own']),4)
        self.assertGreaterEqual(s['economy']['earned'],500)
    def test_rapid_skills_use_current_range_and_status(self):
        b=Bot()
        s=Guard(self.s,own=[entity(88,'Scout',[0,0]),entity(89,'Rocket',[1,1],emp=2)])
        flare=dict(cmd='use',actor=88,at=[36,0])
        other=dict(cmd='move',units=[88],at=[12,3])
        orders=b.ready_abilities(s,[dict(cmd='use',actor=89),flare,other,flare])
        self.assertEqual(len(orders),2)
        self.assertEqual(orders[0]['at'],[34.8,0.])
        self.assertEqual(orders[1],other)
        self.assertEqual(flare['at'],[36,0])
        self.assertEqual(b.ready_abilities(s,[dict(flare,at=[60,0])]),[])

    def test_visible_trajectory_and_truncated_tracks(self):
        import evasion
        q={'kind':'arc','samples':[[5.524,38.756,4.188],[6.146,38.743,3.735],[6.768,38.730,3.214]]}
        hit,t,r,k=evasion.project(q)
        self.assertAlmostEqual(hit[0],-6,delta=.35)
        self.assertAlmostEqual(hit[1],39,delta=.04)
        self.assertAlmostEqual(t,.9,delta=.04)
        self.assertIsNone(evasion.project(dict(q,samples=q['samples'][:2])))
        self.assertIsNone(evasion.project(dict(q,kind='homing')))
        self.assertEqual(evasion.dangers(dict(trails=[],protocol_fields=[])),[])
        self.assertEqual(evasion.dangers(dict(protocol_fields=[dict(radius=4,impacts=[
            dict(at=[0,2],delay=1.2),dict(at=[4,2],delay=0)])])),[([0,2],1.2,4,'run')])

    def test_evasion_modes_follow_the_economy_or_the_experiment(self):
        b=Bot()
        import helm_profile
        self.assertEqual(b.fire_mode({'blitz':True}),helm_profile.BLITZ_EVASION)
        self.assertEqual(b.fire_mode({'blitz':False}),helm_profile.STANDARD.get('evasion',3))
        for forced in [0,1,2,3,7,27,31]:
            v=Bot(evasion=forced)
            self.assertEqual(v.fire_mode({'blitz':True}),forced)
            self.assertEqual(v.fire_mode({}),forced)

    def test_spread_on_visible_arc_without_gunner(self):
        b=self.commander()
        b.evasion=11
        group=[entity(315+i,'Rocket',[-15,38+i],travel_speed=5.1,order='advance',dest=[24,39],
                      moving=False) for i in range(3)]
        s=Guard(self.s,seconds=57.,own=group,enemy=[],trails=[])
        self.assertEqual(b.evade_fire(s,[],b.ops),[])
        self.assertFalse(b.warnings)
        s['trails']=[dict(kind='arc',samples=[[5.524,38.756,4.188],[6.146,38.743,3.735],[6.768,38.730,3.214]])]
        orders=b.evade_fire(s,[],b.ops)
        self.assertEqual([v['cmd']for v in orders],['move','advance'])
        self.assertTrue(orders[-1]['queue'])
        self.assertIn(orders[0]['units'][0],(315,317))
        self.assertEqual((b.evaded,b.spread_count),(0,1))
        self.assertEqual(b.evade_fire(Guard(s,seconds=57.1,trails=[]),[],b.ops),[])
        self.assertEqual(b.evade_fire(Guard(s,seconds=64.,trails=[]),[],b.ops),[])
        self.assertFalse(b.warnings)
        self.assertEqual(s['enemy'],[])

    def test_long_arc_alert_keeps_the_normal_dodge(self):
        import evasion
        b=Bot(evasion=27)
        small=dict(kind='arc',samples=[[5.524,38.756,4.188],[6.146,38.743,3.735],[6.768,38.730,3.214]])
        large=dict(kind='arc',samples=[[5.524,38.756,4.188],[6.146,38.743,3.735],[6.768,38.730,3.246]])
        obs=Guard(self.s,seconds=48.,enemy=[],trails=[small])
        b.recheck_bearing(obs)
        self.assertFalse(b.warnings)
        self.assertEqual(len(evasion.dangers(obs)),1)
        b.recheck_bearing(Guard(obs,trails=[large]))
        self.assertEqual(len(b.warnings),1)
        self.assertGreater(b.warnings[0][2],4)
        b.recheck_bearing(Guard(obs,seconds=57.,trails=[]))
        self.assertFalse(b.warnings)

    def test_evade_only_affected_units_and_resume(self):
        b=self.commander()
        b.evasion=1
        centre=[-6,39]
        u=entity(305,'Rocket',centre,travel_speed=5.1,order='advance',dest=[24,39],moving=False)
        safe=dict(u,id=306,at=[-29,39])
        attack=entity(412,'Tank',[6,39])
        s=Guard(self.s,seconds=124,own=[u,safe],enemy=[attack],trails=[
            dict(kind='arc',samples=[[5.524,38.756,4.188],[6.146,38.743,3.735],[6.768,38.730,3.214]])])
        act=dict(cmd='attack',target=412,units=[305,306])
        orders=b.evade_fire(s,[act],b.ops)
        self.assertEqual([v['cmd'] for v in orders],['move','attack','attack'])
        self.assertEqual(orders[0]['units'],[305])
        self.assertEqual(orders[1],dict(act,units=[305],queue=True))
        self.assertEqual(orders[2],dict(act,units=[306]))
        step=orders[0]['at']
        self.assertGreater(sum((p-q)**2 for p,q in zip(centre,step)),10)
        for changed in (dict(order='garrison'),dict(order='crush'),dict(order='board'),
                        dict(emp=1),dict(aboard=2),dict(queued_orders=3),dict(rooted=2),dict(order='rush'),
                        dict(kind='Hauler'),dict(kind='Gunship'),dict(kind='Engineer'),dict(kind='MCV')):
            b.flank_locks={}
            s['own']=[dict(u,**changed)]
            self.assertEqual(b.evade_fire(s,[],b.ops),[],changed)
        s['own']=[dict(u,order='move',dest=[-16,39],moving=True)]
        self.assertEqual(b.evade_fire(s,[],b.ops),[])
        s['own']=[u]
        s['trails']=[]
        self.assertEqual(b.evade_fire(s,[act],b.ops),[act])

    def test_evade_checks_new_orders_without_leaving_a_safe_column(self):
        b=self.commander()
        b.evasion=7
        u=entity(305,'Rocket',[-10.9,39],travel_speed=5.1,order='hold')
        tr=dict(kind='arc',samples=[[5.524,38.756,4.188],[6.146,38.743,3.735],[6.768,38.730,3.214]])
        s=Guard(self.s,seconds=124,own=[u],enemy=[],trails=[tr])
        safe=dict(cmd='move',units=[305],at=[-33,39])
        self.assertEqual(b.evade_fire(s,[safe],b.ops),[safe])
        march=dict(cmd='advance',units=[305],at=[22,39])
        answer=b.evade_fire(s,[march],b.ops)
        self.assertEqual([a['cmd']for a in answer],['move','advance'])
        self.assertEqual(answer[-1],dict(march,queue=True))
        self.assertNotEqual(answer[0]['at'],march['at'])

    def test_evade_live_mortar_does_not_reveal_a_hidden_gunner(self):
        import evasion
        s=self.env.reset(map='strait',blitz=True,faction='seawall',enemy_faction='gale',
                         opponent='external',limit_seconds=80,record=False)
        red=self.env.observe(1)
        soldiers=[v['id'] for v in s['own'] if v['kind'] in ('Rocket','Warden')]
        guns=[v['id']for v in red['own'] if v['kind']=='Mortar']
        ctrl=evasion.FireControl(evasion=1)
        from operations import Operations
        ops=Operations()
        ops.prepare(s)
        left=[dict(cmd='move',units=soldiers,at=[-6,39])]
        right=[dict(cmd='move',units=guns,at=[30,39])]
        for i in range(3):
            s,*_=self.env.step(left,ticks=200,enemy_actions=right)
            left=[];right=[]
        s,*_=self.env.step([dict(cmd='hold',units=soldiers)],ticks=60,
                           enemy_actions=[dict(cmd='ground',units=guns,at=[-6,39])])
        self.assertIn('trails',s)
        first=None
        while s['seconds']<38:
            for trail in s['trails']:
                self.assertEqual(set(trail),{'kind','samples'})
                self.assertIn(len(trail['samples']),(1,2,3))
                if first is None:
                    first=s['seconds']
                    self.assertNotIn('Mortar',[u['kind']for u in s['enemy']])
            orders=ctrl.evade_fire(Guard(s),[],ops)
            s,*_=self.env.step(orders,ticks=2,enemy_actions=[])
            self.assertTrue(all(v['ok'] for v in s['results']))
        self.assertIsNotNone(first)
        self.assertGreater(ctrl.evaded,0)
        self.assertEqual(sum(v['id'] in soldiers and v['hp']==v['max_hp'] for v in s['own']),len(soldiers))

    def test_ground_fire_moves_inside_maximum_range(self):
        s=self.env.reset(map='strait',blitz=True,faction='seawall',enemy_faction='gale',
                         opponent='external',limit_seconds=80,record=False)
        red=self.env.observe(1)
        gun=next(v['id'] for v in red['own'] if v['kind']=='Gun')
        orders=[dict(cmd='move',units=[gun],at=[30,39])]
        for i in range(3):
            self.env.step([],ticks=200,enemy_actions=orders)
            orders=[]
        self.env.step([],ticks=100,enemy_actions=[dict(cmd='ground',units=[gun],at=[-6,39])])
        u=next(v for v in self.env.observe(1)['own'] if v['id']==gun)
        self.assertEqual(u['order'],'ground')
        self.assertIn('fired_ago',u)

    def test_land_only_crush(self):
        b=self.commander()
        rig=next(u for u in self.s['own'] if u['kind']=='MCV')
        x,z=rig['at']
        def test(k,wet=False):
            e=entity(111,k,[x+6,z],sea=wet)
            b.s=Guard(self.s,enemy=[e])
            b.contacts=[e]
            return b.intercept_prize(rig,{},True)
        self.assertEqual(test('Hauler')['id'],111)
        self.assertIsNone(test('Hauler',True))
        self.assertEqual(test('Tank')['kind'],'Tank')
        self.assertIsNone(test('Hero'))
        self.assertIsNone(test('MCV'))
        test('Rocket')
        self.assertIsNone(b.intercept_prize(dict(rig,sea=True),{}))
        self.assertIsNone(b.intercept_prize(dict(rig,emp=True),{}))
        b.s=Guard(self.s,enemy=[],own=list(self.s['own'])+b.contacts)
        self.assertIsNone(b.intercept_prize(rig,{}))

    def test_ship_cannot_advance_on_rocks(self):
        import littoral
        b=self.commander()
        p=[5.295,-24.836]
        self.assertFalse(b.ops.on_land(p))
        self.assertFalse(littoral.sea_tile(b.ops.ground,p))
        b.ops.sites={321:('Refinery',p,0,False)}
        b.ops.anchor=p
        b.orders=[]
        u=entity(173,'Cruiser',[-193.051,-17.962],order='stop')
        b.ship_task(u)
        self.assertEqual(len(b.orders),1)
        q=b.orders[0]
        self.assertEqual(q['cmd'],'advance')
        self.assertTrue(littoral.sea_tile(b.ops.ground,q['at']))
        self.assertFalse(littoral.sea_tile(b.ops.ground,[-999,-999]))

    def test_scout_does_not_attack_air(self):
        b=self.commander()
        b.orders=[]
        b.grouped.clear()
        car=next(v for v in self.s['own'] if v['kind']=='Scout')
        b.attack(car,entity(311,'Gunship',car['at'],layer=2))
        self.assertNotIn(('attack',311),b.grouped)

    def test_yard_retreat_and_redeploy(self):
        b=Bot(roaming='gate',stop_after=1)
        b.act(Guard(self.s))
        self.assertEqual(b.route_order['mode'],'gate')
        u=next(v for v in self.s['own'] if v['kind']=='MCV')
        weak=dict(u,hp=int(.27*u['max_hp']))
        b.contacts=[]
        b.orders=[]
        b.advance_trip(weak,b.route_order)
        self.assertTrue(b.route_order['dock'])
        self.assertTrue(any(x[1]=='fallback' for x in b.motion_history))
        self.assertFalse(any(q.get('cmd')=='crush' for q in b.orders))

    def test_power_window_requires_fire_and_demand(self):
        import gridstrike
        b=self.commander()
        b.now=122
        plant=entity(82,'Plant',[9,0])
        yard=entity(83,'Base',[12,5])
        shed=entity(84,'Barracks',[7,5])
        army=[entity(200+i,'Siege',[0,i]) for i in range(3)]
        def plan(targets,mem=(),policy=2):
            b.s=Guard(self.s,enemy=targets,last_seen_buildings=list(mem))
            return gridstrike.opportunity(b,policy)
        b.live=army
        self.assertIsNone(plan([plant,yard,shed],policy=1))
        rig=dict(yard,kind='MCV')
        self.assertIsNone(plan([plant,rig]))
        known=[plant,rig,shed]
        focus=plan(known)
        self.assertEqual(focus[0],82)
        self.assertEqual(focus[4],1)
        b.grid_policy=2
        b.grid_focus=focus
        self.assertGreater(gridstrike.bonus(b,army[0],plant),0)
        self.assertEqual(gridstrike.bonus(b,dict(army[0],at=[-30,0]),plant),0)
        self.assertEqual(gridstrike.bonus(b,dict(army[0],kind='Bombard',at=[7,0]),plant),0)
        self.assertEqual(gridstrike.bonus(b,army[0],shed),0)
        self.assertIsNone(plan([*known,entity(85,'Plant',[14,0])]))
        self.assertIsNone(plan(known,[dict(kind='Plant',seen_tick=2320,at=[14,0])]))
        self.assertIsNone(plan([dict(plant,in_vision=False),rig,shed]))
        self.assertIsNone(plan([plant,rig,dict(shed,ready=False)]))
        b.live=[entity(600,'Scout',[0,0])]
        self.assertIsNone(plan(known))
        b.live=[dict(u,emp=3.)for u in army]
        self.assertIsNone(plan(known))
        b.live=[dict(u,at=[-70,0]) for u in army]
        self.assertIsNone(plan(known))

    def test_intercept_preserves_group_order_and_deduplicates(self):
        b=self.commander()
        original=[dict(cmd='attack',target=198,units=[209,218,209,218]),
                  dict(cmd='move',units=[218,211],at=[4,5],queue=True)]
        issued=b.ready_abilities(self.s,original)
        self.assertEqual(issued[0]['units'],[209,218])
        self.assertEqual(issued[1],original[1])
        self.assertEqual(original[0]['units'],[209,218,209,218])

    def test_landing_screen_targets_reachable_threats(self):
        b=self.commander()
        b.safety=39
        b.any_yard=1
        b.now=42
        b.last_route=40
        b.s=Guard(self.s,enemy=[entity(600,'Rocket',[9,1]),entity(601,'Bomber',[12,0]),
                                 entity(602,'Rocket',[44,0]),entity(603,'Scout',[4,2],emp=1)])
        base=entity(203,'Base',[0,0])
        self.assertEqual([p for _,p in b.landing_screen(base,'Turret')],[[9,1]])
        self.assertEqual([p for _,p in b.landing_screen(base,'Sam')],[[12,0]])
        self.assertFalse(b.landing_screen(base,'Factory'))
        b.any_yard=2
        self.assertFalse(b.landing_screen(base,'Turret'))

    def test_grid_protocol_uncertainty_and_honest_fog(self):
        import gridstrike
        b=self.commander()
        b.now=70
        b.live=[entity(50+i,'Siege',[0,i]) for i in range(3)]
        buildings=[entity(81,'Plant',[9,0]),entity(82,'Plant',[9,5]),
                   entity(83,'MCV',[4,5]),entity(84,'Citadel',[12,5]),
                   entity(85,'Airfield',[15,5])]
        b.s=Guard(self.s,enemy_faction="seawall",enemy=buildings,last_seen_buildings=[])
        self.assertIsNotNone(gridstrike.opportunity(b,1)) # 51 > 40
        self.assertIsNone(gridstrike.opportunity(b,2))    # 51 < 55
        b.s=Guard(self.s,enemy_faction="seawall",enemy=buildings+[entity(86,'Factory',[12,9])],last_seen_buildings=[])
        self.assertIsNotNone(gridstrike.opportunity(b,2))
        # No private generation is passed when the second Plant is unseen.
        b.s=Guard(self.s,enemy=[buildings[k] for k in (0,2,4)],last_seen_buildings=[])
        self.assertIsNotNone(gridstrike.opportunity(b,2))
        b.s=Guard(self.s,enemy=[buildings[k] for k in (0,1,2,4)],last_seen_buildings=[])
        self.assertIsNone(gridstrike.opportunity(b,2))

    def test_survey_runs_inside_live_combat(self):
        from unittest.mock import patch
        import recon
        b=Bot(rescout=2)
        with patch.object(recon,'investigate',wraps=recon.investigate) as check:
            b.act(Guard(self.s))
            self.assertTrue(check.called)
            self.assertEqual(check.call_args.args[0],b)

    def test_paid_airfield_and_protocol_are_not_spare_power(self):
        from collections import Counter
        b=self.commander()
        b.sale_policy=1
        plant=entity(900,'Plant',[12,0],queue=[],can_sell=True,sale_value=220)
        b.own=b.live=[plant]
        b.s=Guard(self.s,holdings=5,protocols={'learned':[]})
        b.wealth=dict(power=58,used=13)
        b.pending=Counter()
        self.assertTrue(b.sellable(plant))
        b.pending.update(['Airfield'])
        self.assertFalse(b.sellable(plant))
        b.pending.clear()
        b.own+=[dict(entity(901,'Airfield',[8,6]),ready=False)]
        self.assertFalse(b.sellable(plant))
        b.wealth.update(power=73)
        b.s['protocols']['learned']=['grid']
        self.assertFalse(b.sellable(plant))
        b.wealth.update(power=128)
        self.assertTrue(b.sellable(plant))

    def test_sale_pays_for_its_order_in_same_batch(self):
        from collections import Counter
        s=self.env.reset(map='strait',faction='seawall',opponent='external',
                         limit_seconds=222,starting_cash=4000,record=False)
        def step(orders,n):
            nonlocal s
            s,*_=self.env.step(orders,ticks=n,enemy_actions=[])
            self.assertTrue(all(v['ok'] for v in s['results']),s['results'])
        rig=next(u['id'] for u in s['own'] if u['kind']=='MCV')
        step([dict(cmd='use',actor=rig)],80)
        for k in ['Barracks','Turret']+['Plant']*6:
            step([dict(cmd='train',actor=rig,kind=k)],145)
            pt=self.env.sites(k,s['home'],limit=1,radius=33)[0]
            step([dict(cmd='place',actor=rig,kind=k,at=pt)],45)
        self.assertNotIn('Engineer',s['trainable'])
        self.assertEqual(s['economy']['cash'],330)
        b=Bot(sale_policy=2)
        b.act(Guard(s))
        b.own=b.live=list(s['own'])
        b.s=Guard(s)
        b.now=s['seconds']
        b.wealth=s['economy']
        b.cash=s['economy']['cash']
        b.pending=Counter()
        b.count=Counter(u['kind'] for u in b.own)
        b.packing=set()
        b.sold=set()
        b.any_yard=1
        b.refitted=False
        b.down=b.scare=False
        b.stream=0
        b.orders=[]
        self.assertTrue(b.salvage())
        self.assertEqual([o['cmd']for o in b.orders],['sell','train'])
        self.assertEqual(b.orders[1]['kind'],'Engineer')
        self.assertNotEqual(b.orders[0]['actor'],b.orders[1]['actor'])
        step(b.orders,150)
        self.assertTrue(any(u['kind']=='Engineer' for u in s['own']))
        self.assertEqual(s['economy']['cash'],b.cash)

    def test_counter_sale_requires_a_finished_academy(self):
        from collections import Counter
        b=self.commander()
        apron=entity(471,'Airfield',[8,20],queue=[],occupied_slots=0)
        lab=entity(472,'Academy',[8,22])
        b.sold=set()
        b.count=Counter(Airfield=1,Academy=1)
        b.wealth={'pop':12,'reserved':1}
        b.live=[apron]
        self.assertIsNone(b.target_producer('Mariner'))
        b.live.append(dict(lab,ready=False))
        self.assertIsNone(b.target_producer('Mariner'))
        b.live[-1]=lab
        b.sold.add(472)
        self.assertIsNone(b.target_producer('Mariner'))
        b.sold.clear()
        self.assertEqual(b.target_producer('Mariner')['id'],471)
        apron['occupied_slots']=5
        self.assertIsNone(b.target_producer('Mariner'))

    def investment_fixture(self,choice='wing'):
        from collections import Counter
        b=self.commander()
        b.bases=[entity(571,'Base',[20,-4])]
        b.now=90
        b.spare_power=125
        b.cash=960
        b.stream=25
        b.foot_paid=b.mobile_value=1080
        b.income=b.any_yard=1
        b.count=Counter(dict(Base=1,Refinery=1,Rifle=3,Rocket=2))
        b.pending=Counter()
        b.local_force=b.air_risk=b.wound=0
        b.guard_alarm=b.down=b.scare=b.anti_ship=b.airdenied=False
        b.route_order=b.payment=b.goal_unit=None
        b.investment_mode=choice
        b.invested=False
        b.commitment=None
        b.investment_pad=lambda:None
        b.start_investment()
        return b

    def test_investment_releases_and_resumes_during_fight(self):
        b=self.investment_fixture()
        b.investment_due()
        self.assertEqual(b.commitment['bill'],'Airfield')
        b.scare=True
        b.local_force=1850
        b.now+=5
        b.payment='Rocket'
        b.investment_due()
        self.assertEqual(b.commitment['reserve'],0)
        self.assertEqual(b.payment,'Rocket')
        b.scare=False
        b.now+=9
        b.count.update(['Airfield'])
        b.investment_due()
        self.assertEqual(b.commitment['bill'],'Gunship')
        b.scare=True
        b.now+=4
        b.investment_due()
        self.assertIsNotNone(b.commitment)
        b.now+=20
        b.investment_due()
        self.assertIsNone(b.commitment)
        self.assertEqual(b.shift_log[-1][1],'defend')

    def test_investment_expires_without_spending(self):
        b=self.investment_fixture()
        b.cash=0
        b.stream=2
        b.investment_due()
        self.assertIsNone(b.commitment)
        self.assertEqual(b.shift_log[-1][1],'unfunded')
        b.stream=25
        self.assertFalse(b.investment_window())
        for plan in ('normal','income'):
            b=self.investment_fixture(plan)
            self.assertTrue(b.invested)
            self.assertIsNone(b.commitment)

    def test_investment_accounts_for_defense_and_pending_power(self):
        b=self.investment_fixture('screen')
        b.spare_power=0
        b.investment_due()
        self.assertEqual(b.commitment['bill'],'Plant')
        b.pending.update(['Plant'])
        b.investment_due()
        self.assertEqual(b.commitment['bill'],'Turret')
        b.pending.update(['Turret'])
        b.investment_due()
        self.assertEqual(b.commitment['bill'],'Airfield')
        b.income=0
        b.investment_due()
        self.assertIsNone(b.commitment)

    def test_covered_civic_plot_can_block_large_industry(self):
        b=self.commander()
        b.ops.book=botkit.data('bay')
        obscured=[[30,27],[30,19],[29,22]]
        alt=[[32,16],[29,23]]
        old=botkit._query
        probes=[]
        try:
            def place(op,req):
                self.assertEqual(op,'sites')
                probes.append(req)
                return alt if len(probes)==1 else []
            botkit._query=place
            self.assertEqual(b.industrial_sites('Airfield',obscured,0),[[32,16]])
            self.assertLessEqual(len(probes),2)
            self.assertEqual(b.industrial_sites('Airfield',obscured,1),[])
            self.assertEqual(b.industrial_sites('Factory',obscured+[[32,16]],0),[[32,16]])
            self.assertEqual(b.industrial_sites('Turret',obscured,0),obscured)
        finally:botkit._query=old

    def test_anti_ship_reserve_requires_evidence(self):
        from collections import Counter
        b=self.commander()
        b.fleet_cover=2
        b.now=153
        b.down=False
        b.shift_plan=b.commitment=None
        b.income=2
        b.cash=1100
        b.mobile_value=2400
        b.spare_power=100
        b.stream=50
        b.submarine=True
        b.pending=Counter()
        b.count=Counter(Base=1,Refinery=2,Airfield=1)
        b.bases=[entity(42,'Base',[10,2],queue=[])]
        b.own=b.live=b.bases+[entity(47,'Airfield',[10,14])]
        def sight(*kinds):
            b.roster_seen={i:(k,[0,1],149,1.,True)for i,k in enumerate(kinds)}
        sight('Lander','Shipyard')
        self.assertFalse(b.surface_emergency())
        sight('Frigate','Shipyard')
        self.assertFalse(b.surface_emergency())
        b.cash+=125
        self.assertTrue(b.surface_emergency())
        self.assertEqual(b.payment,'Academy')
        b.fleet_cover=1
        self.assertFalse(b.surface_emergency())
        sight('Cruiser')
        self.assertTrue(b.surface_emergency())
        b.pending['Academy']=1
        b.bases[0]['queue']=[dict(kind='Academy',progress=.02)]
        self.assertTrue(b.surface_emergency())
        self.assertEqual(b.payment,'Mariner')
        self.assertEqual(b.fleet_reserve,0)
        b.bases[0]['queue'][0]['progress']=.97
        self.assertTrue(b.surface_emergency())
        self.assertEqual(b.fleet_reserve,1210)
        self.assertFalse(b.fleet_spending('Gunship'))
        self.assertTrue(b.fleet_spending('Seeker'))
        b.pending['Seeker']=1
        self.assertFalse(b.fleet_spending('Seeker'))
        b.now=195
        self.assertFalse(b.surface_emergency())
        self.assertTrue(b.fleet_spending('Gunship'))
        self.assertEqual(b.fleet_reserve,0)

    def test_charts_do_not_reveal_a_hidden_submarine(self):
        from math import dist
        b=self.commander()
        b.siting=1
        b.now=265.
        b.roster_seen={}
        yard=entity(1,'Base',[174,-26])
        original=[198,-27]
        land=[174,-35]
        def place():
            return b.safer_installation(yard,'Academy',original,[original,land],lambda p:dist(p,original))
        self.assertEqual(place(),original)
        b.roster_seen={43:('Sub',[203,-12],195,.8,True)}
        self.assertEqual(place(),land)
        b.now=309.
        self.assertEqual(place(),original)
        b.roster_seen={43:('Cruiser',[201,-23],308,.8,True)}
        self.assertEqual(place(),original)
        b.siting=2
        self.assertEqual(place(),land)
        b.siting=0
        self.assertEqual(place(),original)

    def test_preserve_construction_for_small_sites(self):
        from unittest.mock import patch
        b=self.commander()
        b.cash,b.any_yard,b.income=3100,1,1
        b.count.clear()
        b.pending.clear()
        b.spare_power=1000
        b.scare=b.guard_alarm=False
        b.now=88.
        b.s=Guard(self.s,trainable=['Barracks','Factory'])
        b.no_site={'Airfield':90.}
        y=entity(501,'Base',[-175,26])
        with patch('Helm.sites',return_value=[[-166,22]]),patch('navigation.sites',return_value=[[-166,22]]):
            self.assertTrue(b.can_bridge(y))
            self.assertTrue(b.can_rebuild_rig(y))
            b.cash=1370
            self.assertTrue(b.can_bridge(y))
            self.assertFalse(b.can_rebuild_rig(y))
            b.cash=6000
            b.pending['Factory']=1
            self.assertFalse(b.can_bridge(y))
            self.assertFalse(b.can_rebuild_rig(y))
            b.pending.clear()
            b.now=100.
            self.assertFalse(b.can_bridge(y))
            self.assertFalse(b.can_rebuild_rig(y))

    def test_only_stranded_factory_free_yards_relocate(self):
        b=self.commander()
        b.any_yard,b.cash,b.income=1,2100,1
        b.now=85.
        b.scare=False
        b.ops.sites.clear()
        b.roster_seen={}
        b.pending.clear()
        b.count.clear()
        y=entity(201,'Base',[-33,35])
        b.bases=[y]
        b.no_site={}
        self.assertIsNone(b.reopen_industry(y))
        b.no_site={'Airfield':99}
        shore=b.reopen_industry(y)
        self.assertTrue(shore and b.ops.on_land(shore))
        b.count['Factory']=1
        self.assertIsNone(b.reopen_industry(y))
        b.count.clear()
        b.roster_seen[111]=('Bastion',shore,81.,1.,False)
        from math import dist
        other=b.reopen_industry(y)
        self.assertTrue(other is None or dist(other,shore)>=33)
        b.now=101.
        self.assertIsNone(b.reopen_industry(y))

    def test_stage_a_crossing_without_looking_at_enemy_cash(self):
        b=self.commander()
        b.now=70.
        b.span=300.
        b.any_yard,b.income=1,2
        b.guard_alarm=b.scare=False
        b.pending['MCV']=0
        b.mobile_value=3000
        b.estimate['bank']=9200
        b.army=[]
        b.roster_seen={}
        b.ops.sites.clear()
        y=entity(87,'Base',[-165,0])
        plan=dict(raid=[142,18],front=[0,0],expansion=[-65,73],relief=[-140,0],held=True)
        self.assertEqual(b.stage_raid(y,plan),'forward')
        b.roster_seen[91]=('Bastion',[3,2],67,1.,False)
        self.assertEqual(b.stage_raid(y,plan),'extend')
        b.ops.sites[92]=('Refinery',[-61,68],50,False)
        self.assertEqual(b.stage_raid(y,plan),'stay')
        b.army=[entity(100+i,'Tank',[130,i])for i in range(3)]
        self.assertIsNone(b.stage_raid(y,plan))
        b.army=[]
        b.estimate['bank']=1200
        self.assertIsNone(b.stage_raid(y,plan))
        b.estimate['bank']=9000
        self.assertIsNone(b.stage_raid(y,dict(plan,raid=[-112,0])))
        b.any_yard=2
        self.assertIsNone(b.stage_raid(y,plan))
        b.any_yard=1
        b.guard_alarm=True
        self.assertIsNone(b.stage_raid(y,plan))

    def test_two_construction_lanes_and_returning_mcv(self):
        b=self.commander()
        rig=next(u for u in b.own if u['kind']=='MCV')
        rig['at']=[-126,129]
        b.orders=[dict(cmd='use',actor=rig['id'])]
        pts=[[-120,130],[-94,128],[-142,136]]
        self.assertEqual(b.batch_sites('Turret',pts),pts[1:])
        b.orders.append(dict(cmd='place',actor=74,kind='Plant',at=[-94,131]))
        self.assertEqual(b.batch_sites('Turret',pts),pts[2:])
        b.orders.clear()
        self.assertEqual(b.batch_sites('Turret',pts),pts)

    def test_sole_yard_landing_owns_the_ram_cooldown(self):
        for mode,yards,guard in [(7,1,False),(15,1,True),(15,2,False)]:
            b=Bot(roaming='gate',stop_after=1,safety=mode)
            b.act(Guard(self.s))
            u=next(v for v in self.s['own'] if v['kind']=='MCV')
            b.now=134.5
            b.any_yard=yards
            b.own=b.live=b.bases=[dict(u,kind='Base',queue=[],ready=True)]
            b.navigate()
            self.assertIsNone(b.route_order)
            self.assertEqual(b.last_scuttle==b.now,guard)
            self.assertTrue(b.bases)
            self.assertNotIn(u['id'],b.packing)

    def test_fresh_landing_rechecks_pursuit_not_a_scout(self):
        b=Bot(roaming='gate',stop_after=1,safety=31)
        b.act(Guard(self.s))
        rig=next(v for v in self.s['own'] if v['kind']=='MCV')
        p=rig['at']
        weak=dict(rig,hp=int(.34*rig['max_hp']))
        b.now=124
        trip=b.route_order
        trip.update(jam=b.now,dock=True,eject=True,moor=p,at_dock=b.now)
        b.orders=[]
        b.any_yard=1
        b.army=[]
        b.s=Guard(self.s,enemy=[entity(901,'Scout',p)])
        self.assertFalse(b.break_contact(weak,trip))
        b.s=Guard(self.s,enemy=[entity(912+i,'Rocket',[p[0]+7+i,p[1]])for i in range(4)])
        self.assertGreater(b.landing_risk(weak),100)
        self.assertTrue(b.break_contact(weak,trip))
        self.assertEqual(b.orders[-1]['cmd'],'move')
        self.assertGreater(__import__('math').dist(p,trip['moor']),12)
        self.assertTrue(b.break_contact(weak,trip))
        self.assertFalse(b.break_contact(weak,trip))
        self.assertEqual(trip['withdrawals'],2)
        self.assertFalse(any(c.get('cmd')=='use'for c in b.orders))

    def test_hold_yard_while_building(self):
        b=Bot(roaming='stay')
        b.act(Guard(self.s))
        b.roaming='coast'
        rig=next(u for u in self.s['own'] if u['kind']=='MCV')
        b.live=[dict(rig,kind='Base',queue=[dict(kind='Refinery',lane='main',progress=.95)])]
        b.ride_ready=0
        b.now=70
        b.income=1
        b.navigate()
        self.assertIsNone(b.route_order)
        b.live[0]['queue']=[dict(kind='Turret',lane='defense',progress=.2)]
        b.navigate()
        self.assertIsNone(b.route_order)

    def test_save_moving_and_reacquire(self):
        s=self.s
        b=Bot(roaming='coast',stop_after=1)
        copy_bot=None
        for n in range(48):
            if n==7:
                self.assertIsNotNone(b.route_order)
                payload=json.loads(json.dumps(State(b,'Helm').read(),allow_nan=False))
                copy_bot=Bot()
                State(copy_bot,'Helm').write(payload,s)
            a=b.act(Guard(s))
            if copy_bot:
                self.assertEqual(a,copy_bot.act(Guard(s)),s['tick'])
                self.assertEqual(b.route_order,copy_bot.route_order)
            s,_,_,_,_=self.env.step(a,ticks=2)
        self.assertIsNotNone(copy_bot)

    def test_known_preview_checkpoint_only(self):
        from desktop_state import HELM_PREVIEW_NEW
        saved=State(self.commander(),'Helm').read()
        old=copy.deepcopy(saved)
        for name in HELM_PREVIEW_NEW:del old['agent'][name]
        old['agent']['evasion']=7
        self.assertEqual(len(old['agent']),400)
        restored=Bot()
        State(restored,'Helm').write(old,self.s)
        self.assertEqual(restored.evasion,7)
        self.assertEqual(restored.model,'shipped')
        self.assertEqual(restored.rescout,Bot().rescout)
        self.assertIsNone(restored.verify_trip)
        self.assertIsNone(restored.shift_plan)
        self.assertEqual(restored.post_active,{})
        self.assertEqual(len(old['agent']),400)
        self.assertEqual(len(State(restored,'Helm').read()['agent']),len(saved['agent']))
        for name in ('model','evasion','post_wounds'):
            corrupt=copy.deepcopy(old if name!='post_wounds' else saved)
            del corrupt['agent'][name]
            with self.assertRaises(ValueError):State(Bot(),'Helm').write(corrupt,self.s)
        old['agent']['model']='custom.json'
        with self.assertRaises(ValueError):State(Bot(),'Helm').write(old,self.s)

    def test_no_policy_path_in_save(self):
        b=self.commander()
        meta=State(b,'Helm').read()
        meta['agent']['model']='outside-model.json'
        with self.assertRaises(ValueError):
            State(Bot(),'Helm').write(meta,self.s)
    def test_desktop_continuity(self):
        b=Bot()
        s=self.s
        copies=0
        previous=None
        ran=0
        while not s['terminated'] and not s['truncated']:
            t=s['tick']
            if t in (52,772,1392,1942,2732,3202):
                previous=Bot()
                payload=json.dumps(State(b,'Helm').read(),allow_nan=False,separators=(',',':'))
                self.assertLess(len(payload.encode()),384*1024)
                State(previous,'Helm').write(json.loads(payload),s)
                copies+=1
            act=b.act(Guard(s))
            if previous:
                self.assertEqual(act,previous.act(Guard(s)),t)
                if t%100==0:
                    self.assertEqual(State(b,'Helm').read(),State(previous,'Helm').read(),t)
                    previous=None
            self.assertLessEqual(len(act),64)
            s,_,term,stop,info=self.env.step(act,ticks=2)
            ran+=1
        self.assertGreaterEqual(copies,2)
        self.assertGreater(ran,387)

if __name__=='__main__':unittest.main(verbosity=2)
