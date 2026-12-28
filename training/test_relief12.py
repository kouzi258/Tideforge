"""Fast interface tests, before simulating any training cases."""
from math import dist
from types import SimpleNamespace
from copy import deepcopy
from unittest.mock import patch
import lab,Helm,relief12 as r,screen12,tangent12,grounddata12 as data,groundfarm12 as farm

def fixture():
    stats=lab.tf.roster('seawall')
    foes=lab.tf.roster('gale')
    arc=foes['Turret']['weapon']['range']
    rows=['1'*165]*165
    ground=dict(width=165,height=165,origin=[-82,-82],ground=rows,amphibious=rows,water=rows)
    ops=SimpleNamespace(stats=stats,enemies=foes,ground=ground,bounds=list,on_land=lambda p:True,
                        sites={},accessible=lambda u,q:True)
    unit=dict(id=7,at=[arc+2,0],kind='Rocket',max_hp=100,hp=90,ready=True,travel_speed=5,order='advance')
    state=dict(tick=600,seconds=30.,own=[unit],enemy=[],neutral=[],home=[55,0],technology=1,
        faction='seawall',enemy_faction='gale',mines=[])
    target=[0.,0.]
    goal=[-12.,4.]
    anchor=[arc+5.,-9.]
    b=object.__new__(r.Bot)
    b.ops=ops
    b.income=1
    b.big=True
    b.used=set()
    b.offsite={'land':dict(forts={11:('Turret',target,30.)},guard={},garrison={})}
    for key in ('flank_locks','spacing_until','post_active','locks'):setattr(b,key,{})
    b._bypasses={7:(unit,11,goal,anchor)}
    b._before=[dict(cmd='attack',target=11,units=[7,8])]
    b._fork='screen'
    b._network=None
    b.reason=[]
    return b,state,[dict(cmd='move',at=anchor,units=[7])]

def tests():
    b,s,orders=fixture()
    base=deepcopy((s,orders,b.offsite,b._before))
    u=s['own'][0]
    menu=b._menu(s,orders)
    assert menu and 'screen'in menu['menu']and len(menu['x'])==len(r.FEATURES)
    assert menu==b._menu(s,orders)
    assert (s,orders,b.offsite,b._before)==base
    assert not b._menu(s,deepcopy(orders))
    assert not b._menu(s,orders+[dict(cmd='use',actor=7)])
    assert not b._menu(s,orders+[dict(cmd='hold',units=[7])])
    assert not b._menu(s,[dict(orders[0],queue=True)])
    b._before[0]['queue']=True
    assert not b._menu(s,orders)
    b._before[0].pop('queue')
    original=b._before
    b._before=[]
    assert not b._menu(s,orders)
    u['dest']=b._bypasses[7][2]
    assert b._menu(s,orders)['continued']
    b.used.add(7)
    assert not b._menu(s,orders)
    b.used.clear()
    u.pop('dest')
    b._before=original
    for k in ('emp','aboard','rooted','queued_orders'):
        u[k]=True
        assert not b._menu(s,orders)
        u.pop(k)
    u['order']='garrison'
    assert not b._menu(s,orders)
    u['order']='advance'
    for name in ('flank_locks','spacing_until','post_active','locks'):
        setattr(b,name,{7:1000})
        assert not b._menu(s,orders)
        setattr(b,name,{})
    c=b.offsite['land']
    for name in ('garrison','guard'):
        c[name][7]=s['seconds']
        assert not b._menu(s,orders)
        c[name].clear()
    c['guard'][7]=0.
    c['garrison'][7]=0.
    b.big=False
    assert b._menu(s,orders)
    c['denied']=s['seconds']-1
    assert not b._menu(s,orders)
    c.pop('denied')
    c['guard'].clear()
    c['garrison'].clear()
    c['picket']=7
    assert not b._menu(s,orders)
    c.pop('picket')
    pt=menu['menu']['screen']
    assert not r.safe(b,s,u,[0.,0.],11,c['forts'],set(),[])
    assert not r.safe(b,s,u,pt,11,c['forts'],{r.evasion.cell(pt)},[])
    assert not r.safe(b,s,u,pt,11,c['forts'],set(),[(u['at'],.08,4,'run')])
    # The tactical layer replaces exactly one destination and relinquishes on the next observation.
    positions=b._bypasses
    def simulate(self,obs):
        if obs['tick']==600:self._bypasses=positions
        return orders
    with patch.object(Helm.Bot,'act',simulate):
        change=b.act(s)
        assert change==[dict(orders[0],at=pt)]and change!=orders
        assert not b.act(dict(s,tick=602,seconds=30.1))is change
        assert len(b.reason)==1 and len(b.reason[0][4])==2
    assert data.marks(dict(maneuvers=b.reason,seconds=30.2))[1]=='screen'
    heads={name:dict(mean=[0]*35,scale=[1]*35,nets=[dict(w=[[0.]*35],b=[0.],v=[[0.]],c=[.2 if name=='screen'else -.1])])for name in r.ARMS[1:]}
    model=dict(heads=heads,features=r.FEATURES,risk=.35,floor=.01,fixed='screen')
    assert r.select(model,menu)=='screen'
    grid=farm.allocations(data.BRANCHES,[menu]*30+[None]*30,model)
    assert sum(x['conditional']['extra']for x in grid)==24 and sum(x['fixed']['extra']for x in grid)==24
    assert all(z['conditional']['index']==1 for z in grid[:30])
    assert all(z['conditional']['index']==0 for z in grid[30:])
    print('Passed deterministic movement selection, fire/guard exclusions, no follow-up lock and action reuse.')
if __name__=='__main__':tests()
