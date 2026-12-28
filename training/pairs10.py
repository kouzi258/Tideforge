"""Curate matched examples for humans only after a table is final."""
from pathlib import Path
from collections import Counter
import json,os,sys,hashlib
from chronoreport10 import ROOT as HISTORY,BASE,read,save,FOLDER
ROOT=HISTORY.parent
points={'win':1,'loss':-1,'draw':0}
result={'win':'胜','loss':'负','draw':'未决'}
kinds={f:{v['kind']:v['name']for v in read(BASE/'arena/data'/(f+'.json'))}for f in ('seawall','gale')}
names={'shipped':'原完整策略','off':'全关网络','shipped:no-ppo':'只关主策略','challenger':'入选版'}
def stamp(seconds):
    t=int(seconds)
    return f'{t//60:02}:{t%60:02}'
def events(r,t,end):
    first={}
    for when,k,_ in r['training']:
        if t<=when<end:first.setdefault('buy '+k,when)
    for when,k,_ in r['commissioned']:
        if t<=when<end:first.setdefault('ready '+k,when)
    for when,x,y in r['curve']:
        if not t<=when<end:continue
        if x[2]>=2:first.setdefault('workers',when)
        if x[-1]>=2:first.setdefault('science',when)
    m=r['milestones']
    for k in ('occupied_seats','stations','worker_loss'):
        if t<=m.get(k,1e10)<end:first.setdefault(k,m[k])
    for key,record in r['evidence'].items():
        if t<=record['first']<end:first['spot '+key]=record['first']
    return first
def info(p,j,a,b):
    start=p.get('turnover',0)
    end=min(a['seconds'],b['seconds'])
    x,y=(events(z,start,end)for z in (a,b))
    def gap(key):return min(90,abs(x.get(key,end)-y.get(key,end)))
    def shape(events):return min([v for k,v in events.items()if k in ('ready Tank','ready Gunship','ready Mariner','ready Gun','ready Bombard')]+[end])
    motion=abs(shape(x)-shape(y))
    land=gap('occupied_seats')+gap('stations')*.4
    mining=gap('workers')+.5*gap('worker_loss')
    industry=gap('buy Factory')+gap('ready Tank')+gap('science')
    sea=max([gap('ready '+k)for k in ('Mariner','Lander','Cruiser','Frigate','Sub')])
    swing=points[b['result']]-points[a['result']]
    return dict(j=j,p=p,change=swing,land=land,mining=mining,industry=industry,sea=sea,
           times=[x,y],window=[start,end],swing=abs(swing),valid=a['checksum']!=b['checksum'],
           interest=(min(motion,45)+land+mining+industry+sea)*.5+min(75,(end-start)/3))
def choices(data,transfer):
    used=set()
    def one(label,predicate,score):
        pool=[r for r in data if r['j']not in used and r['valid']and predicate(r)]
        if not pool:return None
        row=max(pool,key=score)
        used.add(row['j'])
        return label,row
    if transfer:
        for mode,desc in [('behind','逆风接手'),('lead','领先接手')]:
            for s,name in ((1,'改善'),(-1,'退步')):
                yield one(desc+name,lambda r:r['p']['severity']==mode and s*r['change']>0,lambda r:(r['swing'],r['interest']))
    else:
        for s,name in ((1,'转胜'),(-1,'失胜')):
            yield one(name,lambda r:s*r['change']==2,lambda r:(r['p']['cash']==4000,r['interest']))
        for field,name in [('land','驻军与据点'),('mining','矿线变化'),('industry','重工与科技'),('sea','海岸作战')]:
            yield one(name,lambda r:r[field]>=15,lambda r:(r['swing']>0,r[field],r['interest']))

