"""Synchronized, seat-aware after-action views, generated only after verification."""
from pathlib import Path
import csv,os,sys,json,hashlib,re,zipfile,io
from concurrent.futures import ThreadPoolExecutor
from collections import Counter
from functools import lru_cache
import lab,films8 as view,pairs10
from chronoreport10 import FOLDER,WEB,read,save
from chronotest10 import ROOT,digest
OUT=FOLDER/'tactics'
TEMP=ROOT/'mosaic10'
LABELS={'Phoenix':'归潮 0.11.7','preview':'初测版','rc':'候选版','field':'野战版','patrol':'巡防版','flotilla':'中路试玩版',
        'off':'所有模型关闭','shipped:no-ppo':'只关主策略','shipped':'原完整策略','mainOnly':'只开主策略',
        'challenger':'本轮入选版','sameRules':'新规则配旧权重','sameRulesOff':'新规则全关模型',
        'nonNeural':'路线规则与线性评分','routeRules':'仅路线规则'}
FOCUS={'驻军与据点':'House','重工与科技':'Tank','矿线变化':'Hauler','海岸作战':'Lander','转胜':'MCV','失胜':'Scout'}
SCENARIOS={
    '驻军与据点':'先看中立楼房的控制权，再对照补给站归属。换到己方可见，观察侦察车何时第一次发现威胁。',
    '重工与科技':'在实际订单里找第一笔重工和研究投资。沿时间轴看第一辆坦克何时到位，窗口内有多少资源被留在生产队列。',
    '矿线变化':'高亮的是矿车。矿线面板只计入能从相邻画面确认的交矿。观察第一辆车停工后，哪里重新接上了收入。',
    '海岸作战':'比较海上单位、空军和沿海兵力的到场时间。切到对手可见，查看海面转移被察觉的时机。',
    '转胜':'开局相同，原先失利的分支在替换控制器后取胜。切换视野，再看双方何时发现彼此的主力。',
    '失胜':'即使已经取得局部优势，后续仍可能丢掉整局。沿时间轴对照哪一边先暴露了生产线。'}
FIRST=[
('chronicle10',58,'矿线能否保住','Hauler',[0,25,61,100,200,316],45,
 '双方各 4,000。第 61 秒，全关版已失去唯一的配车矿线。原完整策略在第 200 秒有两条配车矿线。下拉框里可以逐代切换到归潮和不同阶段的领航配置。'),
('chronicle10',52,'失去收入后卖楼','MCV',[0,25,67,108,170,234],60,
 '这里完整策略输掉了对局。第 67 秒先失去配车矿线，108 秒同一批卖掉兵营、电厂和四段围墙。比较两边之后能维持的生产。'),
('chronicle10/behind',8,'逆风先造什么','Factory',[0,55,70,93.5,128,182],65,
 '前 70 秒逐帧相同。接管之后，有的分支先付机场订单，有的先建重工。看第一架直升机何时投入战斗。'),
('chronicle10',54,'四千资金的持久战','Hauler',[0,60,128,245,329,340],310,
 '研究方在东侧。原完整策略第 329 秒再次下单精炼厂。到第 340 秒时有两座矿厂配了矿车。观察狭窄陆路的控制权。'),
('chronicle10',1,'高资金下的消耗战','Tank',[0,33,96,270,480,600],60,
 '同样的 44,115 开局，最初两辆坦克的订单时间相近。比较双方之后的重工产能、空军和实际到场的兵力。')]
def dumps(x):return json.dumps(x,ensure_ascii=False,allow_nan=False,separators=(',',':'))
@lru_cache(None)
def config(name):
    path=ROOT/name
    rows=read(path/'panel.json')['panel']
    methods=read(path/'methods.json')
    stamps=read(path/'verified.json')
    proof=read(path/'evidence.json')['schedule']
    assert proof['checked_replays']==len(stamps)==len(rows)*len(methods)
    if 'panel_sha256'in proof:assert proof['panel_sha256']==digest(path/'panel.json')
    return methods,rows,stamps
