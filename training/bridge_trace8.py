"""Record seat-local rationale for individual MCV manoeuvres in a frozen candidate."""
import sys,json
import lab
if __name__=='__main__':
    sys.modules['bridge_trace8']=sys.modules[__name__]
    root=lab.HERE/'runs'/sys.argv[1]
    if (root/'code').is_dir():sys.path.insert(0,str(root/'code'))
import Helm
class Bot(Helm.Bot):
    def act(self,s):
        a=super().act(s)
        if 75<=s['seconds']<=133:
            t=self.route_order or {}
            rig=next((u for u in s['own'] if u['kind']=='MCV'),None)
            if rig:
                i=rig['id']
                print(s['seconds'],rig['hp'],rig['order'],rig.get('target'),rig.get('rooted'),rig.get('emp'),
                   t.get('mode','-'),t.get('until'),t.get('dock'),t.get('jam'),[q for q in a if q.get('actor')==i or i in q.get('units',[])],flush=True)
        return a
if __name__=='__main__':
    for tag in sys.argv[2:]:
        src=json.loads((root/'films'/(tag+'.json')).read_text('utf8'))
        j=src['job']
        j['bot']['module']='bridge_trace8'
        j['root']=str(root/'rigs')
        j['record']=False
        new=lab.game(j)
        assert new['checksum']==src['checksum']
        print('identical',new['checksum'])
