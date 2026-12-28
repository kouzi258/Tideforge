"""Paired game viewer anchored before the first possible route difference."""
from pathlib import Path
from coursefarm15 import *
import mosaic10 as view
from chronoreport10 import FOLDER,save
def select(rows,cases):
    chosen=set()
    out=[]
    def add(title,pred):
        for r in rows:
            j=r['case']
            if r['offer']and j not in chosen and pred(r,r['old'],r['alt'],r['offer']):
                out.append((title,r))
                chosen.add(j)
                break
    add('改道挽回胜局',lambda r,a,b,q:r['chosen']and a['result']!='win'and b['result']=='win')
    add('放弃突袭的代价',lambda r,a,b,q:r['chosen']and a['result']=='win'and b['result']!='win')
    add('继续突袭更好',lambda r,a,b,q:not r['chosen']and a['points']>b['points'])
    add('错过了扩矿时机',lambda r,a,b,q:not r['chosen']and a['points']<b['points'])
    add('中矿落地',lambda r,a,b,q:q['mine']==6 and b['placement']is not None)
    add('落地后没开矿',lambda r,a,b,q:b['dock']is not None and b['placement']is None)
    add('四千开局',lambda r,a,b,q:cases[r['case']]['cash']==4000)
    add('转场后补出重工',lambda r,a,b,q:b['first_factory']is not None and a['first_factory']is None)
    if not out:add('首次出现可选路线',lambda *args:True)
    assert out
    return out
def show():
    cases=read(TEST/'cases.json')
    rows=read(TEST/'samples.json')['rows']
    view.OUT=FOLDER/'course';view.TEMP=ROOT/'mosaic15'
    tracks=[];index=[]
    for title,r in select(rows,cases):
        j=r['case'];q=r['offer'];t=q['tick']/20
        label='沿岸包抄' if q['action']=='coast'else '正面突袭'
        take='改道扩矿'if r['chosen']else '继续突袭'
        intro=f"第 {j+1} 组，初始 {cases[j]['cash']:,}。{t:g} 秒，基地车 #{q['uid']} 计划{label}，另一条路线通往 {q['mine']} 号矿。网络选择{take}。"
        clips=[]
        for key,home,name in [('old',TEST0,label),('alt',TEST,'改道扩矿')]:
            z=r[key];match=read(home/'films'/(z['tag']+'.json'))
            path=video(home,match)
            assert digest(path)==z['sha']
            dest=Path('records')/(key+f'-{j+1:04}')
            match['replay']=str(path.resolve())
            save(view.TEMP/dest.with_suffix('.json'),view.dumps(match).encode())
            desc=("本局未在目标矿落地。" if z['placement']is None else f"{z['placement']:g} 秒在目标矿落地。")
            if z['dock']is not None:desc=f"{z['dock']:g} 秒在附近展开。"+desc
            clips.append([dest.as_posix(),name,desc])
        stop=min(r[k]['seconds']for k in ('old','alt'))
        jumps=sorted({s for s in [0.,t-4,t,t+2,t+8,t+20,t+35,t+60,t+100,r['alt']['dock'],r['alt']['placement']]if s is not None and 0<=s<stop})
        tracks.append(dict(films=clips,title=title,intro=intro,focus='MCV',jump=jumps,default=[0,1],
           start=max(0.,t-4),stride=10,ore=True,official=True,panel='landtest15',number=j+1,topic='突袭和扩矿',branches=['original','divert']))
        index.append(dict(number=j+1,at=t,adopt=r['chosen'],title=title))
    view.build(0,custom=tracks)
    for c,entry in zip(tracks,index,strict=True):
        state,order=c['forks']['0/1']
        assert state is None or state>=entry['at']
        assert order is None or order>=entry['at']
        entry['state']=state;entry['order']=order
    lock(TEST/'watch.json',index)
    h=view.OUT/'index.html'
    html=h.read_text('utf8').replace('领航同局回放','基地车路线对照')
    html=html.replace('<a href="../scorecard.html">训练验收</a><a href="../chronicle.html">历史对局</a>',
                      '<a href="../基地车选路.md">选路结论</a><a href="../基地车路线逐局.csv">逐局落点</a>')
    save(h,html.encode('utf8'))
    f=view.OUT/'review.js'
    save(f,f.read_text('utf8').replace('完整的 tactics 文件夹','完整的 course 文件夹').encode('utf8'))
    print('MCV comparisons',len(index),flush=True)
if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    show()
