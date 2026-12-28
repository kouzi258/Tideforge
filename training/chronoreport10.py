"""Build the offline, compact history and a public archive of checked games.
No game is run here. Inputs are the three fixed paired tournament directories.
"""
from pathlib import Path
import csv,json,io,hashlib,zipfile,shutil,os,argparse
import proof10
HERE=Path(__file__).resolve().parent
BASE=HERE.parent
ROOT=HERE/'runs/chronicle10'
WEB=BASE/'arena/helm'
FOLDER=BASE.parent/'铸潮-领航-同局验证'
STUDIES=(('history',ROOT),('lead',ROOT/'lead'),('behind',ROOT/'behind'))
def read(path):return json.loads(path.read_bytes())
def save(dest,src):
    dest.parent.mkdir(exist_ok=True,parents=True)
    tmp=dest.with_suffix(dest.suffix+'.part')
    tmp.write_bytes(src)
    tmp.replace(dest)
def text(path,obj):save(path,(json.dumps(obj,ensure_ascii=False,separators=(',',':'),allow_nan=False)+'\n').encode('utf8'))
def clip(q):
    start=q['job'].get('turnover',0)
    groups=q.get('strategy',[])
    first=lambda k:next((t for t,kind,cost in q['training']if kind==k and cost),None)
    events=[(t,typ)for t,typ,c in q['training']if c]
    choices=[(x[0],x[2])for x in groups if len(x)>2 and x[1]=='decision' and isinstance(x[2],str)]
    assert all(t>=start for t,k in events)
    inherited=q['handoff'][1][0] if start else 0
    brief=dict(r=q['result'],h=q['checksum'],t=q['seconds'],money=q['earned'][0],
               enemy=q['earned'][1],orders=events,plan=choices,
               actual=max((x[1][2]for x in q['curve'] if x[0]>=start),default=None),
               taken=q['earned'][0]-inherited,
               scouts=q['intel'].get('recon_legs',0),sells=sum(int(bool(x[4]))for x in q['sales'] if x[0]>=start),
               kills=q['kills'],errors=sum(q['bad'].values()),ready=len(q['commissioned']),
               factory=first('Factory'),tank=first('Tank'),tech=first('Academy'),air=first('Airfield'))
    # Only compare simultaneously observed economic curves after both seats
    # submit their orders. Never invent missing information in native games.
    c=[(t,a[0]-inherited,a[1],a[2])for t,a,b in q['curve']if t>=start]
    brief['curve']=[v for j,v in enumerate(c)if j in (0,len(c)-1) or v[0]%10==0]
    return brief
def audit(root,label,partial=False):
    original=methods=read(root/'methods.json')
    panel=read(root/'panel.json')['panel']
    if partial:
        methods=[m for i,m in enumerate(methods) if len(list((root/'films').glob(f'v{i:02}_*.json')))==len(panel)]
    checks=None if partial else root/'verified.json'
    report=proof10.read_panel(root,methods,['map','f','cash_band','other'],checks,not partial)
    if not partial:text(root/'evidence.json',report)
    rows=[]
    for j,q in enumerate(panel):
        row={k:q[k]for k in ('map','cash','other','side','f','ef')}
        row.update(number=j+1,turn=q.get('turnover'),stages=[])
        for m in methods:
            i=original.index(m)
            game=read(root/'films'/f'v{i:02}_{j:04}.json')
            assert game['job']['label']==m
            row['stages'].append(clip(game))
        rows.append(row)
    print(label,len(rows),len(methods),'primary',str(report['network'])[:298],flush=True)
    return dict(label=label,methods=methods,rows=rows,totals=report['overall'],engine=report['schedule']['verification_engine'],
                checked=report['schedule']['checked_replays'],primary=report['network'])
def timeline(quick=False):
    goods=[audit(root,label,quick)for label,root in (STUDIES[:1]if quick else STUDIES)]
    units={f:{q['kind']:q['name']for q in read(BASE/'arena/data'/f'{f}.json')} for f in ('seawall','gale')}
    data=dict(studies=goods,units=units,demo=quick)
    if not quick:
        data['probe']=read(ROOT/'effect.json')
        assert len({s['engine']for s in goods})==1
    js='window.CHRONICLE='+json.dumps(data,ensure_ascii=False,allow_nan=False,separators=(',',':'))+';\n'
    dst=BASE/'build/study10' if quick else WEB
    save(dst/'history10.js',js.encode('utf8'))
    if not quick:
        for f in ['chronicle.html','chronicle.js','chronicle.css','history10.js']:
            save(FOLDER/f,(WEB/f).read_bytes())
    else:
        for f in ['chronicle.html','chronicle.js','chronicle.css']:
            if (WEB/f).exists():save(dst/f,(WEB/f).read_bytes())