def source(name,k,j):
    columns,rows,seals=config(name)
    slot=f'v{columns.index(k):02}_{j:04}'
    path=ROOT/name/'films'/(slot+'.json')
    q=read(path)
    job=q['job']
    assert job['tag']==slot and job['label']==k and not job.get('rollout')
    assert all(job[key]==v for key,v in rows[j].items())
    film=path.parent/q['replay']
    assert digest(film)==seals[slot]['sha256'] and q['checksum']==seals[slot]['checksum']
    assert seals[slot]['engine']==digest(Path(lab.EXE))
    return q,film,rows[j]
def routes(name,idx):
    if name=='recheck10':
        return [('recheck10','off'),('factor10','mainOnly'),('recheck10','shipped:no-ppo'),('recheck10','shipped')]
    if name=='wiring10':
        return [('blind10','off'),('wiring10','routeRules'),('wiring10','nonNeural'),
                ('wiring10','shipped:no-ppo'),('blind10','shipped')]
    if name in ('blind10','ordercheck11'):return [(name,k)for k in config(name)[0]]
    if name in ('blind10/transfer','recovery10'):
        primary=[('blind10/transfer',k)for k in ('shipped','challenger')]
        if (ROOT/'recovery10/contrasts.json').exists():primary+=[('recovery10',k)for k in config('recovery10')[0]]
        return primary
    keys=config(name)[0] if idx==58 and name=='chronicle10'else ['flotilla','off','shipped:no-ppo','shipped']
    return [(name,k)for k in keys]
def useful(events,start,stop):
    keys=['occupied_seats','stations','worker_loss','workers','science','spot armor','spot gunship',
          'spot capital_ship','buy Factory','buy Airfield','buy Shipyard','ready Tank','ready Mariner','ready Gunship','ready Cruiser']
    found=sorted((events[k],k)for k in keys if k in events and start<=events[k]<stop)
    return dict((k,v)for v,k in found)
def group(title,topic,number,name,note,focus,custom=None):
    tests=routes(name,number)
    index=[k for s,k in tests]
    a='nonNeural'if name=='wiring10' else 'shipped' if name.startswith('blind') else 'off'
    b='challenger'if name.startswith('blind') else 'shipped'
    if name=='ordercheck11':a,b='original','conditional'
    if name=='recovery10':a,b='nonNeural','shipped'
    primary=[index.index(a),index.index(b)]
    j=number-1
    data=[source(s,k,j)for s,k in tests]
    p=data[0][-1]
    assert all(d[-1]==p for d in data)
    start=p.get('turnover',0)
    stop=min(data[v][0]['seconds']for v in primary)
    times=set([0,start])
    shots=[]
    for (folder,label),(q,film,_)in zip(tests,data):
        stem=(TEMP/'records'/(folder.replace('/','-')+'-'+label.replace(':','-')+f'-{number:04}')).relative_to(TEMP)
        q['replay']=str(film.resolve())
        save(TEMP/(str(stem)+'.json'),dumps(q).encode('utf8'))
        points=useful(pairs10.events(q,start,q['seconds']),start,q['seconds'])
        times.update(x for x in points.values() if x<stop)
        desc=pairs10.describe(dict(list(points.items())[:5]),p['f'])
        if desc:desc+='。'
        else:desc='当前一方未记录到所列的驻军、扩矿、接敌和重工节点。'
        shots.append([stem.as_posix(),LABELS[label],desc])
    if custom:steps,entry=custom
    else:
        marks=sorted(times)
        if len(marks)>6:marks=[marks[round(i*(len(marks)-1)/5)]for i in range(6)]
        steps=marks
        entry=max(0,start-5) if start else max(0,marks[min(1,len(marks)-1)]-4)
    return dict(films=shots,title=title,intro=note,focus=focus,jump=steps,default=primary,start=entry,
                stride=10,ore=True,official=True,panel=name,number=number,topic=topic,branches=index)
def matched_cases(name):
    if name=='wiring10':
        configs=config(name)
        assert configs[1]==config('blind10')[1]
        rows=[]
        for j,p in enumerate(configs[1]):
            # Keep selection independent of file order and wall-clock speed.
            first,second=[read(ROOT/r/'films'/f'v{config(r)[0].index(k):02}_{j:04}.json')for r,k in
                          [('wiring10','nonNeural'),('blind10','shipped')]]
            rows.append(pairs10.info(p,j,first,second))
        for item in pairs10.choices(rows,False):
            if item:yield name,item[1]['j']+1,item[0]
    else:
        folder='复测精选' if name=='recheck10'else '终测精选'
        for item in read(FOLDER/folder/'pairs.json'):
            yield ('blind10/transfer'if item['section']=='transfer'else name),item['number'],item['info']
