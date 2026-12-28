"""Portable audit of terminal labels, a complete recomputation, or one controller replay."""
from pathlib import Path
import os,sys,hashlib,argparse,tempfile,json,subprocess
BASE=Path(__file__).resolve().parents[1]
os.environ['TIDEFORGE_MCP']=str(BASE/'stage/TideforgeMCP.exe')
for k in ('HELM_SNAPSHOT','TF_TRAIN_FREEZE'):os.environ.pop(k,None)
import replicate10 as boot
import coursefarm15 as farm,lab,frozen11,coursereport15 as report
from coursefarm15 import DEV,DEV0,TEST,TEST0,digest,read,file,tag,bot,mark,LABELS,PTS
def verify():
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    content=read(BASE/'course15.json')
    assert digest(Path(lab.EXE))==content['engine']
    for k,v in content['data'].items():
        p=BASE/k
        assert not Path(k).is_absolute()and p.resolve().is_relative_to(BASE) and digest(p)==v,k
    d=read(DEV/'design.json')
    assert d['protocol']==digest(lab.HERE/'COURSE_15.md')
    assert d['solver']==digest(lab.HERE/'preference10.py')
    frozen11.runtime(d['source'])
    for k,h in read(DEV/'learned.json').items():assert digest(DEV/(k+'.json'))==h
    report.verify_inputs()
    for dest,prior in [(DEV,DEV0),(TEST,TEST0)]:
        m=read(dest/'entry.json')
        assert m['schedule']==digest(dest/'cases.json')and m['receipts']==digest(prior/'verified.json')
        assert m['design']==digest(DEV/'design.json')
        if dest==TEST:assert m['model']==digest(DEV/'network.json')and m['training']==digest(DEV/'samples.json')
        archived=read(dest/'verified.json')
        old=read(prior/'verified.json')
        samples=read(dest/'samples.json')
        assert samples['entry']==digest(dest/'entry.json') and samples['verified']==digest(dest/'verified.json')
        cases=read(dest/'cases.json')
        assert len(cases)==len(samples['rows'])==(1152 if dest==DEV else 768)
        assert m['run']==sorted(set(m['run'])) and all(0<=i<len(cases)for i in m['run'])
        for j,r in enumerate(samples['rows']):
            assert j==r['case'] and r['ran']==(j in m['run'])
            source=read(file(prior,j))
            assert farm.eligible(source['navigation'])==r['ran']
            for i in [0]+([1]if r['ran']else[])+([2]if r['repeat']else[]):
                raw=source if not i else read(file(dest,j,i))
                cfg=raw['job']
                assert cfg['tag']==tag(j,i)and cfg['ticks']==2 and cfg['limit']==900
                assert all(cfg[k]==v for k,v in cases[j].items())
                if i:
                    assert cfg['label']==LABELS[i]and boot.remap(cfg['bot'])==farm.methods()[LABELS[i]]
                    assert mark(raw)==(r['offer'],bool(r['offer']) if i==1 else r['chosen'])
                else:
                    expected=farm.c.controller('order11',preference='keep') if dest==DEV else farm.c.controller('relief12',relief='keep')
                    assert cfg['bot']==expected and cfg['label']==('normal'if dest==DEV else 'original')
            for z,cert in [(r['old'],old),(r['alt'],archived if r['ran']else old)]:
                item=cert[z['tag']]
                assert z['sha']==item['sha256']and z['checksum']==item['checksum']and z['points']==PTS[z['result']]
                assert item['engine']==content['engine']and item['ticks']==round(z['seconds']*20)
                if r['ran'] and z is r['alt']:
                    assert z['result']==read(file(dest,j,1))['result']
            assert r['old']['result']==read(file(prior,j))['result']
    print('Route package sources, results and frozen labels verified',len(content['data']),flush=True)
def scores():
    comparison=read(TEST/'summary.json')
    for k,h in comparison['sources'].items():assert digest(TEST/(k+'.json'))==h
    rows=read(TEST/'samples.json')['rows']
    cases=read(TEST/'cases.json')
    key=farm.c.repeat.key
    assert len({key(q)for q in cases+read(DEV/'cases.json')})==768+1152
    net=bot.load_model(DEV/'network.json')
    assert report.checks(rows,cases,net)==comparison['audit']
    assert report.summary(rows,cases)==comparison['analysis']
    print('All three routes verified for',len(rows),'matches',flush=True)
def simulate(number,method):
    assert method in LABELS and 1<=number<=768
    j=number-1
    row=read(TEST/'samples.json')['rows'][j]
    source=report.result(row,method)
    with tempfile.TemporaryDirectory(dir=BASE) as tmp:
        config=read(TEST/'cases.json')[j]
        spec=farm.job(TEST,j,LABELS.index(method),boot.remap(config))
        spec['root']=tmp
        if isinstance(spec['rival'],dict)and spec['rival'].get('params',{}).get('folder'):
            legacy=Path(spec['rival']['params']['folder'])
            assert legacy.is_dir()and legacy.resolve().is_relative_to(BASE)
        game=lab.game(spec)
        q,flag=mark(game)
        assert q==row['offer']and flag==source['chosen']
        path=Path(tmp)/game['replay']
        stamp=dict(ticks=round(game['seconds']*20),checksum=game['checksum'],sha256=digest(path))
        result=farm.readout(game,path,q,flag,stamp)
        farm.same(source,result)
        print('Reproduced controller',number,method,result['checksum'],flush=True)
def movies():
    rows=read(TEST/'samples.json')['rows']
    before=read(TEST0/'verified.json')
    after=read(TEST/'verified.json')
    ticks=count=0
    for j,row in enumerate(rows):
        for i in [0]+([1]if row['ran']else[])+([2]if row['repeat']else[]):
            record=read(file(TEST if i else TEST0,j,i))
            target=BASE/'movies'/(tag(j,i)+'.tfr')
            receipt=(after if i else before)[tag(j,i)]
            score=farm.readout(record,target,row['offer'],i==1 and bool(row['offer'])or i==2 and row['chosen'],receipt)
            if i!=2:assert score==row['old'if not i else 'alt']
            else:farm.same(score,report.result(row,'adaptive'))
            cmd=[lab.EXE,'--verify-replay',target]
            result=json.loads(subprocess.run(cmd,capture_output=True,check=True,timeout=480).stdout)
            assert result['ok']and result['checksum']==score['checksum']and result['verified_ticks']==receipt['ticks']
            ticks+=receipt['ticks'];count+=1
            if count%250==0:print('Checked',count,flush=True)
    print('Checked all independent macro validation films',count,ticks,flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('mode',choices=['models','verify','match','scores'])
    p.add_argument('--number',type=int,default=1)
    p.add_argument('--arm',choices=LABELS,default='adaptive')
    args=p.parse_args()
    verify()
    if args.mode=='models':
        import coursetrain15
        coursetrain15.train(True)
    elif args.mode=='match':simulate(args.number,args.arm)
    else:
        scores()
        if args.mode=='verify':movies()
