"""Finite differences, checkpoint determinism, seat isolation and GAE boundaries."""
import lab,helm_net as net,ppo8 as rl
import math,tempfile,json,unittest
import numpy as np
from pathlib import Path

class PolicyMath(unittest.TestCase):
    def setUp(self):
        self.learner=rl.PPO(153,26)
        self.rng=np.random.default_rng(921)
        self.x=self.rng.uniform(-1.,1.,(23,net.N_IN))
    def test_adaptive_battery_uses_cover(self):
        from types import SimpleNamespace as NS
        import turncoat8,regatta8,random
        r=random.Random(9919384)
        initial=[regatta8.child(r,i,{})[0]for i in range(20)]
        children=[turncoat8.Bot(**g)for g in initial]
        b=next(child for child in children if child.follow=='heavy' and child.red_umbrella==2)
        b.red_plan=turncoat8.FOLLOW['heavy']
        b.incoming_transport=None
        b.scare=False
        b.enemy=[66,0]
        b.objective=None
        b.now=220
        b.live=[dict(id=i,kind=k,at=[-20 if i else 0,0],order='stop')
                for i,k in enumerate(['Bombard','Sentinel','Flak','Tank'])]
        b.ops=NS(bounds=lambda p:p,accessible=lambda u,p:True)
        b.move=lambda u,goal,*a:b.orders.append(dict(units=[u['id']],kind=u['kind'],at=goal))
        for memo,expected in [({},20),({120:('Sam',[22,0],218,1,False)},6),
                              ({120:('Sam',[22,0],122,1,False)},20)]:
            b.used=set()
            b.orders=[]
            b.roster_seen=memo
            b.assign_cover()
            self.assertEqual(b.used,{1,2,3})
            self.assertEqual(next(m['at'][0]for m in b.orders if m['kind']=='Sentinel'),expected)
        b.scare=True
        b.orders=[]
        b.used=set()
        b.assign_cover()
        self.assertFalse(b.orders)

    def test_runtime(self):
        m=self.learner.actor
        expected=rl.forward(m,self.x)[0]
        actual=np.array([net.forward(rl.model_dict(m),a)for a in self.x])
        np.testing.assert_allclose(actual,expected,atol=2e-15)
    def check_grad(self,m,fun):
        g=fun()[1]
        for key in m:
            for flat in self.rng.integers(m[key].size,size=12):
                elt=m[key].flat
                p=elt[flat]
                elt[flat]=p+1e-5
                left=fun()[0]
                elt[flat]=p-1e-5
                right=fun()[0]
                elt[flat]=p
                self.assertAlmostEqual(g[key].flat[flat],(left-right)/2e-5,places=7)
    def test_gradient(self):
        a=self.rng.integers(0,net.N_OUT,len(self.x))
        z=self.rng.normal(0,1,len(a))
        log_old=self.rng.uniform(-5.5,-4.1,len(a))
        pi=self.learner.actor
        self.check_grad(pi,lambda:rl.policy_loss(pi,self.x,a,log_old,z))
        m=self.learner.critic
        self.check_grad(m,lambda:rl.v_loss(m,self.x,z))
    def test_conditional_gradient(self):
        pi=self.learner.actor
        score=rl.forward(pi,self.x)[0]
        prior=[(i%6,i%4,1.8)for i in range(len(self.x))]
        biases=np.array([net.with_prior([0.]*net.N_OUT,*p) for p in prior])
        # Recompute the joint distribution through the actual player.
        y=np.array([net.with_prior(net.forward(rl.model_dict(pi),x),*p) for x,p in zip(self.x,prior)])
        np.testing.assert_allclose(y,score+biases,atol=1e-14)
        a=self.rng.integers(0,net.N_OUT,len(self.x))
        adv=self.rng.normal(0,1,len(a))
        old=np.array([math.log(net.probabilities(y[i])[u])for i,u in enumerate(a)])
        self.check_grad(pi,lambda:rl.policy_loss(pi,self.x,a,old,adv,offset=biases))
        episodes=[[dict(g=0.,r=adv[i],a=a[i],x=x.tolist(),logp=old[i],prior=prior[i])]for i,x in enumerate(self.x)]
        self.assertGreater(self.learner.update(episodes)['movement'],0.)
    def test_reset(self):
        rows=[dict(g=.9,r=-1),dict(g=0,r=2),dict(g=0,r=9)]
        adv,trg=rl.gae(rows,np.array([3.,4.,5.]),1.)
        np.testing.assert_allclose(trg,[.8,2,9])
    def test_restore(self):
        pi=self.learner.actor
        pred=rl.forward(pi,self.x)[0]
        episodes=[[dict(g=0.,r=i%3-1,a=i%net.N_OUT,x=x.tolist(),logp=math.log(net.probabilities(pred[i])[i%net.N_OUT]))]for i,x in enumerate(self.x)]
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"fixture.npz"
            self.learner.save(p)
            clone=rl.PPO()
            clone.load(p)
            self.assertEqual(self.learner.update(episodes),clone.update(episodes))
            for k in pi:np.testing.assert_array_equal(pi[k],clone.actor[k])
            self.learner.save(p)
            clone.load(p)
            self.assertEqual(clone.a_opt["iteration"],self.learner.a_opt["iteration"])