def collections(stage):
    out=[]
    for name,num,title,focus,marks,entry,note in FIRST:
        out.append(group(f'首轮 {num:02} · '+title,'历代对照',num,name,note,focus,(marks,entry)))
    batches=[('recheck10','复测','主策略与辅助模型'),('blind10','盲测','续训挑战者'),('wiring10','隔离','保留路线和线性评分')]
    for study,short,heading in batches[:stage]:
        for name,num,title in matched_cases(study):
            lead=short
            if name.endswith('transfer'):
                lead='接手'
                focus='MCV'
                t=config(name)[1][num-1]['turnover']
                note=f'第 {t:g} 秒前的双方指令和资产相同。接手后两边都能重新决策。比较基地车去向、生产与选择交战的位置。'
            else:
                focus=FOCUS[title]
                note=SCENARIOS[title]
            if name=='recheck10' and num==199:
                note='两边都在第 22 秒驻军。原完整策略更早拿到补给站，却晚了约 33 秒才发现装甲单位。这一局先拿据点的一边输了。'
            if name=='wiring10':
                note='两边都保留基地车路线规则和线性海运评分。'+note
            out.append(group(f'{lead} {num:04} · {title}',heading,num,name,note,focus))
    if stage>=3 and (ROOT/'recovery10/contrasts.json').exists():
        taken={q['number']for q in out if q['panel']=='blind10/transfer'}
        for mode,title,sign in [('lead','领先时接管',-1),('behind','落后时接管',1)]:
            options=[]
            for i,q in enumerate(config('recovery10')[1]):
                if q['severity']!=mode or i+1 in taken:continue
                def status(path,label):
                    keys=config(path)[0]
                    z=read(ROOT/path/'films'/f'v{keys.index(label):02}_{i:04}.json')
                    return {'win':1,'draw':0,'loss':-1}[z['result']],z['checksum']
                a=status('recovery10','nonNeural')
                b=status('blind10/transfer','shipped')
                if a[1]==b[1]:continue
                options.append(((b[0]-a[0])*sign>0,abs(b[0]-a[0]),-i,q['turnover']))
            if options:
                _,_,m,t=max(options)
                note=f'到第 {t:g} 秒为止，双方状态与指令相同。初始两栏都启用路线复核与线性海运评分，右边多了原版神经网络。留意接管后的第一笔不同订单与扩建位置。'
                out.append(group(f'交接 {1-m:03} · '+title,'接管同一局势',1-m,'recovery10',note,'MCV'))
    return out

def compare(group):
    details=group['films']
    # Derive divergence from every 20 Hz checksum, not the browser's samples.
    history=[]
    sheets=[]
    initial=None
    for row in details:
        file=OUT/row['path']
        assert digest(file)==row['sha256'] and digest(OUT/'data'/(row['id']+'.js'))==row['frames_hash']
        states=[]
        with file.open('rb')as f:
            head=json.loads(next(f))
            original=[head[k]for k in ('config','initial','version','tick_rate')]
            if initial is None:initial=original
            assert initial==original and head['tick_rate']==20
            footer=None
            for line in f:
                r=json.loads(line)
                if 'end'in r:footer=r['end'];continue
                assert footer is None and r['tick']==len(states)
                # An elimination can end a two-tick request one frame early.
                assert len(r['states'])==16*min(r['ticks'],row['ticks']-r['tick'])
                states.extend(r['states'][i:i+16]for i in range(0,len(r['states']),16))
        # The referee separately identifies the game after the last recorded tick.
        assert len(states)==row['ticks']==footer['tick'] and footer['checksum']==row['checksum']
        history.append(states)
        accepted={}
        for t,k,c,*rest in row.get('receipts',[]):
            if c>0:accepted.setdefault(t,[]).append(k)
        sheets.append(accepted)
    table={}
    for i,a in enumerate(history):
        for j,b in enumerate(history[:i]):
            first=next(((h+1)/20 for h,(x,y)in enumerate(zip(a,b))if x!=y),None)
            earliest=min(len(a),len(b))/20
            start=details[i].get('turnover',0)
            assert first is None or start<first<=earliest
            # Simultaneous accepted paid orders are unordered multisets.
            left,right=sheets[i],sheets[j]
            cost=next((t for t in sorted(set(left)|set(right)) if start<=t<earliest and
                       Counter(left.get(t,[]))!=Counter(right.get(t,[]))),None)
            table[f'{j}/{i}']=[first,cost]
    group['forks']=table
