"""Synchronized review of the intervention and its consequences, in both directions."""
import os
import lab,mosaic10 as view
from chronotest10 import read,digest,lock,ROOT
from chronoreport10 import FOLDER,save
from grounddata12 import TEST,video
from groundreport12 import LABEL,OPTION

def select(rows,cases):
    out=[]
    chosen=set()
    def take(title,ok):
        for row in rows:
            a,b=[row['replies'][k]for k in ('original','conditional')]
            i=row['case']
            if b['chosen']=='keep'or i in chosen:continue
            if ok(i,a,b,row['offer']):
                chosen.add(i)
                out.append((title,row))
                break
    take('转为获胜',lambda i,a,b,q:a['result']!='win'and b['result']=='win')
    take('丢掉原本的胜局',lambda i,a,b,q:a['result']=='win'and b['result']!='win')
    def survival(a,b):
        return min(a['steps'][-1][0],b['steps'][-1][0])==240 and a['steps'][-1][1]<=0<b['steps'][-1][1]
    take('保存了这名单位',lambda i,a,b,q:survival(a,b))
    take('改道后损失该兵',lambda i,a,b,q:survival(b,a))
    take('遇到驻军楼',lambda i,a,b,q:q['work']=='House')
    take('只有四千',lambda i,a,b,q:cases[i]['cash']==4000)
    take('短步侧绕',lambda i,a,b,q:b['chosen']=='flank')
    take('重整队形',lambda i,a,b,q:b['chosen']=='screen')
    if not out:out=[('保留原绕行',next((r for r in rows if r['offer']),rows[0]))]
    return out

def coords(p):
    return f"({p[0]:.1f}, {p[1]:.1f})"
def show():
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    rows=read(TEST/'routes.json')
    cases=read(TEST/'cases.json')
    arms=read(TEST/'decision.json')['arms']
    view.OUT=FOLDER/'ground'
    view.TEMP=ROOT/'mosaic12'
    tracks=[]
    index=[]
    for title,row in select(rows,cases):
        j=row['case']
        q=row['offer']
        t=q['tick']/20 if q else 0.
        intro=f"第 {j+1} 组，开局资金 {cases[j]['cash']:,}。"
        if q:
            post='驻军楼'if q['work']=='House'else '防御塔'
            intro+=f"第 {t:g} 秒，{q['kind']} #{q['uid']} 在 {coords(q['from'])} 遇到{post} #{q['fort']}。只对这一条移动命令换点。观察同一单位 12 秒后的位置与血量。"
        clips=[]
        for key in arms:
            r=row['replies'][key]
            match=read(TEST/'films'/(r['tag']+'.json'))
            film=video(TEST,match)
            assert digest(film)==r['sha']
            dest=Path('records')/(key+f'-{j+1:04}')
            match['replay']=str(film.resolve())
            save(view.TEMP/dest.with_suffix('.json'),view.dumps(match).encode('utf8'))
            info='本局没有合格的改道。'
            if q:
                dt,hp,travel,gap,edge=r['steps'][-1]
                end=f"经过 {dt/20:g} 秒后，"
                end+=f"该单位还剩 {hp*100:.0f}% 血量，移动净距离 {travel:.1f}。"if hp else '已不在本方名单中。'
                info=f"{OPTION[r['chosen']]}，落点 {coords(q['menu'][r['chosen']])}。"+end
            clips.append([dest.as_posix(),LABEL[key],info])
        stop=min(v['seconds']for v in row['replies'].values())
        steps=sorted({v for v in (0.,t-3,t,t+.5,t+2,t+6,t+12,t+25)if 0<=v<stop})
        tracks.append(dict(films=clips,title=title,intro=intro,focus=q['kind']if q else 'Tank',jump=steps,
                    default=[0,arms.index('conditional')],start=max(0.,t-3),stride=10,ore=True,official=True,
                    panel='reliefcheck12',number=j+1,topic='绕行落点',branches=arms))
        index.append(dict(case=j+1,title=title,at=t))
    view.build(0,custom=tracks)
    for q,record in zip(tracks,index,strict=True):
        a,b=q['default']
        t=record['at']
        stamp,order=q['forks'][f'{a}/{b}']
        assert (stamp is None or stamp>t)and(order is None or order>t)
        record['first_state']=stamp
    target=view.OUT/'index.html'
    html=target.read_text('utf8').replace('领航同局回放','绕塔落点对照')
    html=html.replace('<a href="../scorecard.html">训练验收</a><a href="../chronicle.html">历史对局</a>',
                      '<a href="../绕塔学习.md">绕行结论</a><a href="../绕塔逐局.csv">坐标明细</a>')
    save(target,html.encode('utf8'))
    path=view.OUT/'review.js'
    save(path,path.read_text('utf8').replace('完整的 tactics 文件夹','完整的 ground 文件夹').encode('utf8'))
    lock(TEST/'watch.json',index)
    print('Synchronized route views',len(index),flush=True)

if __name__=='__main__':show()
