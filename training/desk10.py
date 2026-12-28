"""Offline index for players. Render only the tests with a completed proof."""
from pathlib import Path
import os,sys,html,json,re
from chronoreport10 import FOLDER,save,read
from findings10 import ROOT,label,table,lookup,decision,first_minute,first_bill,part,frac
def inline(source):
    def link(match):
        text,href=match.groups()
        file=Path(href)
        if file.suffix.lower()=='.lnk':return '<code>'+html.escape(text)+'</code>'
        if not file.suffix or not (FOLDER/file).is_file():raise ValueError('missing link '+href)
        assert (FOLDER/file).resolve().is_relative_to(FOLDER.resolve())
        return '<a href="'+html.escape(href,quote=True)+'">'+html.escape(text)+'</a>'
    clean=html.escape(source)
    clean=re.sub(r'\*\*(.+?)\*\*',r'<strong>\1</strong>',clean)
    return re.sub(r'\[([^\]]+)\]\(([^)]+)\)',link,clean)
def render(lines):
    out=[]
    rows=[]
    def flush():
        if not rows:return
        assert len(rows)>1 and all(len(row)==len(rows[0])for row in rows)
        def row(items,t):
            return '<tr>'+''.join(f'<{t}>'+inline(col)+f'</{t}>'for col in items)+'</tr>'
        out.append('<div class="scroll" tabindex="0"><table><thead>'+row(rows[0],'th')+'</thead><tbody>'+
                    ''.join(row(r,'td')for r in rows[2:])+'</tbody></table></div>')
        rows.clear()
    for x in lines:
        line=x.strip()
        if line.startswith('|'):
            rows.append([s.strip()for s in line.strip('|').split('|')])
            continue
        flush()
        if not line:continue
        if line.startswith('#'):out.append('<h3>'+inline(line.lstrip('# '))+'</h3>')
        elif line.startswith('- '):out.append('<p class="bullet">'+inline(line[2:])+'</p>')
        else:out.append('<p>'+inline(line)+'</p>')
    flush()
    return '\n'.join(out)
def effect(title,q,description):
    gain=q['delta_win_pp']
    lo,hi=q['win_ci95_pp']
    corrected='adjusted'in q or 'adjusted_aux'in q
    p=q.get('adjusted',q.get('adjusted_aux',q['p_win']))
    code='ok' if p<.05 and lo>0 else 'bad' if p<.05 and hi<0 else 'open'
    assert -28<=lo<=gain<=hi<=28
    x=lambda v:f'{50+50*v/28:.3f}%'
    return f'''<article class="{code}" data-n="{q['n']}" data-net="{q['win_up']-q['win_down']}">
       <div class="question">{title}</div><strong>{gain:+.2f}<small> 个百分点</small></strong>
       <div class="band"><span style="left:{x(lo)};right:{x(-hi)}"></span><i style="left:{x(gain)}"></i></div>
       <div class="interval">95% 区间　{lo:+.2f} 至 {hi:+.2f}</div>
       <b>{decision(q)}</b><p>{description}</p>
       <div class="count">{q['n']:,} 组　新增 {q['win_up']} 胜 · 丢掉 {q['win_down']} 胜</div>
       <div class="prob">{'Holm 校正后 'if corrected else ''}p {'&lt; 0.0001'if p<.0001 else '= '+frac(p)}</div>
    </article>'''
def history():
    data=table('chronicle10')['overall']['methods']
    keys=('Phoenix','preview','rc','field','patrol','flotilla','off','shipped')
    out=[]
    for i,k in enumerate(keys):
        row=data[k]
        assert row['n']==96
        win=row['win']
        out.append(f'''<div class="item{' pare'if i==6 else ''}">
        <span><small>{i+1:02}</small> {label(k)}</span>
        <div class="scale"><div style="width:{win/96*100:.3f}%"></div></div>
        <span>{win} <small>胜</small></span>
        <span>{row['loss']} <small>负</small></span>
        <span>{row['draw']} <small>未决</small></span>
        </div>''')
    return ''.join(out)
def fold(title,body):
    return '<details><summary>'+html.escape(title)+'</summary><div class="doc">'+body+'</div></details>'
