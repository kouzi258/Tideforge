"""Post-match attribution tests. These never touch a player's data."""
from fortaudit8 import summarize,names
import unittest

def entry(t,actor=3,side=1,**options):
    data=dict(side=side,tower=True,killed=True,military=True,free=False,victim='Rifle',
              destroyed_tower=False,actor=actor,tick=t,house=0,value=200)
    data.update(options)
    return data

class Defense(unittest.TestCase):
    def test_time_and_owner(self):
        hits=[entry(0),entry(600),entry(1100,actor=5),entry(1200,victim='Gunship')]
        check=summarize(hits,0)
        self.assertEqual((check['firstTriple'],check['source'],check['shotsDown']),(1200,3,1))
        self.assertEqual(check['towerPrice'],800)
        hits[-1]['tick']+=1
        self.assertIsNone(summarize(hits,0)['firstTriple'])
        self.assertIsNone(summarize(hits,1)['firstTriple'])
    def test_other_events(self):
        hits=[entry(20,killed=False),entry(60,military=False),entry(90,free=True),
              entry(110,tower=False,house=33),entry(120,side=0,house=33,tower=False),
              entry(130,military=False,side=0,destroyed_tower=True),entry(160,side=0)]
        s=summarize(hits,0)
        self.assertEqual((s['tower'],s['losses'],s['demolished'],s['ourTower']),(0,1,1,1))
        self.assertEqual((s['enemyHouse'],s['ourHouse'],s['contact'],s['firstHouse']),(1,1,20,110))
    def test_names(self):
        k=names()
        self.assertEqual((k[0],k[12],k[20],k[-1]),('Rifle','Turret','Gunship','House'))
    def test_drop_sensitivity(self):
        h=[entry(0,free=True),entry(4,free=True),entry(1200)]
        r=summarize(h,0)
        self.assertEqual((r['tower'],r['allTower'],r['towerDrops']),(1,3,2))
        self.assertIsNone(r['firstTriple'])
        self.assertEqual(r['allTriple'],1200)
    def test_simultaneous(self):
        s=summarize([entry(400),entry(400),entry(400),entry(600)],0)
        self.assertEqual((s['tower'],s['firstTriple']),(4,400))

if __name__=='__main__':unittest.main()