def generate(out,chapters):
    html=(WEB/'index.html').read_text('utf8')
    html=re.sub(r'<script defer src="(ledger|results)\.js"></script>','',html)
    html=re.sub('<nav>.*?</nav>','<nav><a class="active" href="#compare">同步回放</a><a href="../scorecard.html">训练验收</a><a href="../chronicle.html">历史对局</a></nav>',html)
    html=html.replace('领航复盘','领航同局回放').replace('游戏目录里的 <code>arena/helm/films</code>','此页面旁的 <code>films</code> 目录')
    html=html.replace('图中的位置取整，数据点之间不推演战斗。','地图每半秒取样，画面之间不推演战斗。首次分歧按原片每秒 20 帧的状态校验值计算。订单只统计成功支付的生产与建筑，比较同一时刻的种类和数量。')
    html=html.replace('<div class="marks">','<div id="forks" hidden></div><div class="marks">')
    source=(WEB/'review.js').read_text('utf8')
    source=re.sub(r'^const chapters=.*$','const chapters='+dumps(chapters)+';',source,flags=re.M)
    source=source.replace('请保留完整的 arena/helm 文件夹','请保留完整的 tactics 文件夹').replace("['score','training'].includes(id)?id:'compare'","'compare'")
    source=source.replace("function context(){",DISPLAY+"\nfunction context(){\n  forks();")
    source=source.replace('const names = {','const names = '+dumps(OPPONENTS)[:-1]+',')
    source=source.replace('const names={','const names='+dumps(OPPONENTS)[:-1]+',')
    assert 'const chapters='+dumps(chapters) in source and 'forks();'in source
    save(out/'review.js',source.encode('utf8'))
    save(out/'chart.css',(WEB/'chart.css').read_bytes()+CSS.encode('utf8'))
    save(out/'index.html',html.encode('utf8'))

OPPONENTS={'outpost':'前哨控制','impossible_full':'不可能 · 全力','impossible_attack':'不可能 · 强攻','Nomad':'游牧陪练','Phoenix':'归潮','Breaker':'破阵',
    'flotilla':'中路试玩版','patrol':'巡防版','field':'野战版','ambush':'诱敌伏击','rotate':'轮换扰矿','blackout':'断电突袭',
    'battery':'远程驻军','pivot':'转型攻势','coast':'海岸机动','town':'驻军抢楼','raider':'袭矿小队','builder':'建设变体','opening':'开局变化',
    'maneuver':'机动部队',**{'blind'+str(i):'未见对手 '+str(i+1) for i in range(4)}}
CSS="""
#forks:not([hidden]){display:flex;flex-wrap:wrap;gap:8px 14px;padding:9px 0 3px;align-items:center;color:#bdd0d7;font-size:12px}
#forks button{font-size:12px;min-height:30px;height:auto;line-height:1.35;padding:6px 11px;border-color:#326966;color:#85e4d2}
#forks span:last-child{color:#9db4bc}
.lead h1{font-size:clamp(18px,2.25vw,31px)}
#intro{max-width:820px}
@media(max-width:510px){#forks:not([hidden]){gap:5px}#forks button{font-size:11px;padding:5px 8px}}
@media (max-width:760px){
  #compare .transport{display:contents}
  #compare .line1{position:sticky;bottom:0;z-index:5;background:#10212e;border:1px solid #304758;border-radius:9px;box-shadow:0 -4px 12px #08131a52;padding:8px}
  #compare .line1 #seek{margin:3px 0 0;flex:1 0 100%}
  #compare .line1 #end{display:none}
  #compare .line1 #rate{margin-left:auto;min-width:62px}
  #compare .marks{margin:8px 0}
  #compare #forks:not([hidden]){margin-top:5px}
}
"""
DISPLAY="""
function forks(){
  const slot=$('#forks');
  slot.replaceChildren();
  slot.hidden=store.pov!==0;
  if(slot.hidden)return;
  const key=store.choices.slice().sort((a,b)=>a-b).join('/');
  const moments=group().forks[key],note=document.createElement('span');
  const label=(t)=>clock(t)+' · '+pad(Math.round((t%1)*20))+' 帧';
  for(const [i,t]of moments.entries()){
    if(t===null)continue;
    const btn=button((i?'首笔不同订单　':'首次状态不同　')+label(t),Math.max(0,t-2));
    btn.title='跳到分歧前两秒，按播放对照';
    slot.append(btn);
  }
  note.textContent=moments[0]===null?'两个分支在共同在场时段的逐帧状态一致。':
    moments[1]===null?'共同时间内，成功付费的订单种类和数量一致。':'每秒 20 帧。点选时间可跳到分歧前 2 秒。';
  slot.append(note);
}
"""

