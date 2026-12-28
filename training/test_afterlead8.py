"""Boundaries for descriptive, post-game measures. No policy input."""
import unittest
from report8 import conversion

def sample(t,delta=861,n=1,tier=1,earned=2600):
    return [t,[earned,1800+delta,n,2,2000,1400,tier],[3000,1800,1,3,2100,1700,1]]
def episode(*curve,end=300,orders=()):
    return dict(curve=curve,seconds=end,training=orders,job={})

class FollowThrough(unittest.TestCase):
    def test_unobservable(self):
        self.assertIsNone(conversion(episode()))
        self.assertIsNone(conversion(dict(episode(sample(90)),job={'turnover':75})))
        self.assertIsNone(conversion(dict(episode(sample(90)),job={'blitz':True})))
    def test_strict_margins_and_interval(self):
        q=episode(sample(69),sample(70,860),sample(71,200,2),sample(80,n=0),
                  sample(82,earned=2599),sample(241),sample(300))
        self.assertIsNone(conversion(q)['t'])
        self.assertEqual(conversion(episode(sample(70,201,2)))['t'],70)
        self.assertEqual(conversion(episode(sample(240)))['t'],240)
        self.assertIsNone(conversion(episode(sample(72),end=72))['t'])
    def test_peak_and_recovery(self):
        q=episode(sample(89,n=3,earned=0),sample(90),sample(93,n=0),
                  sample(140,n=2,tier=2),sample(210),sample(211,n=3,tier=3),
                  orders=[(80,'Factory',2000),(90,'Factory',2000),(92,'Tank',0),(210,'Tank',610),(218,'Tank',610)])
        r=conversion(q)
        self.assertEqual((r['t'],r['force_gap'],r['income_gap']),(90,861,-400))
        self.assertEqual((r['initial'],r['peak'],r['top']),(1,2,2))
        self.assertTrue(r['lost'] and r['full'])
        self.assertEqual((r['factory'],r['tank']),(90,210))
    def test_early_finish(self):
        r=conversion(episode(sample(175),sample(190),end=190))
        self.assertFalse(r['full'])
        self.assertEqual(r['duration'],15)
        self.assertIsNone(r['tank'])

if __name__=='__main__':unittest.main()
