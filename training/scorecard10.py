"""Create an offline comparison card only from completed, audited tables."""
from pathlib import Path
from collections import Counter
import json,os,hashlib,sys
import chronoreport10 as hist
from chronoreport10 import read,save,WEB,FOLDER
ROOT=hist.ROOT.parent
REP=ROOT/'recheck10'
END=ROOT/'blind10'

def digest_match(expected,path):return hashlib.sha256(path.read_bytes()).hexdigest()==expected
def pct(obj):
    return [obj['win'],obj['loss'],obj['draw']]
def pair(sheet,a,b):
    return next(p for p in sheet['contrasts']if (p['reference'],p['candidate'])==(a,b))
def simplify(sheet,a,b):
    p=pair(sheet,a,b)
    return dict(n=p['n'],old=pct(sheet['methods'][a]),new=pct(sheet['methods'][b]),
                gain=p['delta_win_pp'],range=p['win_ci95_pp'],up=p['win_up'],down=p['win_down'])
def panel(base,code,title,description,chosen,aliases=None):
    proof=read(base/'evidence.json')
    checked=read(base/'verified.json')
    schedule=proof['schedule']
    assert schedule['checked_replays']==len(checked)==schedule['cases']*len(schedule['order'])
    assert not schedule['repeated_descriptors']
    assert schedule['panel_sha256']==hashlib.sha256((base/'panel.json').read_bytes()).hexdigest()
    assert schedule['methods_sha256']==hashlib.sha256((base/'methods.json').read_bytes()).hexdigest()
    data=dict(name=code,title=title,n=schedule['cases'],description=description,checked=len(checked),ticks=sum(t['ticks']for t in checked.values()),
              rows=[],aliases=aliases or {},hash=schedule['panel_sha256'][:14])
    if code=='wiring':
        joined=read(base/'contrasts.json')
        assert digest_match(joined['design'],base/'design.json') and digest_match(joined['checks'],base/'probes.json')
        assert digest_match(joined['receipts']['blind10'],END/'verified.json')
        assert digest_match(joined['receipts']['wiring10'],base/'verified.json')
        assert joined['extra_tick_count']==data['ticks'] and joined['extra']==data['checked']==3072
        assert digest_match(schedule['panel_sha256'],END/'panel.json')
        proof=joined
    addition=ROOT/'factor10'
    extra=None
    if code=='recheck'and (addition/'evidence.json').exists():
        extra=read(addition/'evidence.json')
        matches=read(addition/'verified.json')
        assert len(matches)==extra['schedule']['checked_replays']==schedule['cases']
        assert digest_match(extra['schedule']['reference'],base/'verified.json')
        assert digest_match(schedule['panel_sha256'],addition/'panel.json')
        data['checked']+=len(matches)
        data['ticks']+=sum(t['ticks']for t in matches.values())
        data['description']+=' 补充两项比较只增加一个“仅主策略”分支，沿用原题，单独校正。'
        for row in extra['additional']:
            a,b=row['reference'],row['candidate']
            chosen.append(('仅主策略与全关'if a=='off'else'完整与仅主策略',a,b,row['adjusted_aux'],False))
    for name,a,b,adjusted,is_main in chosen:
        sheet=extra if 'mainOnly' in(a,b)else proof
        overall=sheet['overall']
        q=pair(overall,a,b)
        assert q['n']==data['n']
        groups={}
        for k,parts in sheet['groups'].items():
            if k not in ('map','f','cash_band','other','group'):continue
            order=sorted(parts,key=(lambda n:int(n.split('-')[0])) if k=='cash_band'else None)
            groups[k]={s:simplify(parts[s],a,b)for s in order}
        if 'group'in groups and code=='transfer':groups={'group':groups['group'],**groups}
        r=q['transition']
        assert sum(sum(u.values())for u in r.values())==data['n']
        assert q['win_up']==r['loss']['win']+r['draw']['win']
        assert q['win_down']==r['win']['loss']+r['win']['draw']
        data['rows'].append(dict(title=name,a=a,b=b,main=is_main,adjusted=adjusted,
               p=q['p_win'],same=q['same_checksum'],matrix=r,groups=groups,**simplify(overall,a,b)))
    return data
def familiar(path,title,code,note):
    q=read(path/'evidence.json')
    a={ (o['reference'],o['candidate']):o['adjusted_aux']for o in q.get('auxiliary',[])}
    main=code in ('history','recheck')
    names=[('模型开关','off','shipped',None,main),('主策略 PPO','shipped:no-ppo','shipped',a.get(('shipped:no-ppo','shipped')),False),
           ('辅助配置','off','shipped:no-ppo',a.get(('off','shipped:no-ppo')),False)]
    if code=='history':names+=[('跨版本','flotilla','shipped',None,False)]
    return panel(path,code,title,note,names)