def export():
    csvbuf=io.StringIO(newline='')
    path=FOLDER/'对照录像与逐局数据.zip'
    temp=path.with_suffix('.zip.part')
    count=ticks=0
    with zipfile.ZipFile(temp,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=3,allowZip64=True)as z:
        for label,d in STUDIES:
            methods=read(d/'methods.json')
            meta=read(d/'verified.json')
            cases=read(d/'panel.json')['panel']
            z.write(d/'evidence.json',label+'/evidence.json')
            z.write(d/'methods.json',label+'/methods.json')
            z.write(d/'verified.json',label+'/verified.json')
            if label!='history':z.write(d/'prefix_check.json',label+'/prefix_check.json')
            for j,item in enumerate(cases):
                for i,player in enumerate(methods):
                    key=f'v{i:02}_{j:04}'
                    g=read(d/'films'/(key+'.json'))
                    done=meta[key]
                    name=f'{label}/{j+1:03}/v{i:02}.tfr'
                    blob=(d/'films'/g['replay']).read_bytes()
                    assert hashlib.sha256(blob).hexdigest()==done['sha256']
                    assert g['checksum']==done['checksum'] and round(g['seconds']*20)==done['ticks']
                    z.writestr(name,blob)
                    entry=dict(group=label,number=j+1,branch=i,player=player,challenger=item['other'],
                          side=item['side'],map=item['map'],f=item['f'],ef=item['ef'],cash=item['cash'],
                          tick_step=g['job']['ticks'],turnover=item.get('turnover',''),
                          status=g['result'],duration=g['seconds'],earned=g['earned'][0],against=g['earned'][1],
                          after_income=g['earned'][0]-(g['handoff'][1][0] if g.get('handoff') else 0),
                          kills=g['kills'][0],losses=g['kills'][1],path=name,**done)
                    if not count:
                        writer=csv.DictWriter(csvbuf,list(entry))
                        writer.writeheader()
                    writer.writerow(entry)
                    count+=1
                    ticks+=done['ticks']
        records=csvbuf.getvalue().encode('utf-8-sig')
        z.writestr('matches.csv',records)
        for rel in ('PLAN_10.md','PROOF_10.md','proof10.py','chronicle10.py','chronotest10.py','turn10.py','network_probe10.py'):
            z.write(HERE/rel,'sources/'+rel)
        z.write(ROOT/'lock.json','history/lock.json')
        z.write(ROOT/'supplement.json','history/supplement.json')
        sources={**{k+'.py':v for k,v in read(ROOT/'lock.json')['code'].items()},
                 **read(ROOT/'supplement.json')['source']}
        for rel,signature in sources.items():
            assert hashlib.sha256((HERE/rel).read_bytes()).hexdigest()==signature
            if 'sources/'+rel not in z.namelist():z.write(HERE/rel,'sources/'+rel)
        for name in ('lead','behind'):
            for rel in ('panel.json','origin.json'):
                z.write(ROOT/name/rel,name+'/'+rel)
        z.write(ROOT/'effect.json','history/effect.json')
        z.write(ROOT/'panel.json','history/panel.json')
        for branch in read(ROOT/'lock.json')['archives']:
            for f in sorted((ROOT/'players'/branch).glob('*.py')):
                z.write(f,'history/players/'+branch+'/'+f.name)
        for f in sorted((BASE/'arena/bots').glob('*.py')):
            assert read(ROOT/'lock.json')['bots'][f.name]==hashlib.sha256(f.read_bytes()).hexdigest()
            z.write(f,'history/players/shipped/'+f.name)
        z.writestr('README.md',f"""# 领航的同局对照

内含 {count} 场同局对照录像，共 {ticks} 帧。游戏主菜单选「对局回放」，从解压后的目录打开 .tfr 文件。只比较同组、同编号的对局。history 是正常开局。lead 和 behind 在相同前缀后换人，具体秒数见 matches.csv。收入与击杀均为整局，after_income 单列接手后本方总收入。每组的版本编号可查 methods.json。完整统计见对应目录的 evidence.json。实际身份看 player，胜负按该版本所在席位记录。

历史版本与本轮三个版本的脚本在 history/players 内。off 使用 shipped 的代码并设置 model='off'，shipped:no-ppo 使用 shipped 并设置 tactics=False。训练代码仅作记录，复核对战需用同版本的完整源码或游戏。规划与边界见 sources/PLAN_10.md 和 sources/PROOF_10.md。所有录像均由程序生成。
""".encode('utf8'))
    with zipfile.ZipFile(temp)as z:
        assert z.testzip()is None and len(z.namelist())==len(set(z.namelist()))
        assert len([p for p in z.namelist() if p.endswith('.tfr')])==count
    temp.replace(path)
    save(FOLDER/'matches.csv',records)
    for label,d in STUDIES:save(FOLDER/(label+'-proof.json'),(d/'evidence.json').read_bytes())
    print('Exported',count,ticks,path.stat().st_size,flush=True)
if __name__=='__main__':
    if os.getenv('TF_QUIET')!='1' or not __debug__:raise RuntimeError('Use quiet8.py')
    ap=argparse.ArgumentParser()
    ap.add_argument('--quick',action='store_true')
    ap.add_argument('--archive',action='store_true')
    args=ap.parse_args()
    timeline(args.quick)
    if args.archive and not args.quick:export()
