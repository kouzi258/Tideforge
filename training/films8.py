"""Deterministic playback exports for the local, offline tactical review.

The browser only receives downsampled post-match data. Production playback
remains the .tfr file with its full frame checksums. Never import this in a bot.
"""
import os,sys,json,subprocess,math,hashlib,shutil,argparse
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import lab
from lab import tf
from orelog8 import OreLog

# Intent comes from this seat's own decision log. Confirmed refinery
# ownership and deliveries are a separate series taken from the replay.
LAND_EVENTS=frozenset("""
crossing-patrol crossing-held crossing-denied leave-post go-around wing-relief
screen-pad ground-order flank-survey worker-outside inner-worker open-lane
last-drill restart-drill protect-pad outside-arc covered-engineer survey-behind-line
delay-survey turn-to-mine escort-truck gatehouse door-watch
""".split())

RUN=lab.HERE/'runs'
OUTPUT=lab.ARENA/'helm'
CATEGORIES=[
 dict(title='运兵船与第二战线',intro='同一张双岬海峡，岚翼对不放水的 AI，双方各 19,350。这里强制指定首选的海上任务，用来观察一艘船怎样改变两条战线。对手会根据每个分支的战况正常回应。',jump=[44,74,96,149,260,429],default=[0,1],focus='Lander',films=[
 ('coastal8/films/f08_2','空船佯攻','1 分 36 秒，敌军两名火箭兵接到攻击空船的命令。看清岸防后，注意正面部队能否赶上。'),
 ('coastal8/films/f08_4','海岛中转','第 73 秒，三人上岛。第 95 秒开始离岛，约 149 秒在另一侧登陆。中转让登陆时间更难猜，也会耽搁火力。'),
 ('coastal8/films/f08_3','直接登陆','直接把增援送向另一岸。比较上岸时间、敌方火力和主战线剩余兵力。'),
 ('coastal8/films/f08_1','沿岸侦察','沿岸巡航的船为后续部队寻找目标。切到己方视野，查看哪些建筑和单位已被发现。'),
 ('coastal8/films/f08_0','保留预算','不安排渡海任务。看省下来的预算用在什么地方。这局到 610 秒仍未决出胜负。')]),
 dict(title='当登陆反而坏事',intro='双方各 12,750，海堤对破阵。配对试验也保留失败分支。判断分兵是否值得，看主攻还剩多少力量，也看对面有没有可打的目标。',jump=[18,56,90,156,188,320],default=[0,1],focus='Lander',films=[
 ('coastal8/films/f01_0','集中进攻','保留造船和上船的资源，188 秒结束。'),
 ('coastal8/films/f01_3','抽兵渡海','主动安排登陆后，主攻与海路各自承压。这组落败，不能据单局推断所有登陆的收益。')]),
 dict(title='基地车绕海袭矿',intro='双方各 4,000。敌方基地车没有在出生点展开。比较收到同一次早期情报后，三种回防幅度怎样改变矿区与前线。',jump=[24,65,92,140,159,236],default=[0,1],focus='MCV',films=[
 ('intercept/films/v01_0001','小队截击','约 24 秒，根据连续位置识别来向，先抽小队回防。约 140 秒和 159 秒，工程师接到夺取电厂和精炼厂的命令。'),
 ('intercept/films/v00_0001','等到近身','只保留原来的近身防御。矿区遇袭后观察兵营出口、矿车和指挥部的变化。'),
 ('intercept/films/v03_0001','大队回撤','更积极地召回部队。它减少了前线可用的兵力，最终失利。')]),
 dict(title='五万资金的机会成本',intro='断潮湾，海堤对不放水的 AI。手里有钱，能否及时把钱转化为战斗力还取决于建造能力。比较过早收车与优先打开第二条生产线。',jump=[15,32,55,85,150,211],default=[0,1],focus='MCV',films=[
 ('capital/films/v03_0005','先出重工','保住建造能力，优先投入重工，再利用装甲和航空生产。'),
 ('capital/films/v00_0005','沿用原计划','允许早期收车出击。留意银行余额与可以实际使用的生产设施。'),
 ('capital/films/v02_0005','先出机场','以航空线开局。另一种胜法，换一个开局资金未必同样有效。')]),
 dict(title='抢矿与情报更新',intro='侦察需要持续复查。两组开发迭代分别从相同开局出发。代码包含多处变化，不能把结果归因于一条指令。',jump=[24,56,92,158,240,279],default=[0,1],focus='Scout',films=[
 ('proof12/films/v01_0009','四千 · 减少反复改令','调整侦察车与其他指令的优先级。与旧分支对照，看实际推进速度。'),
 ('proof10/films/v04_0009','四千 · 改进前','近距离接战和远程侦察互相打断。到 680 秒还没有完成清场。')]),
 dict(title='侦察车该打谁',intro='断潮湾，双方 6,180。记得侦察到的矿车并保留接触，还是回头寻找正在移动的基地车？下面三局都是开发中的策略。',jump=[15,24,46,71,100,120],default=[0,1],focus='Scout',films=[
 ('proof14/films/v01_0010','保留接触','维持对矿区目标的压力，约 108 秒取胜。'),
 ('proof9/films/v00_0010','早期版本','保留的一局真实失败。看双方开局向哪儿分兵。'),
 ('proof12/films/v00_0010','回归失败','转移侦察目标后，错过了早期压制的窗口。')]),
 dict(title='接手逆风残局',intro='这里是训练样本。169 秒前沿用同一份真实败局的指令和迷雾。到交接点时，己方战斗单位折算价值约 2,248，对手约 4,710。此后双方重新决策。',jump=[120,169,220,330,448,519],default=[0,1],focus='MCV',films=[
 ('bridge8/films/v01_0013','早期网络接手','训练期的网络在同一残局中翻盘。只用于说明可能的逆转路径。'),
 ('bridge8/films/v00_0013','规则版接手','交接前的模拟逐帧一致。对比交接后的生产、侦察和交战位置。')]),
 dict(title='空船与满载的可见信息',intro='控制实验。用相同的船靠近敌岸，分别空载和满载。切换至对手视野，靠近时只能看见船体。演练用来检查信息边界，不计胜负。',jump=[45,76,94,107,123,163],default=[0,1],focus='Lander',drill=True,films=[
 ('boats3/strait_seawall_feint','空船','接近岸边时，目标观察者无法直接读取载员。'),
 ('boats3/strait_seawall_land','满载','船内装载步兵和坦克。敌人要等卸载后见到乘员，才能确认威胁。'),
 ('boats3/strait_seawall_island','中途岛','卸载、等待、重新登船、再次登陆。')]),
]
CATEGORIES.extend([
 dict(title='把指挥部搬到对手身边',intro='双岬海峡，双方 5,649，岚翼对不可能强攻。前 25 秒相同。分出三条路线，比较留在原地、收车绕海和在中场重新展开。',jump=[25,59,96,102,122,149],default=[0,1],focus='MCV',films=[
 ('passage/films/n0014_4','绕海穿插','25 秒收车，102 秒对矿车下达碾压指令，122 秒在对方附近重新展开。建造能力也到了前线。'),
 ('passage/films/n0014_0','照常发展','沿用原有的防御决策，没有下达这次主动转移。到 570 秒仍未决出胜负。'),
 ('passage/films/n0014_5','抢占中场','同在 25 秒主动转移，约 59 秒在中场重新展开，约 148 秒获胜。')]),
 dict(title='绕海也有代价',intro='断潮湾，双方 12,037，岚翼对不可能全力。这次直接开车出发，家里还没有任何生产设施。看看残血归来的基地车有没有时间把资金用出去。',jump=[6,18,30,51,64,89],default=[0,1],focus='MCV',films=[
 ('passage/films/n0012_4','开局就渡海','基地车连续尝试碾压步兵，65.5 秒展开时只剩 114 点耐久，随后战败。'),
 ('passage/films/n0012_0','先建生产线','原地展开，约 90 秒获胜。'),
 ('passage/films/n0012_5','向前展开','18 秒完成前移部署，打开一处新阵地。这条路线也能取胜。')])
])
def read(f):
    return json.loads(f.read_text('utf8'))