def trained():
    f=ROOT/'cadence10'
    if not (f/'proof.json').is_file():return None
    p=read(f/'proof.json')
    generations=read(ROOT/'pool10/history.json')
    a=read(f/'history.json')
    assert p['batches']==len(a)==24 and p['games']==sum(t['matches']for t in a)==1536
    assert p['after']==hashlib.sha256((f/'actor024.json').read_bytes()).hexdigest()
    assert sum(q['n']for q in generations)==384
    stats=dict(match=p['games'],samples=p['steps'],proof=p['after'],steps=len(a),
               field=generations[-1]['cells'],changes=sum(q['replacements']for q in generations),
               handoff=sum(q['prefix_checks']for q in a),batches=[[r['matches'],r['first'],r['stats']['entropy'],r['stats']['kl']]for r in a],
               gates=[])
    if (f/'motion.json').is_file():stats['motion']=read(f/'motion.json')['policies']
    for label,scenario in [('主策略检查点','round10'),('战术与采购','landing10'),('候选复赛','selection10')]:
        path=ROOT/scenario/'evidence.json'
        if not path.is_file():continue
        d=read(path)
        m=d['overall']['methods']
        stats['gates'].append(dict(name=label,n=d['overall']['n'],order=d['schedule']['order'],
               scores={k:pct(v)for k,v in m.items()}))
    if (ROOT/'branches10/model.json').is_file():
        items=read(ROOT/'branches10/samples.json')
        model=read(ROOT/'branches10/model.json')
        stats.update(batches2=items['episodes'],choices=items['groups'],oof=model['validation'],paired=items['results'])
    if (ROOT/'acquire10/model.json').is_file():
        account=read(ROOT/'acquire10/samples.json')
        stats['funding']=dict(n=account['n'],trials=account['trials'],held=read(ROOT/'acquire10/model.json')['held_groups'])
    stats['effects']=[]
    for key in ('branches10','acquire10'):
        path=ROOT/key
        if not (path/'effects.json').is_file():continue
        e=read(path/'effects.json')
        assert digest_match(e['source'],path/'samples.json') and digest_match(e['cases'],path/'cases.json')
        assert len(e['observations'])+e['positions']==e['validated']
        assert e['window']==34
        stats['effects'].extend(e['groups'])
    return stats

def generate():
    assert os.environ.get('TF_QUIET')=='1' and __debug__
    old=hist.ROOT
    views=[familiar(old,'首轮','history','同一批 96 个开局。跨版本对比包含规则变化。检验网络时只切换同一版的网络开关。'),
           familiar(old/'lead','领先接手','lead','从历史对局中选取已取得优势的一方，接手前的逐帧状态一致。这组只看能否兑现优势。'),
           familiar(old/'behind','逆风接手','behind','相同的不利局面，再交给不同策略处理。符合条件的局面较少，个别胜负会显著改变百分比。')]
    tab='history'
    if (REP/'evidence.json').is_file():
        tab='recheck'
        views.append(familiar(REP,'复测','recheck','512 个新开局，固定阵营、席位、资金与对手。主策略和辅助模型的分解检验单独校正。'))
    verdict=None
    if (END/'decision.json').is_file():
        data=read(END/'decision.json')
        source=read(END/'sealed.json')
        assert data['sealed']==hashlib.sha256((END/'sealed.json').read_bytes()).hexdigest()
        verdict=data['decision']
        tab='blind'
        compare=[('候选对原版','shipped','challenger',None,True)]
        names={('shipped','sameRules'):'只改规则',('sameRules','challenger'):'新旧权重',('off','sameRulesOff'):'无网络时改规则',
               ('sameRulesOff','challenger'):'新规则下开网络',('off','challenger'):'网络整体'}
        for u in data['auxiliary']:
            a,b=u['reference'],u['candidate']
            compare.append((names[a,b],a,b,u['adjusted'],False))
        views.append(panel(END,'blind','最终盲测','唯一候选锁定后启用四种未见对手。它们贡献了 256 组，其余 768 组是已知类型的新开局。资金端点覆盖可变参数对手。',compare))
        views.append(panel(END/'transfer','transfer','接手复核','复测全关席先打到优势或逆风，两版从完全一致的局面继续。该组单列，不能加进盲测胜场。',compare[:1]))
        views[-1]['rows'][0]['main']=False
    path=ROOT/'wiring10'
    if verdict and (path/'contrasts.json').is_file():
        proof=read(path/'contrasts.json')
        extra=[('神经网络整体','nonNeural','shipped',None,True)]
        for key,row in zip(['基地车路线规则','线性远征评分','辅助神经网络','主策略 PPO'],proof['steps']):
            extra.append((key,row['reference'],row['candidate'],row['adjusted'],False))
        views.append(panel(path,'wiring','网络隔离','复用盲测开局与原版两列。额外核验三列，分别保留路线规则、加上线性海运评分、再加辅助网络。整体验证只比较原版完整策略与保留路线和线性评分的无神经网络版。',extra))
        tab='wiring'
    data=dict(views=views,open=tab,verdict=verdict,training=trained())
    blob=('window.SCORES='+json.dumps(data,ensure_ascii=False,separators=(',',':'),allow_nan=False)+';\n').encode('utf8')
    for output in [WEB,FOLDER]:
        save(output/'scores10.js',blob)
    for name in ['scorecard.html','scorecard.css','scorecard.js']:
        raw=(WEB/name).read_bytes()
        if name=='scorecard.html' and (FOLDER/'tactics/index.html').is_file():
            raw=raw.replace(b'href="chronicle.html">',b'href="tactics/index.html">')
            raw=raw.replace('查看历代对照与录像'.encode(),'看同步双屏回放'.encode())
        save(FOLDER/name,raw)
    print('Offline comparisons',len(views),sum(q['checked']for q in views),'checked journals',len(blob),tab,flush=True)
if __name__=='__main__':generate()
