"""Small replay-reader fixtures, independent of any training panel."""
import unittest
from orelog8 import OreLog

class MineTimeline(unittest.TestCase):
    def setUp(self):
        arena=dict(mines=[dict(mine=6,pad=[0,12],sea=False,unload=[0,8],value=250),
                          dict(mine=2,pad=[-124,56],sea=False,unload=[-120,56],value=250)])
        self.log=OreLog(1,arena)
    def refinery(self,i,uid,worker):
        return dict(kind='Refinery',id=uid,side=1,mine=i,ready=True,worker=worker)
    def truck(self,i,uid,cargo,at=(0,8),side=1):
        return dict(kind='Hauler',mine=i,id=uid,side=side,cargo=cargo,at=at)
    def observe(self,t,earned,*units):
        self.log.observe(dict(seconds=t,units=units,sides=[{},dict(economy=dict(earned=earned))]))
    def test_supplies_and_insurance_do_not_pay_for_ore(self):
        r=self.refinery(6,4,52)
        self.observe(0,0,r,self.truck(6,52,0))
        self.observe(.5,500,r,self.truck(6,52,0))
        self.observe(1,530,r,self.truck(6,52,250))
        self.observe(1.5,961,r,self.truck(6,52,0))
        self.assertEqual(self.log.rows,[[0,6,'site'],[0,6,'worker'],[1.5,6,'paid',250]])
    def test_lost_and_replaced_trucks_are_not_payments(self):
        self.observe(0,0,self.refinery(6,4,52),self.truck(6,52,250))
        self.observe(.5,250,self.refinery(6,4,54),self.truck(6,54,0))
        self.observe(1,500,self.refinery(6,4,None))
        self.observe(1.5,500)
        self.assertEqual(self.log.rows,[[0,6,'site'],[0,6,'worker'],[.5,6,'worker'],[1,6,'idle'],[1.5,6,'lost']])
    def test_last_delivery_survives_a_sale(self):
        self.observe(0,0,self.refinery(6,4,52),self.truck(6,52,250))
        self.observe(.2,250,self.truck(6,52,0))
        self.assertEqual(self.log.rows[-2:],[[.2,6,'paid',250],[.2,6,'lost']])
    def test_no_foreign_income(self):
        r=self.refinery(6,4,52)
        self.observe(0,0,r,self.truck(6,52,250,side=0))
        self.observe(.5,250,r,self.truck(6,52,0,side=0))
        self.assertEqual(self.log.rows,[[0,6,'site']])
    def test_paid_twice_must_match_income(self):
        a,b=self.refinery(6,4,52),self.refinery(2,5,53)
        self.observe(0,400,a,b,self.truck(6,52,250),self.truck(2,53,250,(-120,56)))
        with self.assertRaises(ValueError):
            self.observe(.5,650,a,b,self.truck(6,52,0),self.truck(2,53,0,(-120,56)))
    def test_no_partial_or_distant_deliveries(self):
        a,b=self.refinery(6,4,52),self.refinery(2,5,53)
        self.observe(0,0,a,b,self.truck(6,52,250,(0,4)),self.truck(2,53,50,(-120,56)))
        self.observe(.5,500,a,b,self.truck(6,52,0),self.truck(2,53,0,(-120,56)))
        self.assertFalse(any(x[2]=='paid' for x in self.log.rows))
        with self.assertRaises(ValueError):self.observe(1.25,500)
if __name__=='__main__':unittest.main()