def build(stage,*,custom=None):
    TEMP.mkdir(exist_ok=True,parents=True)
    view.RUN=TEMP
    view.OUTPUT=OUT
    cases=collections(stage) if custom is None else custom
    indexes={}
    jobs=[]
    for i,g in enumerate(cases):
        if i==0 or cases[i-1]['topic']!=g['topic']:indexes[str(i+1)]=g['topic']
        for j,film in enumerate(g['films']):jobs.append((i,j,film))
    workers=min(6,int(os.getenv('TF_WORKERS',2)))
    def extract(task):
        record=view.take(task,10,False,True)
        view.enrich(record,OUT)
        return record
    with ThreadPoolExecutor(max_workers=workers)as pool:
        films=list(pool.map(extract,jobs))
    table=io.StringIO(newline='')
    writer=csv.writer(table)
    writer.writerow(['group','theme','sample','case','arm','id','file','seconds','result','starting_cash','faction','side','ticks','sha256'])
    for i,g in enumerate(cases):
        g['films'],films=films[:len(g['films'])],films[len(g['films']):]
        compare(g)
        for k,f in zip(g['branches'],g['films']):
            writer.writerow([i+1,g['title'],g['panel'],g['number'],k,f['id'],f['path'],f['ticks']/20,f['score'],f['cash'],
                             f['ef']if f['side']else f['f'],f['side'],f['ticks'],f['sha256']])
    assert not films
    framebook=view.maps()
    framebook['groups']=cases
    save(OUT/'选择清单.csv',table.getvalue().encode('utf-8-sig'))
    save(OUT/'details.js',('window.FILMS='+dumps(framebook)+';\n').encode('utf8'))
    generate(OUT,indexes)
    print('Synchronized maps',len(cases),'cases',len(jobs),'verified films',sum(f['ticks']for g in cases for f in g['films']),flush=True)
def package():
    dest=FOLDER/'同步战术回放.zip'
    tmp=dest.with_suffix('.zip.part')
    candidates=['scorecard.html','scorecard.css','scorecard.js','scores10.js','chronicle.html','chronicle.css','chronicle.js','history10.js']
    pages=[FOLDER/v for v in candidates]
    pages+=[OUT/v for v in ['details.js','review.js','chart.css','index.html','选择清单.csv']]
    study=json.loads((OUT/'details.js').read_text('utf8').partition('=')[2].rsplit(';',1)[0])
    for g in study['groups']:
        for meta in g['films']:
            src=OUT/meta['path']
            js=OUT/'data'/(meta['id']+'.js')
            assert digest(src)==meta['sha256'] and digest(js)==meta['frames_hash']
            pages.extend([src,js])
    assert len(set(pages))==len(pages)
    with zipfile.ZipFile(tmp,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=3)as z:
        for file in pages:
            assert file.is_file() and not file.is_symlink()
            z.write(file,file.relative_to(FOLDER).as_posix())
        z.writestr('说明.txt','解压后打开 tactics/index.html 看同步战术图，打开 scorecard.html 查看分组实测。tactics/films 下的完整 .tfr 可在游戏中回放。历代批次的全体录像需另取对应压缩包。'.encode('utf8'))
    with zipfile.ZipFile(tmp)as z:assert z.testzip()is None
    tmp.replace(dest)
    print('Portable map viewer',dest.stat().st_size,digest(dest),flush=True)
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and __debug__
    if sys.argv[1]=='package':package()
    else:build(int(sys.argv[1]))