class PrefixTests(unittest.TestCase):
    def test_exclude_equal_states_even_with_different_script_ids(self):
        import prefixes8,fronts8
        pool=[dict(source=f'm{i:04}_0')for i in range(36)]
        train=[v for v in pool if fronts8.family(v)%5]
        dev=[v for v in pool if not fronts8.family(v)%5]
        rows=[dict(q,history=h)for q,h in zip(train[:4]+dev[:2],
            ('only_a','only_a','same','only_b','same','validation'))]
        a,b,info=prefixes8.separate(rows,lambda q:q['history'])
        self.assertEqual(set(a),{'only_a','only_b'})
        self.assertEqual(set(b),{'same','validation'})
        self.assertEqual(info['collision'],1)
        self.assertEqual(info['exclusive_dev'],1)
        self.assertEqual(info['raw'],dict(train=4,tune=2))

    def test_curation_is_deterministic_and_disjoint(self):
        from unittest.mock import patch
        import prefixes8,fronts8
        cases=[dict(source=f'm{i:04}_2')for i in range(750)]
        with tempfile.TemporaryDirectory() as d:
            source=Path(d)/'menu.json'
            source.write_text(json.dumps(cases),'utf8')
            with patch('prefixes8.key',side_effect=lambda q,_:q['source']):
                a,ma=prefixes8.manifest(source,False)
                b,mb=prefixes8.manifest(source,True)
                self.assertEqual((a,ma),prefixes8.manifest(source,False))
            self.assertEqual(len(a),192)
            self.assertEqual(len(b),96)
            self.assertFalse(set(ma['prefixes'])&set(mb['prefixes']))
            self.assertTrue(all(fronts8.family(q)%5 for q in a+b))

    def test_paired_handover_filter(self):
        import prefixes8
        from unittest.mock import patch
        rows=[dict(job=dict(incoming=k))for k in ('s1','s1','s2','s1','s3')]
        with patch('prefixes8.key',side_effect=lambda q,_:q['incoming']):
            s=prefixes8.sensitivity(rows,None,{'s3'})
        self.assertEqual(s,dict(unique=[0,2,4],fresh=[0,2],seen=[4]))

class AdaptiveSchedule(unittest.TestCase):
    def test_targeting_covers_even_the_losing_cells(self):
        import league8
        starts=[['bay','gale',4000,1],['strait','seawall',50000,0]]
        fields=[dict(id=i,results=['loss','loss']) for i in range(26)]
        fields[7]['results']=['win','loss']
        def weight(cash,past=()):
            return league8.practice_weight(fields[7],starts,'bay',cash,past)
        self.assertGreater(weight(4000),weight(50000))
        self.assertGreater(weight(4000,[{'parent/7':dict(loss=3)}]),weight(4000))
        da,db=set(),set()
        for it in range(9):
            choose=league8.rotation(fields,starts,[],it,91827)
            for which,seen in [('adaptive',da),('mutant',db)]:
                own=[choose(which,'bay',4000)['id']for j in range(9)]
                self.assertEqual(len(set(own)),9)
                seen.update(own[:3])
        self.assertEqual(da,set(range(26)))
        self.assertEqual(db,da)

    def test_history_weights_and_minimum_coverage(self):
        import league8
        from collections import Counter
        from types import SimpleNamespace
        history=[dict(a=dict(loss=7,win=1),b=dict(loss=1,win=7))]
        self.assertGreater(league8.difficulty(history,'a'),league8.difficulty(history,'b'))
        self.assertGreater(league8.difficulty(history,'b'),0)
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory)
            def write(fn,obj):(root/(fn+'.json')).write_text(json.dumps(obj),'utf8')
            cap={'X':dict(gene={},id=101)}
            write('captains',cap)
            write('branches',[dict(source=f'm{i:04}_1',turnover=58)for i in range(30)])
            gene=dict(lead='patrol',follow='fire',trigger='scout',start=45,depart=22,route='stay',
                      landing='land',pressure=1,policy=1,cover=1,launch=27)
            write('adversaries',{'Z':dict(gene=gene,quality=.7,id=24)})
            p=SimpleNamespace(fronts=True,batch=64,deployment='demo',seed=7107,limit=750,probe='raider8',
                 steering=6,evasion=3,escort=0,endgame=0,transition='off',options='sentry1')
            def get():return league8.schedule(root,p,0,list(cap.values()))
            tasks=get()
            self.assertEqual(len(tasks),64)
            self.assertEqual(tasks,get())
            counts=Counter(v['family'] for v in tasks)
            self.assertEqual(counts['handoff'],8)
            for k,n in zip(league8.FAMILIES,league8.SLOTS):self.assertGreaterEqual(counts[k],n)
            for row in tasks:
                self.assertEqual(row['bot']['params']['sentry'],1)
                self.assertFalse({'family','other','rival'} & row['bot']['params'].keys())
                if row['family']=='handoff':continue
                self.assertTrue(4000<=row['cash']<=50000)
                if row['family']=='mutant':self.assertNotEqual(row['rival']['params'],gene)
            stats=league8.counts([dict(job=q,result='loss')for q in tasks])
            for k in league8.SIDES:self.assertGreaterEqual(stats[k]['loss'],19)
            write('stats000',dict(league=stats))
            self.assertEqual(get(),tasks)
            sample=league8.schedule(root,p,1,list(cap.values()))
            self.assertEqual(len(sample),64)
            self.assertNotEqual(sample,tasks)

if __name__=='__main__':unittest.main()
