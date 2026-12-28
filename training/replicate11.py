"""Recompute the order experiment from a short Windows directory."""
from pathlib import Path
import os,sys,json,hashlib,subprocess,argparse
ROOT=Path(__file__).resolve().parents[1]
if (ROOT/'purchases11.json').exists():
    os.environ['TIDEFORGE_MCP']=str(ROOT/'stage/TideforgeMCP.exe')
    for k in ('TF_TRAIN_FREEZE','HELM_SNAPSHOT'):os.environ.pop(k,None)
import replicate10 as boot
import lab,proof10
from chronotest10 import read,digest
P=boot.ROOT/'ordercheck11'
D=boot.ROOT/'purchase11'
boot.TABLES['orders']='ordercheck11'

def verify():
    assert os.getenv('TF_QUIET')=='1'and __debug__
    book=read(ROOT/'purchases11.json')
    assert book['engine']==digest(Path(lab.EXE))
    for k,sha in book['data'].items():
        item=ROOT/k
        assert item.resolve().is_relative_to(ROOT)and not Path(k).is_absolute()
        assert digest(item)==sha,item
    plan=read(P/'sealed.json')
    import frozen11,order11
    assert plan['methods']==plan['identity']['tests']
    frozen11.runtime(plan['identity'])
    frozen11.matched(D,order11.ARMS,order11.FEATURES)
    active=read(P/'decision.json')
    assert all(digest(P/(k+'.json'))==v for k,v in active['source'].items())
    assert digest(D/'network.json')==plan['model'] and digest(D/'masked.json')==plan['masked']
    meta=read(D/'learned.json')
    assert meta['samples']==digest(D/'samples.json') and meta['weights']==plan['model']
    assert plan['proof']==digest(D/'learned.json')and plan['source']==digest(D/'frozen.json')
    assert plan['test']==digest(P/'cases.json')==read(D/'frozen.json')['test']
    assert plan['fixed']==meta['control'] and plan['masked']==meta['masked']
    assert read(D/'samples.json')['verified']==digest(D/'verified.json')
    for name,d in read(D/'frozen.json')['source']['source'].items():assert digest(lab.HERE/(name+'.py'))==d,name
    print('Checked purchase archive',len(book['data']),'files',flush=True)

def check_source():
    design=read(P/'sealed.json')
    proof=read(P/'decision.json')
    rows=read(P/'transactions.json')
    names=read(P/'methods.json')
    assert names==proof['arms'] and len(rows)==proof['cases']
    stamps=read(P/'verified.json')
    import order11
    models={'conditional':order11.load_model(D/'network.json'),'masked':order11.load_model(D/'masked.json')}
    for i,name in enumerate(names):
        for j,q in enumerate(rows):
            tag=f'v{i:02}_{j:04}'
            data=read(P/'films'/(tag+'.json'))
            r=q['replies'][name]
            assert data['job']['bot']==design['methods'][name]
            assert data['checksum']==r['checksum']==stamps[tag]['checksum']
            assert r['sha']==stamps[tag]['sha256']
            assert data['result']==r['result']
            choice=q['offer']
            if not choice:
                assert not data['maneuvers']
                continue
            options=choice['menu']
            if name in models:selected=order11.select(models[name],options,choice['x'])
            elif name=='fixed'and design['fixed']in options:selected=design['fixed']
            else:selected='keep'
            assert selected==r['chosen'] and r['kind']==options[selected]
            assert data['maneuvers']==[[choice['t'],'paid-choice',selected,choice['producer'],options,
                                      choice['free'],choice['cash'],choice['x']]]
            assert [choice['t'],r['kind'],r['price']]in data['training']
    from orderstats11 import calculate
    scores=calculate(rows,read(P/'evidence.json'),names,read(P/'cases.json'),design['fixed'])
    assert scores=={k:v for k,v in proof.items()if k!='source'}
    print('Recreated choices, group scores and decision',len(rows)*len(names),flush=True)
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('mode',choices=['scores','models','replay','examples'])
    parser.add_argument('--number',type=int,default=1)
    parser.add_argument('--arm',default='conditional')
    a=parser.parse_args()
    verify()
    if a.mode=='models':
        import orderfit11
        orderfit11.replay()
    elif a.mode=='scores':
        boot.report('orders')
        check_source()
    elif a.mode=='replay':
        boot.match('orders',a.number,a.arm)
    else:
        order=read(P/'methods.json')
        for j,q in enumerate(read(P/'watch.json')):
            for i,label in enumerate(order):
                tag=f"v{i:02}_{q['case']-1:04}"
                film=ROOT/'orders/films'/f'g{j+1:02}-{i+1:02}.tfr'
                expected=read(P/'verified.json')[tag]
                assert digest(film)==expected['sha256']
                meta=json.loads(subprocess.check_output([lab.EXE,'--verify-replay',str(film)]))
                assert meta['ok']and meta['verified_ticks']==expected['ticks'] and meta['checksum']==expected['checksum']
        print('Verified original playback files',flush=True)
if __name__=='__main__':main()