def write(f,data):
    f.parent.mkdir(exist_ok=True,parents=True)
    f.write_text(json.dumps(data,ensure_ascii=False,allow_nan=False,separators=(',',':')),encoding='utf8')
def hashfile(f):
    return hashlib.sha256(f.read_bytes()).hexdigest()
def check(file,meta):
    r=subprocess.run([lab.EXE,'--verify-replay',file],capture_output=True,timeout=200)
    if r.returncode:raise ValueError((file,r.stdout[-200:],r.stderr[-300:]))
    q=json.loads(r.stdout)
    if not (q['ok'] and q['tick']==q['verified_ticks'] and q['checksum']==meta['checksum']):raise ValueError(file)
    if 'job' in meta:
        w=q['winner']
        outcome='draw' if w not in (0,1) else 'win' if w==meta['job']['side'] else 'loss'
        assert outcome==meta['result'],(file,outcome,meta['result'])
        assert abs(q['tick']/20-meta['seconds'])<.051
    return dict(checksum=q['checksum'],ticks=q['verified_ticks'],sha256=hashfile(file))

KINDS=list(tf.roster('seawall'))+['House','Station']
def point(v):
    return [round(v['at'][0]),round(v['at'][1])]
def stage(u,side,precise=False):
    flags=int(0 in u['visible_to'])+2*int(1 in u['visible_to'])+4*int(bool(u.get('engaged')))+8*int(bool(u.get('keeps_in_play')))
    n=len(u.get('passengers',[]))
    if u['kind']=='Station':
        n={'supply':1,'hospital':2,'workshop':3}.get(u.get('service'),0)
    if u.get('anchored'):n=1
    pos=([round(x,2) for x in u['at']] if precise else point(u))
    return [u['id'],KINDS.index(u['kind']),u['side'],*pos,flags,round(20*u['hp']/max(1,u['max_hp'])),n]
