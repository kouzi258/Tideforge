"""Recompute the opening selection from the published evidence. Python 3.10+."""
from collections import Counter
from pathlib import Path
import argparse,json,hashlib,math,zipfile

def stats(rows):
    counts=Counter(q['result']for q in rows)
    return dict(n=len(rows),win=counts['win'],loss=counts['loss'],draw=counts['draw'],
                net=counts['win']-counts['loss'],
                worker=sum(q['miner_loss'] is not None and q['miner_loss']<=120 for q in rows),
                ready=sum(q['new_mobile'] is not None and q['new_mobile']<=60 for q in rows),
                **{key:sum(q[key]for q in rows) for key in ('flights','lost','alone','repeated')})

def decide(combined,at_speed):
    # A one-point improvement in an exploratory tournament does not suffice.
    # An opening must improve net wins overall and at full response speed.
    base=combined[0]
    eligible=[0]
    for i,r in enumerate(combined[1:],1):
        if (r['net']>base['net'] and at_speed[i]['net']>at_speed[0]['net'] and
            r['win']>=base['win'] and r['repeated']<base['repeated']+3):
            eligible.append(i)
    return max(eligible,key=lambda i:(combined[i]['net'],combined[i]['win'],-combined[i]['worker'],
                                     -combined[i]['repeated'],-i))

def compare(first,second):
    # Every statistic is relative to the corresponding run at identical
    # starting conditions. Different rounds never match one another.
    for records in (first,second):
        assert len(records)==3 and all(len(r)==96 for r in records)
        for j,group in enumerate(zip(*records,strict=True),1):
            assert len({(r['case'],r['map'],r['seat'],r['cash'],r['opponent'],r['faction'],r['enemy_faction']) for r in group})==1
            assert group[0]['case']==j
            assert all(q['result']in('win','loss','draw')for q in group)
            if records is second and group[0]['cash']==4000:
                assert len({r['checksum']for r in group})==1
    def board(slates):
        out=[]
        score={'win':1,'draw':0,'loss':-1}
        for row in slates:
            a=stats(row)
            d=[score[q['result']]-score[b['result']] for q,b in zip(row,slates[0],strict=True)]
            assert sum(d)==a['net']-(out[0]['net']if out else a['net'])
            a.update(better=sum(n>0 for n in d),worse=sum(n<0 for n in d))
            out.append(a)
        return out
    series=[a+b for a,b in zip(first,second,strict=True)]
    groups=dict(initial=board(first),desktop=board(second),combined=board(series))
    for k,val in [('map','strait'),('map','bay'),('faction','gale'),('faction','seawall')]:
        groups[val]=board([[q for q in r if q[k]==val]for r in series])
    return groups

def audit(get):
    """get('runwaycheck/detail.json') returns raw bytes under strategy/."""
    ruling=json.loads(get('runwaycheck/ruling.json'))
    if not __debug__:raise RuntimeError('Run checks without python -O')
    assert ruling['options']==[0,2,4]
    def load(root,name):
        data=get(root+'/'+name+'.json')
        assert hashlib.sha256(data).hexdigest()==ruling['hashes'][root][name+'.json']
        return json.loads(data)
    rows=load('runwaycheck','detail')
    groups=compare(rows['initial'],rows['desktop'])
    assert groups==ruling['groups']
    selected=decide(groups['combined'],groups['desktop'])
    assert ruling['selected']==selected and ruling['approved_index']==ruling['options'][selected]
    for kind,folder,subset in [('initial','departure',ruling['options']),('desktop','runwaycheck',[0,1,2])]:
        methods=load(folder,'methods')
        assert methods[subset[selected]]==ruling['controller']
        stage=load(folder,'paired')['all']
        sorties=load(folder,'sorties')
        assert sorties['methods']==methods
        assert (sorties['window'],sorties['size'],sorties['distance'])==(240,3,28)
        for j,(i,block) in enumerate(zip(subset,rows[kind],strict=True)):
            for k in ('n','net','win','draw','loss','better','worse'):
                assert stage[i][k]==groups[kind][j][k],(kind,i,k)
            for n,entry in enumerate(block):
                flight=sorties['games'][f'v{i:02}_{n:04}']
                assert entry['checksum']==flight['checksum']
                assert (entry['method'],entry['case'],entry['seat'])==(i,n+1,flight['seat'])
                assert round(entry['duration']*20)==flight['tick']
                flights=flight['flights']
                dead=sorted((q for q in flights if q['outcome']=='destroy'),key=lambda q:q['end'])
                assert (len(flights),len(dead),sum(q['solo']for q in dead))==(
                    entry['flights'],entry['lost'],entry['alone'])
                # Rebuild the three-death window independently of the event exporter.
                found=False
                for a,b,c in zip(dead,dead[1:],dead[2:]):
                    if not(a['solo']and b['solo']and c['solo'])or c['end']-a['end']>240:continue
                    if max(math.dist(u['at'],v['at'])for u,v in ((a,b),(b,c),(c,a)))<=28:
                        found=True
                        break
                assert int(found)==entry['repeated']==flight['repeated']
    return ruling

def main():
    p=argparse.ArgumentParser(description='Check development scores, sortie events and opening selection.')
    p.add_argument('data',type=Path,help='evidence zip or folder containing departure/ and runwaycheck/')
    src=p.parse_args().data
    if src.is_file():
        with zipfile.ZipFile(src)as z:
            report=audit(lambda k:z.read('strategy/'+k))
    else:
        if (src/'strategy').is_dir():src=src/'strategy'
        report=audit(lambda k:(src/k).read_bytes())
    print('Checked',sum(t['n']for t in report['groups']['combined']),'games. Selected',report['approved_index'])
    for tag in ('initial','desktop','combined'):
        print(tag,'W/L/D',[(s['win'],s['loss'],s['draw'])for s in report['groups'][tag]])

if __name__=='__main__':main()