def describe(s,f):
    desc=dict(occupied_seats='首次观察到驻军',stations='占有补给站',workers='两座矿厂有车',science='科技达到二级',
              worker_loss='首辆矿车离场',**{'spot capital_ship':'发现大型舰船','spot gunship':'发现武装直升机',
              'spot armor':'发现装甲单位','spot fire_base':'发现重型防御塔','spot shipyard':'发现船厂'})
    for k in ('Factory','Airfield','Shipyard','Academy','Lab'):
        if k in kinds[f]:desc['buy '+k]='支付'+kinds[f][k]
    for k in ('Tank','Gunship','Mariner','Lander','Cruiser','Frigate','Sub','Bombard','Gun'):
        if k in kinds[f]:desc['ready '+k]='新造'+kinds[f][k]+'到场'
    return '，'.join(f'{stamp(t)} {desc[k]}'for k,t in sorted(s.items(),key=lambda x:x[1])if k in desc)
def select(folder,labels,dest,transfer=False):
    proof=read(folder/'evidence.json')
    seen=read(folder/'verified.json')
    cases=read(folder/'panel.json')['panel']
    order=read(folder/'methods.json')
    assert proof['schedule']['checked_replays']==len(seen)==len(order)*len(cases)
    def source(label,j):return f'v{order.index(label):02}_{j:04}'
    def load(label,j):return read(folder/'films'/(source(label,j)+'.json'))
    rows=[info(p,j,load(labels[0],j),load(labels[-1],j)) for j,p in enumerate(cases)]
    out=[]
    for item in choices(rows,transfer):
        if not item:continue
        desc,row=item
        j,p=row['j'],row['p']
        short=('接手'if transfer else '开局')+f'{j+1:04}·'+desc
        record=dict(number=j+1,group=short,section=folder.name,window=row['window'],info=desc,
                    side=p['side'],f=p['f'],cash=p['cash'],other=p['other'],matches=[])
        for i,label in enumerate(labels):
            r=load(label,j)
            blob=(folder/'films'/r['replay']).read_bytes()
            check=seen[source(label,j)]
            assert hashlib.sha256(blob).hexdigest()==check['sha256'] and r['checksum']==check['checksum']
            text=describe(events(r,*row['window']),p['f'])
            rel=short+'/'+str(i+1)+'-'+names[label]+'-'+result[r['result']]+'.tfr'
            save(dest/rel,blob)
            record['matches'].append(dict(arm=label,events=text,seconds=r['seconds'],status=r['result'],path=rel,sha=check['sha256']))
        out.append(record)
    return out
def main(name):
    is_end=name=='blind10'
    assert is_end or name=='recheck10'
    title='终测精选'if is_end else '复测精选'
    labels=['shipped','challenger']if is_end else ['off','shipped:no-ppo','shipped']
    dest=FOLDER/title
    folders=[(ROOT/name,False)]
    if is_end:folders.append((ROOT/name/'transfer',True))
    chosen=[]
    for folder,transfer in folders:chosen+=select(folder,labels,dest,transfer)
    blocks=['# 领航 · '+title,'','在游戏里选择「对局回放」，打开相同文件夹里的 .tfr。两边都有可能改变计划。这里挑选了战况分歧明显的例子，不能用来计算胜率或证明单个指令的因果。','',
            '时间按整局时钟显示，取到整秒。只列基准与对照共同在场的片段。建筑时间代表支付订单，作战单位时间代表首次观察到新造单位，驻军和科技取自战场快照。','']
    for case in chosen:
        t,end=case['window']
        blocks+=['## '+case['group'],'',('西侧'if case['side']==0 else '东侧')+('海堤'if case['f']=='seawall'else'岚翼')+f"。双方各 {case['cash']:,}。重点看 {stamp(t)} 至 {stamp(end)}。",'']
        for item in case['matches']:
            desc=' · '.join((names[item['arm']],result[item['status']],stamp(item['seconds'])))
            blocks.append('- ['+desc+']('+item['path']+')　'+(item['events']or '列出的事件在这一时段内没有记录')+'。')
        blocks+=['']
    save(dest/'观看指南.md','\n'.join(blocks).encode('utf8'))
    save(dest/'pairs.json',json.dumps(chosen,ensure_ascii=False,indent=2).encode('utf8'))
    print('Scored pairs',name,len(chosen),[q['group']for q in chosen],flush=True)
if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and __debug__
    main(sys.argv[1])