def sample(v,close=False):
    command=[]
    for side in v['sides']:
        e=side['economy']
        command.append([e['cash'],e['earned'],e['kills'],e['losses'],side['technology'],
                        sum(1 for u in v['units'] if u.get('keeps_in_play') and u['side']==side['side']),
                        sum(1 for u in v['units'] if u['kind']=='Refinery' and u['side']==side['side'] and u.get('worker')),
                        [[KINDS.index(u['kind']),*point(u)]for u in side.get('last_seen_buildings',[]) if u['kind'] in KINDS]])
    actors=[stage(u,u['side'],close) for u in v['units'] if not u.get('aboard')]
    row=[v['seconds'],command,actors]
    if close:
        # Only the post-game spectator can display this information. The
        # bot API never includes exact endpoints, ids or flight times.
        row.append([[*sh['start'],*sh['end'],round(sh['time'],2),round(sh['flight'],3),round(sh['radius'],2)]
                    for sh in v['shots'] if sh['radius']>0 and sh['flight']>0])
    return row
def local_tracks(file,seat,estimate=False):
    """Decode each seat's decisions separately. No spectator endpoints enter its view."""
    from evasion import project
    frames={}
    with subprocess.Popen([lab.EXE,'--replay-data',file,('blue','red')[seat]],stdout=subprocess.PIPE)as proc:
        for line in proc.stdout:
            state=json.loads(line)['observation']
            contacts=[]
            for shot in state.get('trails',()):
                if not shot['samples']:continue
                estimate_hit=project(shot) if estimate else None
                guess=None
                if estimate_hit:
                    point,flight,reach,_=estimate_hit
                    guess=[round(x,3) for x in (*point,flight,reach)]
                contacts.append([shot['samples'],guess])
            if contacts:frames[str(state['tick'])]=contacts
    if proc.returncode:raise RuntimeError(('local contacts',file,seat))
    return frames