STYLE="""
*{box-sizing:border-box}html{color-scheme:dark;scroll-padding-top:1rem}
body{margin:0;color:#e8f5fd;background:#081b28;font:15px/1.75 "Segoe UI","Microsoft YaHei UI",sans-serif;font-variant-numeric:tabular-nums}
a{color:#61e6d1;text-decoration:none}a:hover{text-decoration:underline}a:focus-visible,summary:focus-visible,button:focus-visible{outline:2px solid #f7bb61;outline-offset:4px}
main{width:min(1160px,91vw);margin:auto;padding-bottom:70px}
nav, .rail,.kopf{display:flex;gap:22px;align-items:center;justify-content:space-between;flex-wrap:wrap}
nav{padding:19px 0;border-bottom:1px solid #2b4858;color:#b8cad8}nav b{color:#ebf8ff;font-size:18px;display:flex;align-items:center;gap:12px}
svg{width:35px;height:35px}nav a{font-size:14px}.badge{letter-spacing:2px;text-transform:uppercase;color:#64d7c8;font-size:12px}
h1,h2,h3,p{margin:.5rem 0 1rem}h1{font-size:clamp(30px,3.4vw,46px);line-height:1.22;letter-spacing:-.05em}
h2{font-size:23px;margin-top:38px}h3{font-size:19px;margin-top:20px}p{color:#bacfdd}
.hero{padding:40px 0 11px}.hero>p{max-width:850px}.hero b{color:#fff}.ab{display:grid;grid-template-columns:repeat(3,1fr);gap:14px}
article{padding:22px;border:1px solid #294959;border-radius:13px;background:#102a3a;--tone:#e7efef}
article.ok{--tone:#67ebc1}article.bad{--tone:#ff997b}.question{color:#d8e6ed;font-size:16px;font-weight:600}
article strong{display:block;font-size:36px;line-height:1.4;color:var(--tone);margin:2px 0 18px}
small,.prob,.interval,.note{font-size:13px;color:#a6bfce;font-weight:400}.band{height:6px;background:#244453;position:relative;border-radius:2px}
.band:after{content:"";position:absolute;left:50%;height:20px;top:-7px;border-left:1px dashed #e8f1fa}
.band span{position:absolute;background:var(--tone);opacity:.78;height:4px;top:1px;border-radius:3px}
.band i{position:absolute;top:-4px;margin-left:-7px;width:14px;height:14px;background:var(--tone);border-radius:50%;box-shadow:0 0 0 2px #102a3a;z-index:2}
.interval{margin:13px 0 18px}article b{color:var(--tone)}article p{font-size:14px;margin:6px 0 16px}
.count{border-top:1px solid #294959;padding-top:13px;font-size:14px;color:#e1edf2}
.note{margin:12px 0;max-width:950px}.actions{display:flex;gap:12px;flex-wrap:wrap;margin-top:25px}
.actions a{padding:10px 16px;border:1px solid #345466;background:#123448;border-radius:7px;color:#dbf1fb;font-weight:600}
.actions a:first-child{background:#60e3c5;color:#05242c;border-color:#60e3c5}
.item{display:grid;grid-template-columns:215px minmax(10px,1fr) 65px 65px 78px;gap:8px;align-items:center;padding:7px 0}
.item>span:not(:first-child){text-align:right}.item>span:first-child small{margin-right:13px;color:#7eabbd}
.item .scale{height:12px;background:#183544;border-radius:3px;overflow:hidden}.scale div{height:100%;background:#519dbe}
.pare{margin-top:9px;padding-top:16px;border-top:1px dashed #335363}.pare .scale div{background:#e0b56c}.item:last-child .scale div{background:#60e3c5}
details{border-top:1px solid #2a4658}summary{padding:18px 0;cursor:pointer;font-weight:600;font-size:17px}
details[open] summary{color:#6ae4d1}details[open]{padding-bottom:16px}.doc p{max-width:970px;overflow-wrap:anywhere}
.bullet{padding-left:17px;position:relative}.bullet:before{content:"·";color:#5feacb;position:absolute;left:1px;font-weight:bold}
.scroll{overflow:auto;margin:20px 0;border:1px solid #234354;border-radius:8px}table{border-collapse:collapse;width:100%;white-space:nowrap;text-align:right}
td,th{padding:9px 16px}th{background:#102f3e;color:#bae4ef;font-weight:500}td{border-top:1px solid #234354}th:first-child,td:first-child{text-align:left}
tbody tr:hover{background:#112f3e}button{background:#122b39;border:1px solid #3d5966;border-radius:6px;color:#cde6eb;padding:7px 12px;cursor:pointer}
code{font:inherit;color:#86edda}footer{padding:22px 0;margin-top:20px;border-top:1px solid #2b4858;color:#b8cad8;font-size:14px}
@media(max-width:850px){.ab{grid-template-columns:1fr}.hero{padding-top:25px}.rail,nav{gap:14px}.item{grid-template-columns:169px 1fr 46px 46px 64px;font-size:14px}}
@media(max-width:540px){body{font-size:14px}.item{grid-template-columns:minmax(128px,1fr) 47px 47px 60px;gap:3px 6px}.item .scale{grid-row:2;grid-column:1/-1;height:6px}.item>span:first-child small{display:none}
.rail{gap:12px}nav a{font-size:13px}.actions{gap:8px}.actions a{font-size:13px;padding:8px 9px}article{padding:20px}.kopf{gap:8px}h2{margin-top:25px}}
@media print{body{color:#0b1b2b;background:#fff}p,small,.badge,nav b,article strong,article b,article p,.note,.count,.prob,.interval,.question,a{color:#162829!important}nav,.actions,button{display:none}article,th{background:white;color:#162829}article,.item,.scroll{break-inside:avoid}.scroll{overflow:visible}td,th{padding:3px 4px;font-size:10px;white-space:normal}.doc{display:block!important}main{width:100%}}
"""
def build(final):
    repeat=table('recheck10')
    primary=lookup(repeat,'off','shipped')
    aux=next(v for v in repeat['auxiliary']if v['reference']=='off')
    ppo=next(v for v in repeat['auxiliary']if v['reference']=='shipped:no-ppo')
    cases=[]
    desktop=FOLDER/'实战/试打说明.md'
    chain=FOLDER/'最早分歧.md'
    if final:
        summary=read(ROOT/'blind10/decision.json')
        net=read(ROOT/'wiring10/contrasts.json')
        effects=[('原版 · 神经网络整体',net['primary'],'固定路线规则和海运线性估分，比较原版开启和关闭神经网络。'),
                ('原版 · PPO 主策略',net['steps'][-1],'保留辅助网络，对比按原规则或按 PPO 选择作战、侦察和海运计划。'),
                ('续训 · 入选版对原版',summary['primary'],'只比较开发复赛入选的一个版本和原版。四类陌生对手占四分之一。')]
        tag='终测完成'
        status='通过全部升级条件' if summary['decision']['eligible_for_release']else '未通过全部升级条件，保留原版'
        headline=f"复赛入选的是「{label(summary['decision']['variant'])}」，{status}。每一项取相同的 1,024 个新开局配对比较。"
        book=(FOLDER/'领航验证与训练结论.md').read_text('utf8')
        for section in book.split('\n## ')[1:]:
            title,body=section.split('\n',1)
            cases.append(fold(title,render(body.splitlines())))
    else:
        effects=[('完整策略对模型全关',primary,'整个开关同时改变部分路线复核和海运估分。'),
                 ('辅助配置对模型全关',aux,'主策略由规则选择，保留辅助网络、路线复核和线性估分。'),
                 ('加回 PPO 主策略',ppo,'保留辅助配置，额外启用 PPO 来选择作战、侦察和海运计划。')]
        tag='独立复测'
        headline='首轮测过 96 组开局，再用 512 组新开局复测。辅助配置带来收益，PPO 的额外收益尚未证实。神经网络与路线规则的隔离对照、续训验收另算。'
        cases.append(fold('开局与预算选择',render(first_minute()+first_bill())))
    for file,caption in (('战场控制对照.md','驻军、抢矿与防御塔交战'),('整局矿位.md','整局复核 · 开矿位置'),('中路调度.md','中矿选址与基地车指令'),('对手敏感性.md','去掉强项后效果如何'),('实单学习.md','新训练 · 真正换一张兵单'),('绕塔学习.md','绕塔 · 单兵改道的收益'),('资金复核.md','同一对手换起始资金 · 辅助网络分步测试'),('基地车选路.md','基地车 · 继续突袭还是改道扩矿')):
        if final and (FOLDER/file).is_file():
            cases.append(fold(caption,render((FOLDER/file).read_text('utf8').splitlines()[1:])))
    if chain.is_file():cases.append(fold('第一条变化的命令',render(chain.read_text('utf8').splitlines()[1:])))
    if desktop.is_file():cases.append(fold('和这些版本亲自打一局',render(desktop.read_text('utf8').splitlines()[1:])))
    links=['对照录像与逐局数据.zip','网络复测与完整录像.zip','仅主策略补充录像.zip']
    if final:links+=['最终盲测与接手录像.zip','神经网络隔离验证录像.zip','同步战术回放.zip','训练轨迹与复算工具.zip','SHA256.txt']
    if final:
        links.extend(f for f in ('战场控制逐局.csv','整局矿位逐局.csv','中路调度逐局.csv','对手敏感性.json','robust14.py','实单对照逐局.csv','实单学习与回放.zip','实单全场录像.zip', '实单复算摘要.txt','绕塔逐局.csv','绕塔训练与录像.zip','绕塔复算摘要.txt','资金配对逐局.csv','资金配对与辅助网络.zip','资金复算摘要.txt','基地车路线逐局.csv','基地车选路训练.zip','基地车复算摘要.txt') if (FOLDER/f).is_file())
    packages=render([f'- [{f}]({f})'for f in links])
    cards=''.join(effect(title,x,desc) for title,x,desc in effects)
    template="""<!doctype html><html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; base-uri 'none'">
<title>铸潮 · 领航训练档案</title><style>"""+STYLE+"""</style></head><body><main>
<nav><b><svg viewBox="0 0 40 40" fill="none" stroke="#62e3c6" stroke-width="2" aria-hidden="true"><path d="M3 31 20 4l17 27-17-8zM20 4v19M3 36q8-4 17-1t17-1"/></svg>铸潮　/　领航训练档案</b>
<div class="rail"><a href="#versions">版本沿革</a><a href="#details">实验记录</a><a href="#files">原始数据</a></div></nav>
<div class="hero"><span class="badge">"""+tag+"""　 /　双方等资　 /　0.1 秒决策</span>
<h1>神经网络帮领航多赢了多少局？</h1><p>"""+headline+"""</p></div>
<div class="ab">"""+cards+"""</div>
<p class="note">虚线表示胜率差为零。实线是保守的 95% 配对区间，圆点为本次胜率差。胜率按全部对局计算。只有双侧配对检验通过且区间完全在零以上，才判定有正收益。各项使用同一批开局，不能当作几次独立验证。</p>
<div class="actions"><a href="tactics/index.html">同步看两场战局 ↗</a><a href="scorecard.html">按资金、地图和对手查结果 ↗</a><a href="chronicle.html">逐局回看历代版本 ↗</a></div>
<section id="versions"><h2>从归潮到领航</h2><p>每一行都打同样的 96 局。前六行按历史版本排列，最后两行使用同一套新版代码。各代的单位规则、地图和裁判一致。</p>
<div id="roster">"""+history()+"""</div><p class="note">中路试玩版和完整领航使用相同的模型权重。两个版本的胜场差还受到执行逻辑变化的影响。</p></section>
<section id="details"><div class="kopf"><h2>实验记录</h2><button type="button" id="expand">全部展开</button></div>"""+''.join(cases)+"""</section>
<section id="files"><h2>录像与逐局数据</h2>"""+packages+"""</section>
<footer>本机离线对局，双方只使用各自视野。结论适用于这批对手和开局，无法换算为对真人的胜率。</footer>
</main><script>
const button=document.getElementById('expand'), parts=[...document.querySelectorAll('details')];
const status=()=>{button.textContent=parts.every(x=>x.open)?'全部收起':'全部展开'};
button.onclick=()=>{const open=!parts.every(x=>x.open);parts.forEach(x=>x.open=open);status()};
parts.forEach(x=>x.ontoggle=status);
window.addEventListener('beforeprint',()=>{for(const d of parts){d.dataset.wasOpen=d.open?'1':'0';d.open=true}});
window.addEventListener('afterprint',()=>{for(const d of parts)d.open=d.dataset.wasOpen==='1'});
</script></body></html>"""
    if final and (FOLDER/'训练试打对照.md').is_file():
        lines=(FOLDER/'训练试打对照.md').read_text('utf8').splitlines()
        insert='<section id="trials"><h2>三项训练改变了哪些决定？</h2>'+render(lines[1:])+'</section>'
        template=template.replace('<section id="versions">',insert+'<section id="versions">')
        template=template.replace('<section id="files"><h2>录像与逐局数据</h2>', '<section id="files"><h2>录像与逐局数据</h2><p><a href="训练试打对照.md">三项训练摘要</a>　·　<a href="实战/试打说明.md">试打说明</a></p>')
    elif final and (FOLDER/'实单学习.md').is_file():
        lines=(FOLDER/'实单学习.md').read_text('utf8').splitlines()
        insert='<h2>换一张真实订单会怎样？</h2>'+render(lines[2:5])
        template=template.replace('<section id="versions">',insert+'<section id="versions">')
    target=FOLDER/'index.html'
    if target.exists():assert '<title>铸潮 · 领航训练档案</title>'in target.read_text('utf8')
    save(target,template.encode('utf8'))
    print('Published research page',tag,len(cases),len(template),flush=True)
if __name__=='__main__':
    assert __debug__ and os.getenv('TF_QUIET')=='1'
    build('--final' in sys.argv)