def take(info,stride,observe=False,ore=False):
    idx,n,entry=info
    rel,title,caption=entry
    ident='g%02d-%02d'%(idx+1,n+1)
    manifest=RUN/(rel+'.json')
    q=read(manifest)
    file=manifest.parent/q['replay']
    j=q.get('job',{})
    src=OUTPUT/'films'/(ident+'.tfr')
    record=OUTPUT/'data'/(ident+'.js')
    cache=RUN/'review'/(ident+'.json')
    with file.open('r',encoding='utf8')as f:header=json.loads(next(f))
    cfg=header['config']
    meta=dict(id=ident,title=title,caption=caption,source=rel,side=j.get('side',0),opponent=j.get('other','training'),
              f=cfg['faction'],ef=cfg['enemy_faction'],cash=cfg.get('starting_cash',4000),map=cfg['map'],
              score=q.get('result','drill'),stride=stride,path='films/'+src.name,step=j.get('ticks',10),
              source_hash=hashfile(manifest),blitz=bool(cfg.get('blitz',False)))
    if q.get('impacts') and 'shots' in q:meta['score']='drill'
    if 'worker_loss' in q:meta['score']='drill'
    if cache.exists() and record.exists() and src.exists():
        last=read(cache)
        if (last.get('format')==6 and bool(last.get('ore'))==ore and bool(last.get('trails'))==observe and all(last[k]==v for k,v in meta.items()) and last['sha256']==hashfile(src)==hashfile(file)
              and last['frames_hash']==hashfile(record) and last.get('engine')==hashfile(Path(lab.EXE))):return last
    result=check(file,q)
    src.parent.mkdir(exist_ok=True,parents=True)
    shutil.copyfile(file,src)
    record.parent.mkdir(exist_ok=True,parents=True)
    frames=[]
    mines=OreLog(meta['side'],read(lab.ARENA/'data'/(meta['map']+'.json'))) if ore else None
    with subprocess.Popen([lab.EXE,'--replay-data',file,'world',str(stride)],stdout=subprocess.PIPE)as proc:
        for line in proc.stdout:
            v=json.loads(line)
            if v.get('type')=='frame':
                if mines:mines.observe(v)
                frames.append(sample(v,stride<=10))
    if proc.returncode or abs(frames[-1][0]*20-result['ticks'])>.1:raise RuntimeError(file)
    events=[r for r in q.get('transport',[]) if r[1] in ('intent','option','sail','loaded','board','landed','island-cache','leave-island','signal','approach','beach-contact','sail-light')]
    events+=[r for r in q.get('strategy',[]) if r[1].startswith('mcv-') or r[1].startswith('budget-') or r[1] in ('mine-guard','seal-start','seal-line','sealed','breach','decision','gate','evacuate','build','dodge','return-to-mine','sell-withdraw','sell-convert','move-yard','reserve-on','allocation','prospector','navy','opening-lane','opening-cancel','link-start','link-live')]
    events+=[r for r in q.get('intelligence',[]) if r[1] in LAND_EVENTS or r[1] in ('intercept','occupy','answer','dispatch','salvo','save','assault','beacon-online','sortie','scan','inspect','inspect-end','radar-order','wing-order')]
    from collections import Counter
    for pair,n in Counter((r[0],r[1])for r in q.get('fire_steps',[])).items():
        events.append([*pair,n])
    if q.get('first_trail')!=None:events.append([q['first_trail'],'trail'])
    if q.get('first_gun')!=None:events.append([q['first_gun'],'gun-seen'])
    if q.get('worker_loss')!=None:events.append([q['worker_loss'],'miner-lost'])
    if 'impacts' in q and 'shots' in q:
        for t,n,hp in q['impacts']:events.append([t,'strength',n,hp])
    blob=dict(frames=frames,events=sorted(events,key=lambda v:v[0]))
    if mines:
        blob['ores']=mines.data()
        meta['ore']=True
    if 'impacts' in q and 'shots' in q:
        blob['strength']=q['impacts']
        pov=meta['side']
        blob['eyes']=[local_tracks(file,s,s==pov and bool(j['mode'] & 1)) for s in (0,1)]
        incoming=[int(t) for t in blob['eyes'][pov] if int(t)>=640]
        assert q['first_trail']==(min(incoming)/20 if incoming else None),ident
    if observe:
        # Only the seat that made these decisions gets a predicted landing
        # point. No exact endpoints from the global movie enter this view.
        blob['eyes']=[local_tracks(file,s,s==meta['side'])for s in (0,1)]
        meta['trails']=True
    if 'worker_loss' in q:blob['wall_cost']=q['cost']
    record.write_text("window.TRACKS["+json.dumps(ident)+"]="+json.dumps(blob,separators=(',',':'),ensure_ascii=False,allow_nan=False)+";\n",encoding='utf8')
    meta.update(**result,frames_hash=hashfile(record),frames=len(frames),format=6,engine=hashfile(Path(lab.EXE)))
    write(cache,meta)
    print(ident,title,len(frames),result['ticks'],flush=True)
    return meta

def maps():
    pack={}
    for key in ['bay','strait']:
        g=read(lab.ARENA/'data'/(key+'-grid.json'))
        m=read(lab.ARENA/'data'/(key+'.json'))
        pack[key]=dict(terrain=g['terrain'],origin=g['origin'],width=g['width'],height=g['height'],
                mines=[[*point(a),int(a['sea'])] for a in m['mines']],bases=m['bases'])
    names={}
    for side in ['seawall','gale']:
        names[side]=[tf.roster(side)[k]['name']for k in KINDS[:-2]]+['中立建筑','设施']
    return dict(world=pack,names=names,kinds=KINDS)

def receipts(file,f,side):
    # Tally accepted queue entries from the actual movie. Cancellation and
    # resale are separate operations, so these are gross order values.
    orders=[]
    roster=tf.roster(f)
    prefix='enemy_' if side else ''
    with file.open('r',encoding='utf8') as stream:
        header=json.loads(next(stream))
        if header['config'].get('blitz'):return orders
        for line in stream:
            row=json.loads(line)
            if 'tick' not in row:continue
            for action,result in zip(row.get(prefix+'actions') or [],row.get(prefix+'results') or []):
                if not result.get('ok') or action['cmd']!='train':continue
                name=action['kind']
                what=roster[name]
                kind='basic' if name in ('Rocket','Rifle') else 'infrastructure' if (
                    name in ('Engineer','Hauler','MCV') or what['class']=='building') else what['class']
                orders.append([row['tick']/header['tick_rate'],KINDS.index(name),what['cost'],kind])
    return orders

def enrich(meta,root=OUTPUT):
    if meta['score']=='drill' or meta.get('blitz'):return
    f=meta['ef'] if meta['side'] else meta['f']
    meta['receipts']=receipts(root/meta['path'],f,meta['side'])
    q=read(RUN/(meta['source']+'.json'))
    start=q.get('job',{}).get('turnover',0)
    if q.get('training'):
        assert [[t,KINDS[i],cost]for t,i,cost,_ in meta['receipts'] if t>=start]==q['training'],meta['id']
    meta['shift']=q.get('shifts',[])
    meta['contacts']={k:v['first'] for k,v in q.get('evidence',{}).items() if 'first' in v}
    meta['turnover']=start

def build(groups,workers):
    tasks=[(idx,n,entry)for idx,g in enumerate(groups)for n,entry in enumerate(g['films'])]
    with ThreadPoolExecutor(max_workers=workers) as pool:
        records=list(pool.map(lambda a:take(a,groups[a[0]].get('stride',40 if a[0]<12 else 80),bool(groups[a[0]].get('observe_trails')),bool(groups[a[0]].get('ore'))),tasks))
    for record in records:enrich(record)
    categories=[]
    for g in groups:
        category=dict(g)
        category['films']=records[:len(g['films'])]
        records=records[len(g['films']):]
        categories.append(category)
    write(OUTPUT/'films'/'selection.json',categories)
    out=maps()
    out['groups']=categories
    (OUTPUT/'details.js').write_text('window.FILMS='+json.dumps(out,separators=(',',':'),ensure_ascii=False)+';\n',encoding='utf8')
    print(len(tasks),'films',sum(s['ticks']for g in categories for s in g['films']),'ticks',flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--workers',type=int,default=2)
    p.add_argument('--selection')
    args=p.parse_args()
    groups=CATEGORIES+(read(Path(args.selection)) if args.selection else [])
    build(groups,args.workers)
