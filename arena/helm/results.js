'use strict';
// All numbers come from the paired results exported alongside the application.
(() => {
 const data=window.LEDGER;
 if(!data)return;
 const labels={...names,gate:'堵兵营',offshore:'近海牵制',rebase:'转移基地','air-pivot':'空中转型',navy:'海军',air:'空军',
  garrison:'驻军',occupation:'占领','counter-mcv':'基地车拦截',nomad:'游牧',rush:'快攻',artillery:'炮击'};
 const actions={...roles,coast:'海岸侦察',assess:'常规应对',raid:'袭击后方',brace:'就地防守',withdraw:'撤离',
   reinvest:'变卖重建',force:'集中反攻',switch:'转换兵种',normal:'常规生产',counter:'优先克制',column:'装甲与火炮',wing:'航空',recon:'侦察',expand:'投资扩张',drive:'攒重工',screen:'守矿后攒机场',income:'扩建精炼厂'};
 const html=t=>String(t).replace(/[&<>"']/g,k=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[k]));
 const pct=(n,d)=>d?(n*100/d).toFixed(1)+'%':'—';
 const sum=(a,get=v=>v)=>a.reduce((n,x)=>n+get(x),0);
 const counts=(rows,i)=>{
  const r={win:0,draw:0,loss:0};
  for(const t of rows)r[t.variants[i].outcome]++;
  return r
 };
 const triplet=v=>(v.win||0)+' 胜　'+(v.loss||0)+' 负　'+(v.draw||0)+' 未决';
 const bar=v=>{
  const n=(v.win||0)+(v.loss||0)+(v.draw||0);
  return '<div class="segments" title="'+triplet(v)+'">'+['win','loss','draw'].map(k=>'<i class="'+k+'" style="width:'+(n?(v[k]||0)*100/n:0)+'%"></i>').join('')+'</div>'
 };
 const choices=(id,text,list,initial)=>'<label>'+text+'<select id="'+id+'">'+list.map(([v,t])=>'<option value="'+html(v)+'" '+(String(initial)===String(v)?'selected':'')+'>'+html(t)+'</option>').join('')+'</select></label>';
 const panel=(title,lead,inner,cls='')=>'<article class="sheet '+cls+'"><h2>'+title+'</h2><p class="explain">'+lead+'</p>'+inner+'</article>';
 const lead=(tag,title,text)=>'<div class="reportHead"><div class="tag">'+tag+'</div><h1>'+title+'</h1><p>'+text+'</p></div>';
 const fact=(num,cap,mark='')=>'<div class="fact"><span>'+cap+'</span><b class="'+mark+'">'+num+'</b></div>';
 const legend='<span class="win">● 胜</span>　<span class="loss">● 负</span>　<span class="draw">● 限时未决</span>';
 const readout=v=>'<strong class="'+v.outcome+'">'+outcome[v.outcome]+'</strong>　<code>'+clock(v.duration)+'</code>';
 const states={yard:'仍有指挥部或基地车',factory:'有重工，失去基地车',capture:'仅有工程师或兵营可夺回重工',cut:'缺少直接重建手段'};
 const setback={both:'收入与战力均落后',economy:'收入落后',army:'战力落后'};
 function describe(r){
   if(!r.turnover)return '';
   const a=r.assets;
   const first='交接时间 '+clock(r.turnover)+'，'+setback[r.severity]+'。';
   if(!a)return first;
   return first+states[a.capacity]+'。现金 '+nf(a.current)+'，在采矿点 '+a.income+' 个。'+
      (a.yard?'基地车或指挥部最高耐久 '+a.health+'%。':'')+
      (a.queued?'正在重造基地车。':'')+
      '<br>重工 '+a.factory+'　兵营 '+a.camp+'　工程师 '+a.engineer+'　机场 '+a.airfield+'　船厂 '+a.dock+'。';
 }
 let set=0,home=data.sealed?0:2,pair=data.sealed?1:0,current=[],page=0;
 const odds={win:1,draw:0,loss:-1};
 function bounds(k,n){
   if(!n)return '—';
   const z=1.959963985,p=k/n,d=1+z*z/n,avg=(p+z*z/(2*n))/d;
   const r=z*Math.sqrt(p*(1-p)/n+z*z/(4*n*n))/d;
   return (100*(avg-r)).toFixed(1)+'% 至 '+(100*(avg+r)).toFixed(1)+'%';
 }
 function metricRow(name,r,n,active){
   return '<div class="scoreRow '+(active?'selected':'')+'"><b>'+html(name)+'</b>'+bar(r)+'<span>'+triplet(r)+'</span><strong>'+pct(r.win,n)+'</strong></div>'
 }
 function scores(){
   const s=data.tables[set],tag=data.sealed?'冻结测试　/　赛前固定题单':'开发集　/　仅供选择训练方案';
   if(!s.methods[home]||!s.methods[pair]||home===pair){home=0;pair=1}
   const copy=!data.sealed?'所有分支面对相同的开局，敌方会对局势作出回应。开发集参与选型，这些结果不能推断对玩家的胜率。':
    ['每个开局用同样的地图、资金、双方阵营和出生位独立重打。按终局分胜负，未决仍计入胜率分母。',
     '从确实输掉的对局接手。每组使用相同的开局指令，交接前的逐帧状态已经核对。接手后双方各自决策。',
     '对付移动基地车和迁往远处的建筑。每张地图、每个阵营和出生位各测一局。样本少，只作功能检验。'][set];
   const foes=Array.from(new Set(s.games.map(g=>g.other))).map(k=>[k,labels[k]||k]);
   const methods=s.labels.map((x,i)=>[i,x]);
   $('#score').innerHTML=lead(tag,data.sealed?'同一开局，换一个决策者':'领航开发对照',copy)+
      '<div class="row reportTabs">'+data.tables.map((t,i)=>'<button type="button" data-set="'+i+'" aria-pressed="'+(set===i)+'">'+t.title+'　'+t.games.length+'</button>').join('')+
      '<span class="spacer"></span><span>每 '+(s.ticks/20)+' 秒提交一次指令　·　限时 '+clock(s.seconds)+'</span></div>'+
      '<div class="filters">'+choices('agentV','研究方',methods,home)+choices('agentR','与谁比较',methods,pair)+
       choices('factionF','阵营',[['','全部'],...Object.entries(faction)])+choices('mapF','地图',[['','全部'],...Object.entries(maps)])+
       choices('cashF','初始资金',[['','全部'],['edge','4,000'],['small','4,001–10,000'],['mid','10,001–25,000'],['high','25,001–49,999'],['top','50,000']])+
       choices('enemyF','对手',[['','全部'],...foes])+
       (s.games[0]?.assets ? choices('holdF','接手能力',[['','全部'],...Object.entries(states)])+
       choices('lossF','劣势来源',[['','全部'],...Object.entries(setback)]) : '')+
       (s.overlap?choices('prefixF','接手前战况',[['','全部原题'],['unique','逐帧去重'],['new','去重并排除旧局面']]):'')+ '<button id="clearScore">重置</button></div>'+
       '<div id="counterPanel"></div><div id="detailsTable"></div>'+
       '<footer class="fineprint">胜率为获胜局数除以全部所选局数。区间采用 Wilson 方法，描述当前样本的波动范围。固定脚本、重复地图和人工筛选的开局不能代表玩家总体。'+
       (data.sealed?' 每个分支均通过游戏裁判逐帧核验，当前题组共 '+nf(s.verified)+' 帧。冻结清单摘要 <code>'+data.identity.slice(0,16)+'</code>。':'')+'</footer>';
   for(const btn of $$('[data-set]'))btn.onclick=()=>{set=Number(btn.dataset.set);scores()};
   $('#clearScore').onclick=()=>{home=data.sealed||s.labels.length<3?0:2;pair=home?0:1;scores()};
   $$('#score select').forEach(el=>el.onchange=()=>{
     let a=Number($('#agentV').value),b=Number($('#agentR').value);
     if(a===b){
       if(el.id==='agentR')a=pair;else b=home;
       $('#agentR').value=b;$('#agentV').value=a;
     }
     home=a;pair=b;calculate()
   });
   calculate()
 }
 function calculate(){
   const s=data.tables[set],m=$('#mapF').value,f=$('#factionF').value,g=$('#cashF').value,e=$('#enemyF').value;
   const reserved=$('#holdF')?.value,behind=$('#lossF')?.value;
   const view=$('#prefixF')?.value;
   current=s.games.filter(v=>(!view||(view==='unique'?v.prefix!=='repeat':v.prefix==='new'))&&(!reserved||v.assets?.capacity===reserved)&&(!behind||v.severity===behind)&&(!m||v.map===m)&&(!f||v.f===f)&&(!e||v.other===e)&&
     (!g||g===(v.cash===4000?'edge':v.cash<=10000?'small':v.cash<=25000?'mid':v.cash<50000?'high':'top')));
   const n=current.length;
   page=0;bill=encounter='';
   if(!n){
     $('#counterPanel').innerHTML='<div class="sheet empty">没有符合这些条件的对局。可以放宽一项筛选条件。</div>';
     $('#detailsTable').innerHTML='';return;
   }
   const mine=counts(current,home),reference=counts(current,pair);
   const diff=t=>odds[t.variants[home].outcome]-odds[t.variants[pair].outcome];
   const up=current.filter(t=>diff(t)>0).length,down=current.filter(t=>diff(t)<0).length;
   const change=mine.win-reference.win;
   const info=current.map(r=>r.variants[home]);
   const color=change>0?'win':change<0?'loss':'';
   const netMoney=sum(info,x=>x.earned[0]-x.earned[1])/n;
   let out='<div class="facts">'+fact(nf(n),'配对开局')+fact(pct(mine.win,n),s.labels[home]+' 胜率','win')+
        fact((change>0?'+':'')+change,'较对照多获胜的局数',color)+fact(up+' / '+down,'战果改善 / 变差')+'</div>'+
        panel('同条件战绩',legend+'　 ·　 '+s.labels[home]+' 的 95% 胜率区间为 '+bounds(mine.win,n),
        s.labels.map((label,i)=>metricRow(label,counts(current,i),n,i===home)).join('')+
        '<p class="subtle">按胜、未决、负排列。相较于 '+s.labels[pair]+'，'+up+' 局改善，'+down+' 局变差，'+(n-up-down)+' 局不变。配对的输赢变化不等于净胜场变化。</p>')+
        '<div class="facts lean">'+fact(sum(info,x=>+(x.leg>0))+' / '+n,'主动转移基地车的局数')+
        fact(sum(info,x=>+(x.boats>0))+' / '+n,'执行运兵船任务的局数')+
        fact(nf(sum(info,x=>x.sales)),'累计出售建筑')+fact((netMoney>0?'+':'')+nf(netMoney),'场均累计收入差')+'</div>';
   if(s.methods[home]==='Phoenix')out=out.replace(/<div class="facts lean">[\s\S]*$/,'<p class="subtle">旧版没有记录领航的专项行动日志。</p>');
   if(s.methods[home]!=='Phoenix'&&info[0].steps!==undefined){
     out+='<div class="facts lean">'+fact(sum(info,x=>+(x.steps>0))+' / '+n,'根据来弹走位的局数')+fact(nf(sum(info,x=>x.steps)),'下达躲炮命令的单位人次')+fact(nf(sum(info,x=>x.spread)),'预先分散的单位人次')+fact(nf(sum(info,x=>x.walls)),'建成或开始建造的墙段')+'</div>';
   }
   if(info.every(x=>x.procurement))out+=profileSummary(s,current,home,pair)+production(s,current,home,pair);
   if(s.games[0]?.assets){
     if(s.overlap)out+='<p class="subtle">原题按对手脚本分组保留。共 '+s.overlap.all+' 题，交接前逐帧去重后有 '+s.overlap.unique+' 种战况，其中 '+s.overlap.fresh+' 种没有出现在旧的逆风开发集中。上方可切换统计口径。即使脚本不同，接手前的双方行动也可能完全相同。</p>';
     out+=panel('交接时还剩什么','按接手当刻的设施和单位分类。重工存在时仍需要钱和时间再造基地车。工程师也需要可夺取的目标。所有类别均计入总战绩。',
       Object.entries(states).map(([k,title])=>{
         const rows=current.filter(r=>r.assets.capacity===k);
         return rows.length?metricRow(title,counts(rows,home),rows.length,false):''
       }).join(''));
   }
   if(set===0&&data.sealed)out+=conversionSummary(s,current,home)+defenseSummary(s,current);
   $('#counterPanel').innerHTML=out;
   details()
 }
 const planText={picket:'抢早期机场',workshop:'重工优先',free:'常规生产',air:'空军优先',twin:'重工配航空',mixed:'增设兵营再转产',secure:'保留基地车',fleet:'船厂优先',study:'研究优先'};
 const answerText={'anti-ship':'反舰','anti-air':'防空','anti-infantry':'反步兵','anti-armor':'反装甲','air-raids':'空袭',siege:'攻坚'};
 const watchText={capital_ship:'巡洋舰或航母',submarine:'潜艇',gunship:'武装直升机'};
 const replyText={capital_ship:'鱼雷机',submarine:'猎潜舰或反潜机',gunship:'防空兵、防空车、防空塔、防空艇或截击机'};
 const structureText={Barracks:'兵营',Refinery:'精炼厂',Airfield:'机场',Factory:'重工',Shipyard:'船厂',Plant:'电厂',Turret:'防御塔',
   Academy:'研究所',Lab:'实验室',Wall:'围墙',Sam:'防空塔'};
 const kindName=(f,k)=>FILMS.names[f]?.[FILMS.kinds.indexOf(k)]||k;
 const firstOrder=a=>a.first?.[1]||'';
 const underWatch=c=>c&&c.full&&!c.have;
 function defenseSummary(s,rows){
   const indices=['shipped','shipped:safety32319'].map(k=>s.methods.indexOf(k));
   if(indices.some(i=>i<0||!rows.every(g=>g.variants[i]?.defense)))return '';
   const teams=['领航','还原控地改动'];
   const values=indices.map(i=>rows.map(g=>g.variants[i].defense));
   const repeated=t=>t.firstTriple!=null;
   const total=values.map(a=>a.filter(repeated).length);
   const including=values.map(a=>a.filter(t=>t.allTriple!=null).length);
   const improved=rows.filter((_,j)=>!repeated(values[0][j])&&repeated(values[1][j])).length;
   const worse=rows.filter((_,j)=>repeated(values[0][j])&&!repeated(values[1][j])).length;
   const both=total[0]-worse;
   const metrics=values.map((a,i)=>{
     const lost=sum(a,x=>x.losses),tower=sum(a,x=>x.tower);
     return [teams[i],triplet(counts(rows,indices[i])),a.filter(x=>x.contact!=null).length+' 局',
       total[i]+' / '+including[i]+' 局',tower+' / '+lost+'　'+pct(tower,lost),sum(a,x=>x.shotsDown),sum(a,x=>x.towerDrops||0),sum(a,x=>x.demolished),
       sum(a,x=>x.ourHouse)+' / '+sum(a,x=>x.enemyHouse)]
   });
   const time=t=>t==null?'—':clock(t/20);
   const files=rows.flatMap(g=>indices.map((i,j)=>{
      const v=g.variants[i],d=v.defense;
      return {v,d,j,g,i};
   })).filter(x=>repeated(x.d)||x.d.allTriple!=null).sort((a,b)=>a.g.number-b.g.number||a.j-b.j);
   const shown=files.map(({g,i,v,d,j})=>{
     const file=String(g.number).padStart(3,'0')+'/v'+String(i).padStart(2,'0')+'.tfr';
     return ['<code>'+file+'</code>',teams[j],html(labels[g.other]||g.other),nf(g.cash),readout(v),time(d.firstTriple),time(d.allTriple),
       '#'+(d.source??d.allSource),d.tower,d.shotsDown,d.towerDrops,d.demolished,d.ourHouse+' / '+d.enemyHouse]
   });
   return '<details class="sheet ahead" id="fortReview"><summary>是不是还在反复撞塔？<b>同一座塔一分钟内击杀至少三个单位　领航 '+total[0]+' 局　对照 '+total[1]+' 局</b></summary>'+
    '<p class="subtle">固定比较领航与还原抢楼、绕开火力区和护矿等改动的版本。跟随地图、阵营、资金和对手筛选。共 '+rows.length+' 组开局，仅领航遇到这种情况的有 '+worse+' 组，仅对照有 '+improved+' 组，两条路线都遇到的有 '+both+' 组。</p>'+
    table('按整局汇总',['方案','战果','曾被塔击中','同塔三杀 不含 / 含空降','遭塔击杀 / 直接战损','其中直升机','空降兵遭塔击杀','拆除敌塔','驻军击杀 我 / 敌'],metrics)+
    '<p class="subtle">单独回放，按最后一击判定。四种塔均计入，同一座塔的三次击杀允许穿插其他交战。直接战损只计受到敌方致命攻击的单位，排除建筑、矿车、基地车和免费增援。驻军只统计命中时仍在地图驻军楼里的射手。接触塔火只要求被塔命中。含空降的列额外计入协议增援，单列的空降兵伤亡不重复加进直接战损。塔编号优先显示不含空降时首次达标的塔。塔多、战斗久也会增加损失，需要结合拆塔、交矿和全局战果一起看。</p>'+
    (shown.length?table('在全场回放包的 main 目录打开。将时间拖到达标前一分钟查看原因。',['回放路径','方案','对手','资金','终局','首次达标','含空降时','塔编号','遭塔击杀','其中直升机','空降遭塔击杀','拆除敌塔','驻军击杀 我 / 敌'],shown):'')+
    '</details>';
 }
 function conversionSummary(s,rows,method){
   const eligible=rows.filter(row=>row.variants[method].advance);
   const games=eligible.filter(row=>row.variants[method].advance.t!=null);
   if(!eligible.length)return '';
   const full=games.map(row=>row.variants[method].advance).filter(x=>x.full);
   const metric=(test,title)=>fact(sum(full,x=>Number(test(x)))+' / '+full.length,title);
   const branch='v'+String(method).padStart(2,'0')+'.tfr';
   const records=games.slice().sort((a,b)=>odds[a.variants[method].outcome]-odds[b.variants[method].outcome]||a.number-b.number).map(r=>{
     const v=r.variants[method],m=v.advance;
     const file=String(r.number).padStart(3,'0')+'/'+branch;
     return ['<code>'+file+'</code>',html(labels[r.other]||r.other),nf(r.cash),readout(v),clock(m.t),
       nf(m.force_gap),m.initial+' → '+m.peak+(m.lost?' · 中断':''),m.tier+' → '+m.top,
       m.factory==null?'—':clock(m.factory),m.tank==null?'—':clock(m.tank),
       m.full?'120 秒':nfTime(m.duration)+' 秒']
   });
   const intro='当前方案 '+html(s.labels[method])+'。共 '+rows.length+' 局，其中 '+eligible.length+' 局有双席快照。仅在 70 到 240 秒之间判断，至少一处矿已配车，累计收入至多落后 400。同时，按血量折算的武装单位价值高出 860 以上，或配车矿更多且该价值高出 200 以上。终局帧不计。';
   return '<details class="sheet ahead" id="leadReview"><summary>有优势后能赢下来吗？<b>'+games.length+' 局达到条件　'+triplet(counts(games,method))+'</b></summary>'+
     '<p class="subtle">'+intro+' 未记录双席快照的内置对手不参与本项。各方案形成优势的开局不同，只描述本方案的后续选择。</p>'+
     (full.length?'<div class="facts lean">'+metric(x=>x.peak>x.initial,'增加配车矿')+metric(x=>x.top>x.tier,'科技升级')+
        metric(x=>x.tank!=null,'新下坦克订单')+metric(x=>x.lost,'一度没有配车矿')+'</div>':'')+
     (records.length?'<p class="subtle">四项统计只用后续能观察满 120 秒的对局。逐场表按首次达标后至多 120 秒记录，矿数与科技显示初值和期间最高值。重工和坦克记录首笔新订单的对局时刻。配车矿不保证收到矿款。4 分钟后每 10 秒采样，短暂中断可能漏计。</p>'+
        table('从全场回放包的 main 目录打开，失利和未决在前',['回放路径','对手','资金','终局','首次领先','兵力差值','配车矿','科技','重工','坦克','观察时长'],records):'')+
     '</details>';
 }
 function profileSummary(s,rows,home,pair){
   const agents=[home,pair];
   const profile=i=>rows.map(g=>g.variants[i].approach);
   if(!agents.every(i=>profile(i).every(Boolean)))return '';
   const report=[],seen=[];
   for(const i of agents){
     const a=profile(i),agent=html(s.labels[i]),count=f=>a.filter(f).length;
     report.push([agent,...['Barracks','Refinery'].map(k=>count(r=>firstOrder(r)===k)),
       ...['Factory','Airfield','Shipyard',null].map(k=>count(r=>(r.works?.[1]||null)===k)),
       s.methods[i]==='Phoenix'?'—':count(r=>Object.keys(r.answers).length>=2)]);
     for(const [k,title] of Object.entries(watchText)){
       const q=a.map(p=>p.watch[k]).filter(Boolean);
       const eligible=q.filter(underWatch),bought=eligible.filter(c=>c.buy);
       if(q.length)seen.push([agent,title,q.length,q.filter(c=>c.have).length,eligible.length,bought.length,pct(bought.length,eligible.length)]);
     }
   }
   const first=rows[0].turnover?'接手后':'开局后';
   return panel(first+'的前 90 秒','前两列列出首笔订单是兵营或精炼厂的局数。随后四列只看前 90 秒最先下单的重工、机场或船厂。其他订单和短局也保留在样本中。',
     table('生产路线 · '+rows.length+' 局',['研究方','先兵营','先精炼厂','重工','机场','船厂','三者均未下单','变更应对方向'],report)+
     '<p class="subtle">变更应对方向从接管起统计到结束，须先后记录至少两种明确战术，例如从防空转入攻坚。没有对应日志时标为 —。计划是否变成订单，可在下方按首单和接敌情况查找。</p>'+
     (seen.length?'<details class="replyMore"><summary>展开对空、反潜与反舰的采购记录</summary>'+
       table('首次接触后 90 秒',['研究方','首次看见','目击局数','已有或已排队','可比较','已下单','下单占比'],seen)+
       '<p class="subtle">可比较的局面要求接触时没有指定单位和订单，而且之后对局至少持续 90 秒。'+
       Object.keys(watchText).map(k=>watchText[k]+'对应'+replyText[k]).join('。')+'。按本方可见记录和受理订单统计。其他应对方式和击毁结果不计。</p></details>':''),
     'approachCard');
 }
 function agenda(s,i,r){
   const a=r.variants[i].approach;
   if(!a)return '';
   const line=(t,tag,v)=>'<li><time>'+nfTime(t)+'</time><span>'+tag+'</span><b>'+html(v)+'</b></li>';
   const answer=Object.entries(a.answers).sort((x,y)=>x[1]-y[1]);
   const plans=[];
   if(a.first)plans.push([a.first[0],'首笔订单',kindName(r.f,a.first[1])]);
   if(a.plan)plans.push([a.plan[0],'生产意向',planText[a.plan[1]]||a.plan[1]]);
   for(const [k,t] of answer)plans.push([t,'战术意向',answerText[k]||k]);
   for(const [k,c] of Object.entries(a.watch)){
      plans.push([c.t,'目击',watchText[k]+(c.have?' · 已有或排队':c.buy?'':c.full?' · 90 秒未下单':' · 余时不足 90 秒')]);
      if(c.buy)plans.push([c.buy[0],'相关订单',kindName(r.f,c.buy[1])]);
   }
   return plans.length?'<h5>意向与实际订单</h5><ul>'+plans.sort((a,b)=>a[0]-b[0]).map(args=>line(...args)).join('')+'</ul>':''
 }
 let bill='',encounter='';
 function detailFilters(s){
    const choicesA=current.map(v=>v.variants[home].approach);
    if(!choicesA.every(Boolean))return [current,''];
    const orderMap=Array.from(new Set(choicesA.map(firstOrder)));
    const checks=Object.keys(watchText).filter(k=>choicesA.some(v=>v.watch[k]));
    const filter=current.filter(v=>{
       const a=v.variants[home].approach;
       if(bill&&(firstOrder(a)||'none')!==bill)return false;
       if(!encounter)return true;
       const [k,state]=encounter.split('/'),c=a.watch[k];
       if(!c)return false;
       return !state||underWatch(c)&&(state==='new'?!!c.buy:!c.buy);
    });
    const types=orderMap.map(k=>[k||'none',k?(structureText[k]||k):'没有订单']);
    const observations=checks.flatMap(k=>[[k,watchText[k]],[k+'/new',watchText[k]+' · 补单'],[k+'/miss',watchText[k]+' · 未补单']]);
    return [filter,'<div class="filters approachFilters">'+choices('billF',s.labels[home]+'的首笔订单',[['','全部'],...types],bill)+
      (checks.length?choices('reactF','接敌记录',[['','全部'],...observations],encounter):'')+
      '<span>仅筛下方明细　'+filter.length+' / '+current.length+' 局</span>'+(bill||encounter?'<button id="clearDetail">显示全部明细</button>':'')+'</div>'+
      (encounter?'<p class="subtle">'+watchText[encounter.split('/')[0]]+'对应'+replyText[encounter.split('/')[0]]+'。补单和未补单只看目击时没有相应单位及订单、后续可观察 90 秒的局面。</p>':'')];
 }
 function decisions(s,r){
   const verbs={dispatch:'派出侦察',inspect:'安排复侦',observe:'报告敌方',transfer:'转移',sail:'出航',sold:'出售',paid:'下单',ready:'确认出厂'};
   if(![home,pair].some(j=>r.variants[j]?.trail?.length))return '';
   const mode=['main','reversal','search'][set];
   const cards=[home,pair].map(j=>{
     const a=r.variants[j];
     if(!a.trail)return '';
     const path=mode+'/'+String(r.number).padStart(3,'0')+'/v'+String(j).padStart(2,'0')+'.tfr';
     const lines=a.trail.map(([t,action,k])=>{
       const label=FILMS.names[action==='observe'?r.ef:r.f]?.[FILMS.kinds.indexOf(k)]||k;
       return '<li><time>'+nfTime(t)+'</time><span>'+html(verbs[action])+'</span><b>'+html(label)+'</b></li>'
     }).join('');
     return '<section><h4>'+html(s.labels[j])+'</h4>'+(data.sealed?'<code>'+path+'</code>':'')+
         '<ul>'+(lines||'<li>没有相应记录</li>')+'</ul>'+agenda(s,j,r)+'</section>'
   }).join('');
   return cards?'<div class="briefings">'+cards+'</div><p class="briefingNote">'+
       (r.assets?'仅显示接手后的变化。':'')+'每类事件显示首次记录。时间为对局秒数。情报、命令与出厂依次列出，不能单凭先后断定因果。'+
       (data.sealed?'文件路径对应完整回放包。':'')+'</p>':''
 }
 function nfTime(t){return Number.isInteger(t)?String(t):t.toFixed(2).replace(/0$/,'')}
 function details(){
   const s=data.tables[set],size=12,[subset,controls]=detailFilters(s),total=Math.max(1,Math.ceil(subset.length/size));
   const shown=subset.slice(page*size,page*size+size);
   $('#detailsTable').innerHTML='<article class="sheet"><div class="row"><h2>每个开局的结果</h2><span class="spacer"></span><button id="previous" '+(page?'':'disabled')+'>上一页</button><span>'+(page+1)+' / '+total+'</span><button id="next" '+(page+1<total?'':'disabled')+'>下一页</button></div>'+
     '<p class="explain">点开一行，比较两种策略的侦察、生产与调动，再查看收入、击毁和终局校验值。点击分支名称可以切换研究方。</p>'+controls+'<div class="gameList">'+
     '<div class="listHead" aria-hidden="true"><span>场次</span><span>对手</span><span>地图与阵营</span><span>资金</span><span>'+html(s.labels[home])+'</span><span>'+html(s.labels[pair])+'</span></div>'+
     shown.map((r,i)=>{
       const a=r.variants[home],b=r.variants[pair];
       return '<details><summary><span class="mono">#'+String(r.number).padStart(3,'0')+'</span><span>'+html(labels[r.other]||r.other)+'</span>'+
        '<span>'+maps[r.map]+' · '+faction[r.f]+' 对 '+faction[r.ef]+'</span><span class="mono">'+nf(r.cash)+'</span><span>'+readout(a)+'</span><span>'+readout(b)+'</span></summary>'+
        '<div class="gameDetail"><p>研究方位于'+(r.side===0?'西侧':'东侧')+'。'+describe(r)+'</p>'+
        decisions(s,r)+r.variants.map((v,j)=>'<div class="entry"><button type="button" data-v="'+j+'">'+s.labels[j]+'</button><span>'+readout(v)+'</span><span>收入 '+nf(v.earned[0])+' / '+nf(v.earned[1])+'</span><span>击毁 '+v.kills.join(' / ')+'</span><code>'+html(v.hash)+'</code></div>').join('')+'</div></details>'
     }).join('')+(shown.length?'':'<p class="subtle">没有同时符合这些条件的对局。清除一项明细筛选再试。</p>')+'</div><div class="namesFoot">右侧两栏依次为 '+html(s.labels[home])+' 与 '+html(s.labels[pair])+'。收入及击毁数均为研究方在前，对手在后。</div></article>';
   if($('#billF'))$('#billF').onchange=e=>{bill=e.target.value;page=0;details();$('#billF').focus({preventScroll:true})};
   if($('#reactF'))$('#reactF').onchange=e=>{encounter=e.target.value;page=0;details();$('#reactF').focus({preventScroll:true})};
   if($('#clearDetail'))$('#clearDetail').onclick=()=>{page=0;bill=encounter='';details();$('#billF').focus({preventScroll:true})};
   $('#previous').onclick=()=>{page--;details()};
   $('#next').onclick=()=>{page++;details()};
   $$('[data-v]').forEach(b=>b.onclick=()=>{$('#agentV').value=b.dataset.v;$('#agentV').dispatchEvent(new Event('change'))})
 }
 const iterations=['开局策略','持续侦察','海陆协同','联合调度','联合决策再训练','海陆威胁与矿区反击','多风格自对弈'].slice(0,data.policy.length);
 const phaseNames=['开局探索','多线骚扰','机动与反制','绕墙与袭矿','临场转产与佯攻'].slice(0,data.elites.length);
 const options=['海上任务','生产方向','基地车机动','逆风应对','采购调整','低预算转产'];
 const category={steady:'延续',change:'改换',coast:'海路',land:'陆路',breach:'拆墙',pivot:'转向',gate:'堵门',first:'早',late:'晚',ship:'海军',aircraft:'航空',vehicle:'车辆',infantry:'步兵',none:'无出兵',foot:'步兵',wing:'空军',armor:'装甲',fleet:'海军',home:'留守',move:'转移',raid:'远征',fort:'驻军',free:'机动',fast:'早',mid:'中',wait:'晚'};
 function chartLine(rows,key,label,color,fmt){
   const w=562,h=166,x1=48,y1=19,iw=w-x1-14,ih=h-y1-26;
   const data=rows.map(key),lo=Math.min(...data),hi=Math.max(...data);
   const range=hi-lo||1,x=i=>x1+iw*i/Math.max(1,data.length-1),y=v=>y1+(hi-v)/range*ih;
   const path=data.map((v,i)=>x(i)+','+y(v)).join(' ');
   return '<div class="chartBox"><div class="row">'+label+'<span class="spacer"></span><strong style="color:'+color+'">'+fmt(data[0])+' → '+fmt(data.at(-1))+'</strong></div>'+
      '<svg role="img" aria-label="'+label+'" viewBox="0 0 '+w+' '+h+'">'+[hi,(hi+lo)/2,lo].map((v,i)=>'<line x1="'+x1+'" y1="'+y(v)+'" x2="'+(w-12)+'" y2="'+y(v)+'" stroke="#344956" stroke-dasharray="4 5"/><text x="0" y="'+(y(v)+4)+'">'+fmt(v)+'</text>').join('')+
      '<polygon points="'+x1+','+(y1+ih)+' '+path+' '+(x1+iw)+','+(y1+ih)+'" fill="'+color+'" opacity=".06"/>'+
      '<polyline fill="none" stroke="'+color+'" stroke-width="2.3" stroke-linejoin="round" points="'+path+'"/>'+
      data.map((v,i)=>'<circle cx="'+x(i)+'" cy="'+y(v)+'" r="'+(data.length>24?2.7:4)+'" fill="'+color+'"><title>第 '+(i+1)+' 轮　'+fmt(v)+'</title></circle>').join('')+
      '<text x="'+x1+'" y="'+(h-5)+'">第 1 轮</text><text text-anchor="end" x="'+(w-12)+'" y="'+(h-5)+'">第 '+data.length+' 轮</text></svg></div>'
 }
 let version=data.policy.length-1,archive=data.elites.length-1;
 const opener={patrol:'车辆巡逻',screen:'步兵掩护',vanguard:'装甲先遣',squadron:'武装直升机',landing:'海上掩护',ambush:'工程师渡海',garrison:'抢驻军点',coast:'近海护卫',artillery:'炮兵先遣',capital:'大型战舰'};
 const task={fire:'机动火炮',wings:'武装直升机',strike:'截击与轰炸',road:'装甲纵队',boats:'近海战斗群',platoon:'步兵支援',sweep:'车机合击',breach:'空地攻坚',tide:'远洋舰队',special:'特战小队',heavy:'重炮与校射',sub:'搜潜','anti-ship':'空中反舰',cover:'补充防空',armor:'装甲反攻',siege:'远程压制',hunt:'空中猎杀'};
 const reason={complete:'首批下单完成',timeout:'到预定时间',loss:'遭受损失',scout:'侦察获得线索',risk:'受到威胁',income:'建立额外收入'};
 const route={coast:'绕海',gate:'压到门口',forward:'前沿集结',extend:'扩矿',support:'就近支援'};
 function changeovers(item){
   const name=(x,kind)=>kind?html(FILMS.names[x.f][FILMS.kinds.indexOf(kind)]||kind):'—';
   const t=x=>x==null?'—':x+' 秒';
   const rows=item.trials.map(x=>[nf(x.cash),maps[x.m]+' · '+(x.f==='gale'?'岚翼':'海堤'),
      x.paid?.map(k=>name(x,k)).join('、')||'—',route[x.route]||'未转场',x.t==null?'未触发':t(x.t)+' · '+reason[x.trigger],task[x.chosen]||'—',name(x,x.ordered),
      t(x.orderSec),t(x.seenSec),'<b class="'+x.status+'">'+outcome[x.status]+'</b>']);
   return table('陪练 '+item.id+' 的六次应变 · 起手计划为'+opener[item.trials[0].initial],
      ['资金','地图与阵营','首批计划内获批','首次转场计划','作出选择','后续计划','计划内首单','下单时间','确认同型出厂','陪练战果'],rows)+
      '<p class="subtle">从这一名陪练的视角记录。这里的胜表示陪练打赢了训练中的领航。只计计划中实际获批的订单。下单前可能缺钱或缺科技，首批也可能一单都没下。出厂列记录此后首次看见同型新单位的时刻，可能来自较早的队列。破折号表示未观察到。</p>';
 }
 function lineage(v,selected){
   const pool=v.lineage,box=$('#lineage');
   if(!pool?.length){
     box.innerHTML='';
     $('#switchBook').innerHTML=selected.trials?.length?changeovers(selected):'';
     return
   }
   const fields=[
     ['lead','首批',opener],['follow','后续',task],['trigger','转产条件',reason],['start','最晚转产',null],
     ['policy','侦察改判',['按原计划','看海空','兼看装甲与防线']],
     ['route','基地车',{...route,stay:'留守'}],['depart','最早转场',null],
     ['landing','运兵船',{island:'藏兵',land:'登陆',feint:'佯攻',survey:'侦察'}],
     ['cover','掩护',['常规','兵营优先','优先造塔']],
     ['pressure','集结',['常规','分队快攻','守家蓄兵']],['launch','催促进军',null]
   ];
   const format=(g,[k,label,tags])=>tags?html(tags[g[k]]):g[k]+' 秒';
   const link=(id,label)=>'<button type="button" data-gene="'+id+'">'+label+' #'+id+'</button>';
   const named=q=>'第 '+(q.wave+1)+' 代 · #'+q.id+' · '+opener[q.gene.lead];
   box.innerHTML='<div class="row">'+choices('adversary','追溯陪练',pool.map(q=>[q.id,named(q)]),selected.id)+'<div class="row" id="ancestry"></div></div><div id="traits"></div>';
   function view(id){
     const q=pool[id],parents=Array.from(new Set(q.parents),p=>pool[p]);
     $('#adversary').value=String(id);
     $('#ancestry').innerHTML=(parents.length?parents.map(p=>link(p.id,'追溯至')).join(''):'<span>独立起点</span>')+
       (id!==selected.id?link(selected.id,'返回选中格'):'');
     const changed=([k])=>parents.length&&parents.every(p=>p.gene[k]!==q.gene[k]);
     const cols=[q,...parents];
     const resultLine=r=>'<span class="lineResults">'+r.results.map((x,i)=>'<b class="'+x+'" title="第 '+(i+1)+' 场 · '+outcome[x]+'">'+(x==='draw'?'未决':outcome[x])+'</b>').join('')+'</span>';
     $('#traits').innerHTML='<div class="genes">'+fields.map(field=>'<div'+(changed(field)?' class="novel"':'')+'><span>'+field[1]+'</span><strong>'+format(q.gene,field)+'</strong></div>').join('')+'</div>'+
       (parents.length?table('相同六个开局 · 陪练视角',['策略','取值有变化的项目','战果按下表顺序排列','评分'],
        cols.map((r,i)=>['#'+r.id,i?fields.filter(([k])=>q.gene[k]!==r.gene[k]).map(f=>f[1]+' '+format(r.gene,f)).join('、')||'无差异':'上方为本次取值',resultLine(r),r.quality.toFixed(3)])):'')+
       '<p class="subtle">'+(parents.length?'对照行显示上代策略的原取值。金色标出与所有来源都不同的取值。':'这套打法从独立抽取或预设的起手开始。')+'这些是计划参数，侦察结果、资金和生产条件会影响执行。各场可能同时改变多项设置，无法单独归因。 <a href="twopatrols.html">#0 与 #17 的同图开局</a> · <a href="evolution.html">第五代 #80 对照上代</a> · <a href="frombehind.html">#80 以少打多</a></p>';
     $('#switchBook').innerHTML=changeovers(q);
     for(const b of box.querySelectorAll('[data-gene]'))b.onclick=()=>{view(Number(b.dataset.gene));$('#adversary').focus({preventScroll:true})}
   }
   $('#adversary').onchange=e=>view(Number(e.target.value));
   view(selected.id)
 }
 function heatmap(){
   const v=data.elites[archive],r=v.log;
   const raid=archive===3,pivot=archive===4;
   const axes=raid?[['coast','land','home'],['breach','pivot','gate','raid'],['first','late'],['infantry','vehicle','aircraft','ship','none']]:[['foot','armor','wing','fleet'],['home','move','raid'],pivot?['steady','change']:['free','fort'],['fast','mid','wait']];
   const list=axes[0].flatMap(k=>axes[1].map(a=>[k,a]));
   const cellRow=axes[2].flatMap(c=>axes[3].map(b=>[c,b]));
   const detail=key=>{
     const item=v.cells[key],d=item.behavior;
     $('#cellInfo').innerHTML='<span>策略 '+item.id+' · 第 '+(item.wave+1)+' 轮</span><b>'+key.split('/').map(a=>category[a]).join(' / ')+'</b>'+
       '<div class="cellStats">综合评分 <strong>'+item.quality.toFixed(3)+'</strong>　 首次击毁均值 <strong>'+d.first_kill.toFixed(1)+' 秒</strong>　 累计驻军 <strong>'+nf(d.garrison)+' 秒</strong>'+(pivot?'　前后主力变化 <strong>'+d.pivots+' / 6</strong>　实际派船 <strong>'+d.boats+' / 6</strong>':'')+'</div>'+
       '<div class="resultsBox">'+item.results.map(r=>'<span class="'+r+'">'+outcome[r]+'</span>').join('')+'</div>';
     if(pivot)lineage(v,item);
     for(const b of $$('[data-cell]'))b.setAttribute('aria-pressed',b.dataset.cell===key)
   };
   $('#archivePanel').innerHTML='<div class="facts lean">'+fact(nf(r.at(-1).matches),'训练对局')+fact(Object.keys(v.cells).length+' / '+(list.length*cellRow.length),'有样本的类型')+fact(r.at(-1).quality.toFixed(3),'保留策略平均分')+fact(r.at(-1).best.toFixed(3),'最高分')+'</div>'+
    '<div class="atlas"><div class="scroll"><div class="heat"><span>'+(raid?'节奏 / 支出':pivot?'换兵 / 节奏':'驻军 / 节奏')+'</span>'+list.map(([k,a])=>'<b>'+category[k]+'<br>'+category[a]+'</b>').join('')+
    cellRow.map(([c,d])=>'<span>'+category[c]+' · '+category[d]+'</span>'+list.map(([k,a])=>{
      const key=[k,a,c,d].join('/'),v0=v.cells[key];
      if(!v0)return '<i>·</i>';
      const pct=Math.min(.78,.12+.65*Math.abs(v0.quality));
      const color=v0.quality<0?'239 135 109':'74 215 191';
      return '<button data-cell="'+key+'" style="background:rgb('+color+' / '+pct+')" title="'+key+'">'+v0.quality.toFixed(2)+'</button>'
    }).join('')).join('')+'</div></div><div id="cellInfo"></div></div>'+
    '<p class="subtle">点格子查看保留策略的'+(pivot?'六局表现。看前 90 秒采购的主力、基地移动、转产和首次击毁时间。若至少两局 90 秒前后的主要作战兵种不同，记为改换。后期取 90 至 240 秒。':raid?'四局表现。本阶段按基地车路径、受阻后的行动、首次击毁和前 155 秒花费最多的兵种分类。首次击毁均值低于 42 秒算早。':'六局表现。首次击毁早于 32 秒为早，达到 56 秒为晚。')+'颜色越深表示评分偏离零越多。空格表示尚无这类样本。首次击毁按每局至多 110 秒计。各阶段的对手不同。</p>'+(pivot?'<div id="lineage"></div><div id="switchBook"></div>':'');
    $$('[data-cell]').forEach(b=>b.onclick=()=>detail(b.dataset.cell));
    detail(Object.keys(v.cells).sort((a,b)=>v.cells[b].quality-v.cells[a].quality)[0])
 }
 function practice(log){
   const pool=data.elites[4]?.lineage;
   if(!pool)return '';
   const groups=new Map();
   for(const batch of log)for(const [name,record]of Object.entries(batch)){
      if(!name.startsWith('parent/'))continue;
      const id=Number(name.slice(7)),q=groups.get(id)||{id,n:0,w:0,l:0,d:0};
      q.w+=record.win||0;q.l+=record.loss||0;q.d+=record.draw||0;q.n=q.w+q.l+q.d;
      groups.set(id,q)
   }
   if(!groups.size)return '';
   const shown=[...groups.values()].sort((a,b)=>b.n-a.n||a.id-b.id);
   const lines=shown.map(q=>['<button type="button" data-sparring="'+q.id+'">#'+q.id+' · 查看</button>',
     pool[q.id].cell.split('/').map(k=>category[k]).join(' / '),q.n,q.w,q.l,q.d]);
   return '<details class="practice"><summary>领航遇到了哪些陪练　·　'+groups.size+' 种来源，共 '+sum(shown,q=>q.n)+' 局</summary>'+
     '<p class="subtle">按原始策略和它的新变体合并。轮换名额保证每类都有机会上场，再根据以前打得艰难的对手和相近的地图、资金分配其余名额。各组难度不同。这里从领航视角计分，点编号可追溯原始策略。</p>'+
     table('临场转产陪练及变体',['来源','来源的实战分类','训练局数','领航胜','领航负','到时未决'],lines)+'</details>'
 }
 function netPanel(){
   const h=data.policy[version],q=h.reversal,r=h.log,rev=sum(Object.values(q));
   let out='<div class="facts lean">'+fact(nf(h.episodes),'本阶段训练局')+fact(nf(h.steps),'决策样本')+
     fact(r.length,'更新批次')+fact(pct(h.outcome.win,h.episodes),'采样中获胜占比')+'</div><div class="chartGrid">'+
     chartLine(r,v=>v[2]/v[0],'各批次获胜占比','#61e3cf',v=>Math.round(100*v)+'%')+
     chartLine(r,v=>v[4],'动作分布熵','#f4ba6e',v=>v.toFixed(2))+'</div><div class="phaseBars">';
   for(const [vals,label] of [[h.macro,'作战方向'],[h.eyes,'侦察任务'],[h.sea,'海上意图']]){
      if(!Object.keys(vals).length)continue;
      out+='<div><h3>'+label+'</h3>'+Object.entries(vals).sort((a,b)=>b[1]-a[1]).map(([k,n])=>
          '<div class="distribution"><span>'+html(roles[k]||k)+'</span><em><i style="width:'+(n/h.steps*100)+'%"></i></em><b>'+pct(n,h.steps)+'</b></div>').join('')+'</div>'
   }
   out+='</div><p class="subtle">这 '+nf(h.episodes)+' 局共 '+triplet(h.outcome)+'。'+(rev?'其中 '+rev+' 局从真实脚本败局接手，共 '+triplet(q)+'。':'')+
     '动作分布熵反映采样时的选择范围。训练会主动探索风险较大的选项，海上意图不代表实际出航。</p>';
   if(h.prefixes)out+='<p class="subtle">本轮接手 '+h.prefixes+' 个逐帧去重的逆风局面。两轮新增训练使用不同局面，并排除了与本次开发筛选组重合的战况。</p>';
   if(h.schedule?.length){
      const rivals=['adaptive','mutant','screen','native','legacy','mirror','rules','handoff'];
      out+=table('每一批练什么',['批次','转产对手','变体','骚扰','内置','旧版','自对弈','规则','逆风'],
         h.schedule.map((q,i)=>[i+1,...rivals.map(k=>sum(Object.values(q[k]||{})))]));
      out+='<p class="subtle">每批保留各种打法的最低局数，再根据前五批的战果调整下一批的构成。这里的数字表示安排的场数。</p>'+practice(h.schedule);
   }
   $('#policyPanel').innerHTML=out;
   for(const b of $$('[data-sparring]'))b.onclick=()=>{
     archive=4;$('#whichArchive').value='4';heatmap();
     const id=Number(b.dataset.sparring);
     const cell=data.elites[4].lineage[id].cell;
     const choice=$$('[data-cell]').find(c=>c.dataset.cell===cell);
     if(choice)choice.click();
     const target=$('#adversary');
     target.value=String(id);target.dispatchEvent(new Event('change'));
     target.focus({preventScroll:true});$('#lineage').scrollIntoView({block:'start'})
   }
 }
 function table(title,heads,lines){
    return '<div class="scroll"><table class="testTable"><caption>'+title+'</caption><thead><tr>'+heads.map(k=>'<th scope="col">'+k+'</th>').join('')+'</tr></thead><tbody>'+
      lines.map(([a,...row])=>'<tr><th scope="row">'+a+'</th>'+row.map(k=>'<td>'+k+'</td>').join('')+'</tr>').join('')+'</tbody></table></div>'
 }
 function production(s,rows,home,pair){
   const agents=[home,pair].filter((v,j,all)=>all.indexOf(v)===j);
   let quality='';
   const arrivals=[];
   const reports=agents.map(i=>{
     const items=rows.map(r=>r.variants[i]),all=items.map(v=>v.procurement);
     const cash=sum(all,r=>r.amount),mix=[0,1,2,3,4].map(c=>sum(all,r=>r.mix[c]));
     const long=all.filter(p=>p.amount>=3000),high=long.filter(p=>p.mix[0]*10>7*p.amount);
     const fleet=all.map(p=>p.fleet).filter(Boolean),ready=fleet.filter(r=>r[2]);
     const open=fleet.filter(r=>!r[2]&&r[1]>=90),bought=open.filter(r=>r[3]);
     quality+='<p class="subtle"><b>'+html(s.labels[i])+'</b>　观测到巡洋舰或航母的 '+fleet.length+' 局中，'+ready.length+' 局已有反舰机或正在生产。余下能继续观察 90 秒的 '+open.length+' 局里，'+bought.length+' 局在此期间下单反舰机。';
     quality+='共提交 '+nf(sum(all,r=>r.orders))+' 条命令，未受理 '+nf(sum(items,v=>v.bad))+' 条，其中 '+sum(all,p=>p.sold)+' 条能确认与对手同一帧出售冲突。</p>';
     if(all.every(p=>p.deliveries)){
       const bills=all.filter(v=>v.deliveries.ordered),live=bills.filter(v=>v.deliveries.ready);
       const coast=all.filter(v=>v.fleet&&!v.fleet[2]&&v.fleet[1]>=90&&v.fleet[3]);
       arrivals.push([html(s.labels[i]),bills.length,live.length,nf(sum(bills,p=>p.deliveries.ordered)),
            nf(sum(bills,p=>p.deliveries.ready)),coast.filter(v=>v.deliveries.mariner).length+' / '+coast.length]);
     }
     return [html(s.labels[i]),...mix.map(v=>pct(v,cash)),high.length+' / '+long.length];
   });
   return panel('钱花在哪些兵种上','按实际受理的作战单位订单总额计算。基础步兵指步枪兵与火箭兵。建筑、矿车、基地车和工程师不计入分母。反舰机记录只反映生产决策，不能说明是否击沉了舰艇。',
       table('作战投入 · 随筛选条件更新',['研究方','基础步兵','其他步兵','战车','空军','海军','基础步兵占比超七成'],reports)+
       '<p class="subtle">末列仅统计作战单位下单额达到 3,000 的对局。未扣取消和出售退款。败局接手只计算交接后的采购。</p>'+quality+
       (arrivals.length?table('战车、军机和战舰是否到场',['研究方','下单局数','见到出厂的局数','下单数量','确认出厂数量','90 秒内到场的反舰机局数'],arrivals)+
       '<p class="subtle">只统计下单后在己方观察中新出现的可用单位，排除开局部队、基地车、矿车、运兵船和协议增援。间隔内被击毁或交接时无法分辨的单位可能漏记。末列比较首次目击巡洋舰或航母时尚无反舰机及其订单、此后有 90 秒可观察且下单反舰机的场次。</p>':''));
 }
 function trials(){
   let out='';
   for(const [key,tag] of [['resolve','满编决战'],['sortie','标准遭遇战']]){
     if(!data[key]?.length)continue;
     out+=table(tag+' · 每组同一开局，按 0.1 秒读取战况',['动作策略','胜','负','未决','战果改善','战果变差','发生规避或分散'],
      ['关闭规避','观察弹道再躲','分散并躲避','加入转向代价'].map((name,i)=>{
        const q=data[key][i];return [name,q.win||0,q.loss||0,q.draw||0,i?q.better||0:'—',i?q.worse||0:'—',(q.opened||0)+' / '+q.outcomes]
      }));
   }
   if(out)out+='<p class="subtle">改善和变差均与关闭规避相比，排序为胜、未决、负。相同开局的不同走位会影响后续的瞄准、侦察和生产。决战使用无战略网络的领航，标准局使用开发期采购模型。<a href="#g18">开场走位</a>　<a href="#g19">失利案例</a></p>';
   if(data.barrier)out+=table('矿区攻防 · 每项 64 局，含佯攻与正常生产',['围墙策略','胜','负','未决','修过墙','110 秒内损失首车','前一分钟净收入差'],
      ['停建矿墙','确认威胁后建造','提前设防','大图延后设防'].map((name,i)=>{
        const q=data.barrier[i];return [name,q.win,q.loss,q.undecided,q.built,q.early_losses,q.delta_60]
      }))+'<p class="subtle">净收入差采用同一开局下双方实验分支均存续满一分钟的场次，减去墙价，与停建矿墙比较。</p>';
   if(data.sentry?.length===4)out+=table('矿区后续掩护 · 每项 96 局',['守备选择','胜','负','未决','实际增派过守军','110 秒内首车损失','保住 / 新增损失'],
     ['常规回防','受袭后留防','加派早期掩护','再优先补塔'].map((name,i)=>{
       const q=data.sentry[i];return [name,q.win||0,q.loss||0,q.draw||0,q.active||0,q.lost_110||0,i?(q.saved_110||0)+' / '+(q.new_loss_110||0):'—']
     }));
   if(data.retool?.length===5)out+=table('同一生产决策分支 · 仅计触发转产条件的局面',['生产计划','胜','负','未决','下单目标单位','战果改善','战果变差'],
     ['保持原策略','攒机场','攒重工','先补塔再转产','按侦察结果选择'].map((name,i)=>{
       const q=data.retool[i];return [name,q.win||0,q.loss||0,q.draw||0,i?q.used||0:'—',i?q.better||0:'—',i?q.worse||0:'—']
     }));
   for(const [key,title] of [['wake','从可见弹迹提醒后队'],['longarc','仅长弧线提醒后队']])if(data[key])out+=table(title+' · 与已有走位比较',['场次','触发预警分散','原方案胜 / 负','预警后胜 / 负','改善','变差'],
      ['满编决战','标准遭遇战'].map((k,i)=>{
        const q=data[key][i];return [k,(q.activated||0)+' / '+q.matched,(q.base_win||0)+' / '+(q.base_loss||0),(q.win||0)+' / '+(q.loss||0),q.better||0,q.worse||0]
      }));
   if(data.voyage?.length===4)out+=table('移动基地与生产 · 各 '+data.voyage[0].n+' 局',['转场安排','胜','负','未决','展开时不足 500','三分钟内换产线','基础步兵超七成'],
      ['原有调度','途中留款','提前展开','两项都开'].map((name,i)=>{
       const q=data.voyage[i];return [name,q.win||0,q.loss||0,q.draw||0,q.broke+' / '+q.docked,q.by180,q.line+' / '+q.long]
      }))+'<p class="subtle">余额只统计首次转场后成功展开的局。换产线按机场、重工或船厂下单计算。步兵占比只看作战单位下单额达到 3,000 的局。<a href="#g20">机场提前</a>　<a href="#g21">留钱的代价</a></p>';
   if(data.survey?.length===3)out+=table('侦察失联后的复查 · 各 '+data.survey[0].games+' 局',['侦察安排','胜','负','未决','派出复查','一分钟内恢复接触','过早结束','平均失联占比'],
      ['原有侦察','补位侦察','也可调侦察车'].map((name,i)=>{
        const q=data.survey[i];return [name,q.win||0,q.loss||0,q.draw||0,q.sent,q.fixed60+' / '+q.triggered,q.end_early,(q.dark_pct??0)+'%']
      }))+'<p class="subtle">55 秒后，至少 45 秒没更新关键设施位置、另有 1,800 以上资金去向不明时触发。复查到关键目标才算恢复，未满一分钟就结束且尚未恢复的场次单列。失联比例按触发局自第 55 秒起分别计算再取平均。</p>';
   const mark=q=>[q.win||0,q.loss||0,q.draw||0];
   const wt=['胜','负','未决'];
   let more='';
   if(data.zoning){
     const z=data.zoning;
     more+=table('迷雾边界的建厂难题 · '+z.n+' 个旧版曾经部署失败的开局',['选址',...wt,'被拒次数','部署成功次数','机动部队出厂局数'],
       z.counts.map((q,i)=>[i?'避开公共设施':'常规选址',...mark(q),q.error||0,q.placed||0,q.mobile||0]));
   }
   if(data.escortair){
     const all=data.escortair.all,feint=data.escortair.decoy;
     more+=table('保留第一架反舰机的预算 · '+all[0].games+' 局',['应对',...wt,'目击大型舰','已有飞机或订单','90 秒内下单','90 秒内出厂','诱饵局净胜'],
       all.map((q,i)=>[['常规采购','见到大型舰','提早筹备科技'][i],...mark(q),q.identified||0,q.ready||0,
       (q.ninety_order||0)+' / '+(q.room||0),(q.ninety_ready||0)+' / '+(q.room||0),feint[i].net||0]))+
       '<p class="subtle">大型舰指巡洋舰或航母。分母是此前没有反舰机或其订单、接触后仍能观察 90 秒的场次。不同处理会改变后续遭遇。未见任何触发信号的对局沿用对照结果。诱饵组按对手的起手方案划分。</p>';
   }
   if(data.anchorage){
     more+=table('面对鱼雷或炮击，把重要科技建筑放在哪里',['部署方式',...wt,'改选位置的局数','水面改到陆地','30 秒内失去建筑','反舰机出厂局数'],
        data.anchorage.map((q,i)=>[['常规部署','避开鱼雷','同时避开火炮'][i],...mark(q),q.moved||0,q.ashore||0,
        (q.lost||0)+' / '+(q.followed||0),q.marine||0]))+
        '<p class="subtle">选自原先有高价科技建筑订单的海空和高资金开发局。建筑损失包括主动卖出，分母仅计可以跟踪至少 30 秒的新建项目。</p>';
   }
   if(data.siegecamp){
     more+=table('标准局重炮与护卫 · 每组 '+data.siegecamp.counts[0].n+' 局',
        ['后队响应',...wt,'敌方下单重炮','重炮出厂','实弹局数','炮弹数','侦察与护卫在场','后队预警'],
        data.siegecamp.counts.map((q,i)=>[i?'长弧线预警':'只躲直接威胁',...mark(q),q.ordered||0,q.ready||0,data.fireproof?(data.fireproof[i].live||0):'—',data.fireproof?(data.fireproof[i].shots||0):'—',q.protected||0,q.alerted||0]))+
        '<p class="subtle">敌方从常规开局自行攀科技。护卫在场指重炮周围 26 格内同时出现侦察机和坦克或防空车。对出厂局每 0.25 秒检查一次全局回放，按发射单位和弹道核对重炮发出的有伤害炮弹，短暂射击可能漏记。实弹局数按捕捉到至少一枚重炮炮弹统计。领航对长弧线的预警只依据己方可见弹迹。</p>';
   }
   if(data.beach){
     more+=table('生产建筑没有地方展开 · 已筛选的开发局',
       ['脱困方案',...wt,'另寻陆地','机场或重工落成','机动兵种出厂','弃建次数','失去在途基地车'],
       data.beach.counts.map((q,i)=>[i?'优先恢复陆地生产':'按原计划行动',...mark(q),q.triggered||0,q.placed||0,q.new_army||0,q.cancelled||0,q.lost_in_transit||0]));
   }
   if(data.shorekit){
     const plans=['照常行动','留出建造时间','优先重工'];
     more+=table('海岸受阻时能否先开一条产线 · 同组复测',
       ['建造选择',...wt,'触发','机场或重工落成','机动兵种出厂','购买基地车','改善 / 变差'],
       data.shorekit.counts.map((q,i)=>[(i<3?'常规 · ':'避险 · ')+plans[i%3],...mark(q),q.triggered||0,
       q.placed||0,q.new_army||0,q.paid_yard||0,i%3?(q.better||0)+' / '+(q.worse||0):'—']));
   }
   if(data.bridge){
     for(const key of ['upper','new']){
       const arm=data.bridge[key];
       more+=table('基地车长途突袭 · '+(key==='upper'?'原大额条件':'新抽取条件')+' · 各 '+arm[0].n+' 局',
         ['路线',...wt,'触发','一分钟内突袭','中途展开计划','途中损失','改善 / 变差'],
         arm.map((q,i)=>[['保持突袭','先等一等','中途找落脚点'][i],...mark(q),q.trigger||0,q.exposed||0,
                        q.staged||0,q.lost||0,i?(q.better||0)+' / '+(q.worse||0):'—']));
     }
   }
   if(data.anchors){
     const a=data.anchors;
     more+='<p class="subtle">旧版本完整复现 '+a.checked+' 局，共 '+nf(a.ticks)+' 帧。修正侦察评分后，本轮对照有 '+a.same+' / '+a.active+' 局与旧版终局完全一致。以下基地车策略共用新版侦察，同批比较。</p>';
   }
   if(data.lifeboat){
     const m=data.lifeboat.all;
     more+=table('基地车安全展开 · 各 '+m[7].games+' 局',['落地处理',...wt,'反复收车','落地 25 秒内失去基地车','战果改善','战果变差'],
       [[7,'原来策略'],[15,'避免立即收车'],[23,'检查追兵火力'],[31,'两项结合'],[39,'在落脚点建塔'],[63,'三项结合']].map(([k,t])=>{
          const q=m[k];return [t,...mark(q),q.flip||0,q.down25||0,k===7?'—':q.up||0,k===7?'—':q.dn||0]
       }));
   }
   if(data.cashout){
     more+=table('出售救急 · 各 '+data.cashout[0].counts.n+' 局',['出售方式',...wt,'出售次数','24 秒内再买电厂','同批支付目标','目标出厂'],
       data.cashout.map(({counts:q},i)=>[['原来策略','预估电力与队列','同时下单'][i],...mark(q),q.sales||0,q.rebuy_plant||0,
        (q.same||0)+' / '+(q.aim||0),(q.observed||0)+' / '+(q.unit||0)]))+
       '<p class="subtle">卖出并在同一批指令下单，只统计出售时明确指定采购目标的操作。出厂一列为目标是单位、6 秒内下单且出售后 45 秒内在己方视野中新出现的同类单位。</p>';
   }
   if(data.receiptcheck){
     const [before,after]=data.receiptcheck.totals;
     more+='<p class="subtle">另将产生鱼雷机救急订单的 '+data.receiptcheck.records.length+' 个分支，改为先核实研究所已竣工，再从头重打。整局被拒指令从 '+(before.invalid||0)+' 条变为 '+(after.invalid||0)+' 条。以上原始结果保留。</p>';
   }
   if(data.blackout){
     more+=table('打击电网 · 各 '+data.blackout[0].games+' 局',['目标选择',...wt,'下达相关命令的局数','实测停电总秒数','目标消失后仍有电','战果改善','战果变差'],
       ['原来策略','机会优先','谨慎估算'].map((t,i)=>{
          const q=data.blackout[i];return [t,...mark(q),q.ordered||0,nf(Math.round(q.seconds||0)),(q.intact_after||0)+' / '+(q.removed||0),i?q.up||0:'—',i?q.down||0:'—']
       }))+'<p class="subtle">通过赛后回放核对实际电量。命令包括原策略自然选中电厂的情况。目标消失一列统计在供电正常时选中、15 秒内从敌方阵营消失的电厂。停电时长从首次发现可打击机会起计算，受比赛长度和其他战斗影响。未出现机会的开局沿用同场结果。</p>';
   }
   if(data.inlet&&data.coast){
     more+=table('主动试探海空转型 · 各 '+data.inlet[0].n+' 局',['生产策略',...wt,'对手下单巡洋舰','对手下单运兵船','见到巡洋舰或航母'],
        data.inlet.map((q,i)=>{const m=data.coast[i];return [['常规采购','优先克制','侦察后转产'][i],...mark(q),m.Cruiser||0,m.Lander||0,m.saw_capital_ship||0]}));
   }
   if(data.undertest){
     more+=table('逆风接手 · 同一批开发题的不同处理',['应急策略',...wt,'平均收入差'],
       data.undertest.map((q,i)=>[i?'加入逆风网络':'常规应急',...mark(q),nf(q.earn)]))+
       '<p class="subtle">这些开局按不同脚本留出。交接前相同的逐帧战况仍可能重复，正式对照提供单独的去重筛选。</p>';
   }
   if(data.invoices){
     const q=data.invoices;
     more+=table('观察到适合转型的时机后，尝试五种投资',['计划',...wt,'启动专项预算','下单新产线','机动单位到场','损失过矿车','比原计划好','比原计划差'],
       ['normal','wing','drive','income','screen'].map(k=>[actions[k],...mark(q[k]),q[k].opened||0,q[k].new_line||0,q[k].mobile||0,q[k].trucks_lost||0,q[k].better||0,q[k].worse||0]))+
       '<p class="subtle">每个局面从相同状态出发。没有合适矿位时不会为扩矿留钱，发现紧急威胁也可能撤回预算。新产线按整局实际买过重工、机场或船厂统计。到场要求观察到新造的机动作战单位。可直接对照 <a href="newwing.html">先留钱买飞机</a>、<a href="grounded.html">侦察后放弃飞机</a>、<a href="budget.html">先造塔的时间差</a>。</p>';
   }
   if(data.skyroom?.all){
     const study=data.skyroom.all;
     more+=table('岚翼的协议取舍 · 各 '+study[0].games+' 局',['解锁路线',...wt,'信标','首次发现','轰炸','空降','信标接支援','失联占比','协议拒单'],
       ['原有追击路线','信标与轰炸','信标与空降'].map((t,i)=>{
         const v=study[i];
         return [t,...mark(v),v.flare||0,v.reports||0,v.strikes||0,v.drop||0,v.combo||0,pct(v.dark_seconds,v.time),v.refused||0]
       }))+'<p class="subtle">信标、首次发现、轰炸、空降与配合统计确认发生的局数。目标首次出现于信标范围时，也可能同时被普通侦察发现。配合要求在信标持续的 9 秒内，后续指令落在同一区域。失联占比从第 55 秒起计算，按研究方决策时钟采样，统计连续至少 45 秒没看到敌方主要产线或基地车的时间。</p>';
   }
   if(data.landfall?.length){
     more+=table('复测布置和施放失败的指令 · 针对性选取的局面',['保护方式',...wt,'布置失败','技能失败','恢复陆上生产线','电厂延伸尝试','改善','变差'],
        data.landfall.map((r,i)=>[['原版本','检查占地和弹种','增加电厂延伸'][i],...mark(r),r.place,r.use,r.ready,r.link,i?r.better:'—',i?r.worse:'—']))+
        '<p class="subtle">包含旧海岸选址题和训练中反复失败的对局，不能推算常规胜率。每局保留对局条件与随机种子，接手前的失误不计。恢复生产线指控制期间至少一次成功放下兵营、重工或机场，未必是首座。技能和布置失败按指令统计。延伸和恢复按对局统计。</p>';
   }
   if(data.initiative?.groups?.all){
     const results=data.initiative.groups,h=data.initiative.waves,last=h[h.length-1];
     more+='<section id="investment-check"><h3>追击中断之后，优势留住了吗？</h3>'+
           '<p class="subtle">用 '+last.matches+' 局对抗搜索不同的撤退、海上设防和反攻方式，保留 '+last.occupied+' 种实际行动组合。随后用同一策略网络分组测试，每一行都保留上一行的改动。每局双方同额起步，玩家私人录像不参与。</p>';
     for(const [key,title] of [['fresh','新开局'],['rehearsal','从历史开发对局挑出的难题'],['common_lead','改动前已领先的共同局面'],['counter','地面与空中反击'],['patrol','装甲袭扰陪练']]){
       const records=results[key];
       if(!records)continue;
       more+=table(title+' · 每组 '+records[0].n+' 局',['决策',...wt,'双矿均配车','达到二级科技','重舰到场','间隔补机','改进','退步'],
            records.map((q,i)=>[['沿用追击','先保投资','避开防空','保留矿车与限制维修','紧急回防与防反占'][i],...mark(q),q.refinery,q.tech,q.naval,q.serial,i?q.better:'—',i?q.worse:'—']));
     }
     more+='<p class="subtle">共同领先仅取各组首个不同指令之前的时间点。双矿配车表示两座精炼厂同时有指定矿车，部分矿车可能仍在路上。在 70 至 240 秒内，己方有分配了矿车的精炼厂，累计收入至少为对方收入减 400，且可战兵力价值多 860 以上，或同时多一座已配车的矿和 200 以上兵力价值。这个子集和反击子集与总样本有重叠。</p>'+
           '<p class="subtle">间隔补机指 240 秒内连续四次购买直升机，间隔 21 到 100 秒，其间没有开新矿、升级科技、建造重工或船厂、购买远射程火力等订单。它只是消费记录，无法据此认定飞机被击落。重舰到场按实际观察到新造的巡洋舰或航母统计。</p>';
     if(data.initiative.wings){
       more+='<h4>直升机损失记录</h4>';
       for(const [tag,label] of [['fresh','新开局'],['rehearsal','历史难题'],['common_lead','共同领先']]){
         const flights=data.initiative.wings[tag];
         if(!flights)continue;
         more+=table(label+' · 每组 '+flights[0].n+' 局',['决策','下单局数','出厂架数','损失架数','独飞损失','在役达到三架的局数','同地接连损失的局数','最长连续损失'],
             flights.map((v,i)=>[['沿用追击','先保投资','避开防空','保留矿车与限制维修','紧急回防与防反占'][i],v.sampled,v.aircraft,v.dead,v.solo,v.formed,v.repeated,v.longest||'—']));
       }
       more+='<p class="subtle">在下单过直升机的对局里，逐帧核对出厂和阵亡事件。独飞表示从出厂到损失，全地图都没有第二架己方直升机与它同时在役。仍可能有地面、舰船或其他空军支援。</p>'+
             '<p class="subtle">同地接连损失指连续三次直升机损失都是独飞，首尾相隔至多 240 秒，三个损失地点两两相距不超过 28。连续多次符合条件时合并为一段。仅凭阵亡地点无法确定击落者或交换价值。</p>';
     }
     more+='</section>';
   }
   for(const e of (data.selection||[])){
     const t=phases[e.phase];
     more+=table(t+' · 独立的开发题',['候选',...wt,'改善','变差','低资金净胜','海堤净胜','岚翼净胜','机动单位到场'],
       e.stats.all.map((q,i)=>[(!i?'起点':methodLabel(e,i)),
          ...mark(q),i?q.better:'—',i?q.worse:'—',e.stats.low[i].net,e.stats.seawall[i].net,e.stats.gale[i].net,q.mobile??'—']));
     if(e.early){
       more+='<p class="subtle">本轮所有方案沿用上轮入选的策略网络，并共同'+({63:'检查焚道弹落点和友军位置',575:'校验焚道弹落点、友军位置和中立设施占地',1599:'校验焚道弹落点、友军位置和中立设施占地，必要时用电厂延伸建造范围'}[e.guard&2047]||'采用新版本的指令校验')+(e.guard&2048?'，扩矿和科技有独立留款':'')+(e.guard&4096?'，机群会避开已知防空火力':'')+'。</p>';
       more+=table('开局 60 秒内 · 首辆增援坦克或首架直升机',
         ['候选','先精炼厂','下单','到场','新增到场','失去到场','双方均到场','时间差中位数','丢首矿车'],
         e.early.map((q,i)=>[methodLabel(e,i),q.mine,q.orders,q.ready,i?q.added:'—',i?q.gone:'—',i?q.paired:'—',
         !i||q.seconds==null?'—':(q.seconds>0?'+':'')+nfTime(q.seconds)+' 秒',q.lost]))+
         '<p class="subtle">双方起始资金相同，每 '+e.period+' 秒可以下令。发生威胁或预算不足时允许回到常规建造。新增和失去均相对这一轮的起点计算。时间差仅比较两种策略在 60 秒内都看见新坦克或直升机出厂的局面，负数表示提前。开局部队与协议增援不计。新增到场不代表取得胜利。</p>';
     }
     if(e.phase==='dock'&&e.methods?.length===7){
       const all=e.stats.all,delta=all[3].mobile-all[1].mobile;
       const tie=data.deployment?.promotions?.[0]===3&&[1,2,3].every(i=>all[i].win===all[3].win&&all[i].loss===all[3].loss);
       const reason=tie&&delta>0&&e.stats.seawall[1].net===e.stats.seawall[3].net?
         '方案 1、2、3 同为 '+all[3].win+' 胜 '+all[3].loss+' 负。方案 3 在海堤的净胜与方案 1 持平，机动单位到场多 '+delta+' 局。选它开始下一轮。':'';
       more+='<p class="subtle">低资金指至多 8,200。各方案共享守矿、落地保护、出售检查、估算电力和长弹道预警。'+reason+
           '看 <a href="#g52">只剩基地车</a>、<a href="#g53">机场续战</a> 和 <a href="#g54">没能清场</a>。</p>';
     }
   }
   if(more)out+='<details class="trials-extra"><summary>更多开发对照　·　选址、运营、逆风与训练选拔</summary>'+more+'</details>';
   return out?panel('开发期配对对局','这些对局用于取舍策略。测试过的候选不一定进入最终版本，和冻结测试分开统计。',out):'';
 }
 function drills(){
   const shots=data.battery, walls=data.walls;
   if(!shots&&!walls)return '';
   let body='';
   if(shots){
      const {all,foot,armor,track}=shots.score;
      body+=table('炮击演练 · 每种应对各 '+all.groups+' 个局面',
        ['应对方式','步兵阵亡 / '+foot.groups*6,'车辆损失 / '+armor.groups*4,'小队无伤','重新瞄准时无伤','合计损失耐久'],
        ['原地坚守','观察弹道再躲','仅预先分散','预先分散再躲'].map((m,i)=>[m,foot.died[i],armor.died[i],all.clean[i]+' / '+all.groups,track.clean[i]+' / '+track.groups,nf(all.lost[i])]));
      body+='<p class="subtle">双方先就位，炮手再向步兵或战车原来的坐标开火。迫击炮和自行火炮另测重新选目标，重炮和火箭炮另测派侦察机前出。全部 '+shots.checked+' 段共核验 '+nf(shots.ticks)+' 帧。同一局面只有规避方式不同。两军的基础耐久和起始位置有差异。<a href="#g14">对照重炮</a>　<a href="#g15">对照迫击炮</a>　<a href="#g16">战车规避</a>　<a href="#g17">炮手重新瞄准</a></p>';
   }
   if(data.column){
      const c=data.column;
      body+=table('穿过炮火 · 每项 32 组，合计 160 个单位',['应对方式','存活','抵达过集结点','抵达后仍存活','炮手开火','后队分散次数'],
        ['关闭规避','分散并躲避','额外提醒后队','只对长弧线提醒后队'].slice(0,c.score.length).map((name,i)=>{
         const q=c.score[i];return [name,q.survived,q.arrivals,q.completed,q.shots,q.warned||0]
        }));
      body+='<p class="subtle">先头部队与后队出发前遭遇炮击。对比穿过正面和侧向移动，查看多少单位能活着到达集结区。枪炮手按视野重新选择目标。逐帧核验 '+c.checked+' 段，共 '+nf(c.ticks)+' 帧。</p>';
   }
   if(walls){
      body+=table('矿道演练 · 守军调离，观察到 119 秒',['进攻方式','无墙时矿车存活','有墙时矿车存活','修墙支出','扣墙价后场均多收'],
        [['MCV','基地车碾压'],['Scout','侦察车射击']].map(([key,txt])=>{
          const x=walls.score[key];return [txt,...x.kept.map(a=>a+' / '+x.n),x.cost.join(' 至 '),(x.diff>0?'+':'')+nf(x.diff)]
        }));
      body+='<p class="subtle">双地图与双出生位，双方各 4,000。矿车必须在场且仍存活。收入差只计算实收矿款与墙价。全部 '+walls.checked+' 段共核验 '+nf(walls.ticks)+' 帧。<a href="#g13">看矿道对照</a></p>';
   }
   return panel('躲炮与守矿','受控演练分别测量伤亡、抵达情况和收入，独立于完整对局的胜负统计。',body)
 }
 function vision(){
   if(!data.outlook)return '';
   const labels={air:'空军',sea:'舰队',armor:'装甲',infantry:'步兵',fort:'火力据点',defence:'防空',incursion:'基地受压',mobile:'敌方基地车'};
   const row=(label,stats)=>[labels[label],pct(stats.rate,1),...['previous','model','new_previous','new_model'].map(k=>stats[k].toFixed(4))];
   const body=table('预测误差 · 分数越低越好',['威胁','后续出现占比','基准','网络','当前证据不足时的基准','当前证据不足时的网络'],Object.entries(data.outlook).map(([k,s])=>row(k,s)));
   return panel('接下来可能看到什么','用己方侦察和收支记录预测未来 8 至 60 秒内能观察到的威胁。用下一批训练局检查预测。分数为预测概率与事件结果之间的均方误差。基准按当前是否已有明显迹象，分别使用历史出现频率。',body+'<p class="subtle">预测目标是后续侦察和战斗中能发现的迹象。视野覆盖和侦察路线也影响分数。</p>')
 }
 const phases={dock:'战术组合',mixed:'联合训练',playoff:'多风格自对弈',departure:'首批增援能否更早到场'};
 const armName=(phase,i)=>!i?'沿用原版':phase==='dock'?'方案 '+i:'第 '+i*(phase==='mixed'?8:4)+' 批';
 function methodLabel(e,i){
   if(e.phase==='departure')return ['沿用原版','经济先行','先出直升机','先出战车','按预算与路程选择'][i];
   if(!i||e.phase!=='dock')return armName(e.phase,i);
   const s=e.methods?.[i]||'',rules=[];
   if(s.includes('portfolio1'))rules.push('放宽开船厂与远征限制');
   if(s.includes('shift-adapt'))rules.push('按需预留转产费用');
   if(s.includes('bursar/'))rules.push('投资网络');
   if(s.includes('rescout2'))rules.push('失联后复侦');
   return '方案 '+i+' · '+(rules.join('与')||'先估算远征成本')
 }
 function deployment(){
   const ref=data.deployment;
   if(!ref)return '';
   const labels={industry:'开局投资',expedition:'运兵船任务',navigation:'基地车行动',outlook:'威胁预测',procurement:'兵种采购',investment:'第二条产线',comeback:'逆风决策'};
   const plan=ref.settings;
   const trained=['作战方向','侦察目标',...ref.extra.map(k=>labels[k])];
   const rules=['矿道围墙','火力规避','电力与建造检查'];
   if(plan.safety&8)rules.push('展开后短暂停留');
   if(plan.safety&16)rules.push('受威胁时更换落脚点');
   if(plan.safety&32)rules.push('前沿架塔');
   if(plan.safety&128)rules.push('岸边恢复生产');
   if(plan.safety&512)rules.push('检查中立设施预留地');
   if(plan.safety&1024)rules.push('用电厂延伸海岸建造范围');
   if(plan.safety&2048)rules.push('追击时留出矿款');
   if(plan.safety&4096)rules.push('机群避开防空');
   if(plan.safety&8192)rules.push('维持矿车展开与控制维修支出');
   if(plan.safety&16384)rules.push('就地拦截与防止矿区被反占');
   if(plan.safety>>15)rules.push(...groundPolicy.filter((_,i)=>plan.safety&(1<<(15+i))));
   if(plan.transition==='adapt')rules.push('按需预留转产费用');
   if(plan.portfolio&4)rules.push('估算远征成本');
   if(plan.portfolio&8)rules.push('优先投产首矿');
   if(plan.portfolio&48)rules.push((plan.portfolio&48)===48?'按预算与路程提前投产':plan.portfolio&16?'提前部署航空':'提前部署装甲');
   if(plan.rescout)rules.push('失联后复侦');
   if(plan.sentry)rules.push('留兵护矿');
   if(plan.sale_policy===2)rules.push('出售后同批采购');
   if(plan.siting)rules.push('研究所避开海上威胁');
   if(plan.grid_policy)rules.push('估算敌方电力');
   if(plan.fleet_cover)rules.push('反舰留款');
   if(plan.air_plan)rules.push(plan.air_plan===1?'信标与航线轰炸':'信标与空降配合');
   if(plan.evasion&16)rules.push('长弹道后队预警');
   const body=ref.promotions.map((index,j)=>{
     const e=data.selection[j],start=e.stats.all[0];
     if(index===null)return [phases[e.phase],'另行组合','—','—','—'];
     const q=e.stats.all[index];
     return [phases[e.phase],methodLabel(e,index),triplet(q),!index?'—':q.better+' / '+q.worse,
             (q.net>start.net?'+':'')+(q.net-start.net)]
   });
   const checks=data.gradients;
   const proof=checks?.length?'<details class="practice"><summary>重算 PPO 更新　·　'+sum(checks,x=>x.batches)+' 批逐批一致</summary>'+
      table('从各阶段的初始权重和决策轨迹重新计算',['训练阶段','重算批数','决策数','未决策局数','与发行版主网络相同','末批校验码前缀'],
       checks.map(r=>[iterations[r.phase],r.batches,nf(r.steps),r.empty,r.same.map(n=>n?'第 '+n+' 批':'初始权重').join('、')||'—',
                      '<code>'+html(r.last.slice(0,16))+'</code>']))+
      '<p class="subtle">每批计算后都核对完整策略文件的校验码。比对发行版时只看作战、侦察和海上选择共用的网络参数。空白表示该阶段没有完全相同的主网络。有的对局来不及下达第一次决策，保留胜负但不更新网络。源码包附有重算数据和方法。</p></details>':'';
   return panel('游戏里的终极 Bot · 领航','标准遭遇战只使用一套选定策略。陪练可以试出许多打法，领航每次根据己方看到的情况做选择。', 
      '<div class="optionGrid"><section><h3>通过对局学习</h3><p>'+trained.map(html).join('、')+
      '。</p></section><section><h3>由游戏规则与战术逻辑处理</h3><p>'+rules.map(html).join('、')+'。</p></section></div>'+
      table('选拔记录 · 各轮采用不同的开发开局',['轮次','保留方案','胜负记录','改善 / 退步','净胜变化'],body)+
      '<p class="subtle">每行只和该轮起点对照。净胜为胜场减负场，打到时限仍未决计 0。保留原版时，改善与退步留空。各备选方案见下方「更多开发对照」。<br>入选模型校验码　'+html(ref.sha256.slice(0,16))+'…</p>'+proof)
 }
 const groundPolicy=['绕开坚固阵地','派兵抢楼','留钱投产重工','装甲驻防矿口','围墙内补车','护送与追踪','守住唯一收入','败退后重组','协调扩矿预算','按路程调整','基地车中途展开','护送矿车到中路','先保护卸矿口','防守生产区入口','预防早期空袭','出发前估算可用资金'];
 const landFamily={garrison:'驻军与坦克护送',scout:'车辆突袭',classic:'常规与内置对手',phoenix:'归潮变体',partner:'旧策略',mix:'同系对抗',replies:'反制陪练',land:'移动设防',island:'海空迂回',adaptive:'主动应对',outpost:'据点守军',mirror:'对称对战',defense:'固守',mobile:'机动作战'};
 function formation(n){
   return groundPolicy.filter((_,i)=>n&(1<<i)).join('、')||'沿用上轮追击策略';
 }
 function positionStudy(){
    const p=data.position;
    if(!p?.rows?.length)return '';
    const groups=[...new Set(p.rows.map(r=>r.group))].map(t=>[t,landFamily[t]||t]);
    const title=i=>i===0?'上轮对照':'方案 '+i+(p.chosen===i?' · 入选':'');
    return panel('占住路口，能多开一座矿吗？',
       '从相同地图、座位、双方阵营和资金起步，比较 '+p.rows.length+' 组开发对局。每组使用同一对手，它会随新局面改变行动。每 '+(p.ticks/20)+' 秒决策，最长 '+p.limit+' 秒。该批结果参与筛选，独立测评见实战测试。',
       '<div id="landStudy"><div class="filters">'+choices('landProfile','研究方案',p.steps.map((n,i)=>[i,title(i)]).slice(1),p.chosen||1)+
       choices('landSpending','每方资金',[['any','全部'],['low','4,000 至 5,499'],['mid','5,500 至 13,999'],['full','14,000 及以上']],'any')+
       choices('landFamily','对手策略',[['any','全部'],...groups],'any')+'</div><div id="landRows"></div></div>');
 }
 function showLand(){
    if(!$('#landRows'))return;
    const p=data.position,which=Number($('#landProfile').value),family=$('#landFamily').value,band=$('#landSpending').value;
    const pool=p.rows.filter(row=>(family==='any'||family===row.group)&&(band==='any'||band===(row.cash<5500?'low':row.cash<14000?'mid':'full')));
    const rows=$('#landRows');
    const chosen=which===p.chosen?' · 入选下一轮':'';
    rows.innerHTML='<p class="subtle">方案 '+which+chosen+'　'+formation(p.steps[which])+'</p>';
    if(!pool.length){rows.innerHTML+='<p>没有符合这两个条件的开局。可将资金或对手改为全部。</p>';return}
    const score={win:1,draw:0,loss:-1};
    const gain=g=>score[g.variants[which].outcome]-score[g.variants[0].outcome];
    const adults=pool.filter(g=>g.variants[which].earned300!=null&&g.variants[0].earned300!=null);
    const mark=i=>{
       const games=pool.map(r=>r.variants[i]),amount=k=>games.filter(x=>x[k]!=null).length;
       const mean=adults.length?nf(Math.round(sum(adults,g=>g.variants[i].earned300)/adults.length)):'—';
       return [i?'方案 '+i:'上轮对照',triplet(counts(pool,i)),amount('occupied'),amount('center'),amount('double'),amount('triple'),
           games.filter(x=>x.longest>=40).length,amount('tank'),amount('tech'),mean];
    };
    const plus=pool.filter(g=>gain(g)>0).length,minus=pool.filter(g=>gain(g)<0).length;
    rows.innerHTML+=table(pool.length+' 组　改善 '+plus+'　退步 '+minus+'　结果相同 '+(pool.length-plus-minus),
     ['方案','战果','有人驻军','中矿落地','双矿','三矿','断矿 ≥ 40 秒','买坦克','二级科技','前五分钟平均收入'],[mark(0),mark(which)])+
      '<p class="subtle">双矿与三矿按同时分配了矿车的精炼厂数统计，可能有车仍在路上。驻军按每半秒采样时己方有乘员的楼房统计，含临时堡垒。中矿落地统计精炼厂在中线矿位放置成功的局数，未要求一直守住。断矿指曾经配车，随后连续至少 40 秒没有任何配车矿厂且现金不足 650。前五分钟收入只比较双方分支都记录到 300 秒的 '+adults.length+' 组，含中立设施收益。胜优于未决，未决优于负。</p>';
    const board=pool.slice().sort((a,b)=>Math.abs(gain(b))-Math.abs(gain(a))||a.number-b.number);
    const label=k=>k==='gale'?'岚翼':'海堤';
    rows.insertAdjacentHTML('beforeend','<div class="filters">'+choices('landMatch','同一开局',board.map(g=>[g.number,'#'+g.number+'　'+(gain(g)>0?'改善':gain(g)<0?'退步':'持平')+'　'+label(g.f)+' 对 '+label(g.ef)+'　'+nf(g.cash)]),board[0].number)+'</div><div id="landEntry"></div>');
    function select(){
       const g=pool.find(t=>t.number===Number($('#landMatch').value));
       const time=x=>x==null?'—':Math.floor(x/60)+':'+String(Math.floor(x%60)).padStart(2,'0');
       const tag=html(landFamily[g.group]||g.group)+' · '+(g.map==='strait'?'海峡':'海湾')+' · '+(g.side?'东侧':'西侧')+' · 每方 '+nf(g.cash);
       const crumb=i=>{
          const v=g.variants[i],scoreName={win:'胜',loss:'负',draw:'未决'};
          return [i?'方案 '+i:'上轮对照',scoreName[v.outcome]+' · '+time(v.duration),
               ...['held','repelled','bypass','pivot','center','double','factory','tank','tech'].map(k=>time(v[k])),time(v.longest)];
       };
       $('#landEntry').innerHTML=table(tag,['过程','结局','抢楼成功','被阻','绕行','基地转向','中矿落地','双矿','买重工','买坦克','二级科技','最长断矿'],[crumb(0),crumb(which)])+
         '<p class="subtle">时间显示到整秒。抢楼、被阻、绕行和基地车转向中路取自专项行动记录。横线表示没有对应记录。普通驻军也计入上表，未必触发抢楼任务。中矿时间取成功放置的指令，不含途经和下单。买重工、买坦克按付款时间。对局数据包的 strategy/landreview/positions.csv 保留每一场的原始读数与回放校验值。</p>';
    }
    $('#landMatch').onchange=select;
    select();
 }
 function runwayStudy(){
   const r=data.runway;
   if(!r)return '';
   const labels={0:'沿用开局',2:'够钱先建机场',4:'按路程选空军或装甲'};
   const title=index=>html(labels[r.options[index]])+(index===r.selected?' · 入选':'');
   const positive=x=>(x>0?'+':'')+x;
   const block=(group,prompt)=>{
     const list=r.groups[group],base=list[0];
     return table(prompt+'　每套 '+base.n+' 局',
       ['开局','战果','净胜变化','改善 / 退步','一分钟内出车或飞机','两分钟内丢首辆矿车','直升机出厂','其中阵亡','其中单机阵亡','同区连续损失'],
       list.map((s,i)=>[title(i),triplet(s),i?positive(s.net-base.net):'—',i?s.better+' / '+s.worse:'—',s.ready+' 局',s.worker+' 局',s.flights+' 架',s.lost+' 架',s.alone+' 架',s.repeated+' 局']));
   };
   const x=r.groups.desktop,y=r.groups.combined;
   return panel('提早造飞机，还能守住矿车吗？',
     '首轮每 0.25 秒决策一次，复测改为实机的 0.1 秒，同时换一批开局。每组的三条路线面对相同对手，双方资金相等。两轮的对局不同，不能用轮次差值衡量反应速度的作用。',
     '<div id="runwayStudy"><div class="facts">'+fact(html(labels[r.options[r.selected]]),'按两轮结果入选')+
        fact(x[0].n,'复测开局数')+fact(y[0].n,'两轮合计开局数')+
        fact(x[r.selected].worker+' / '+x[r.selected].n,'入选路线复测早期丢首辆矿车')+'</div>'+
        block('desktop','实机节奏复测')+
        '<details><summary>对照首轮、两轮合计、地图与阵营</summary>'+
          block('initial','首轮筛选')+block('combined','两轮合计')+block('strait','海峡 · 两轮')+block('bay','海湾 · 两轮')+block('gale','指挥岚翼 · 两轮')+block('seawall','指挥海堤 · 两轮')+'</details>'+
        '<p class="subtle">净胜变化以沿用开局的胜场减负场为基准。改善和退步按同组胜、未决、负的次序比较。要换开局，复测和合计的净胜都要提高，合计胜场不能减少，同区连续损失最多增加两局。通过后先比合计净胜，再比胜场、早期丢首辆矿车局数和同区连续损失局数。两轮都用于选型，独立检验见实战测试。</p>'+
        '<p class="subtle">每半秒检查一次己方单位，第一辆矿车编号消失才算丢车。出车或飞机只计首辆新造坦克或首架新造直升机。单机阵亡指从出厂至被击落，场上始终没有第二架己方直升机，仍可能有地面支援。同区连续损失指连续三架都符合该条件，阵亡间隔总计不超过 240 秒，位置两两相距不超过 28。更多明细见数据包内的 strategy/runwaycheck/detail.json。</p></div>');
 }
 function training(){
   const e=sum(data.elites,x=>x.log.at(-1).matches),total=sum(data.policy,x=>x.episodes),examples=sum(data.policy,x=>x.steps);
   $('#training').innerHTML=lead('训练记录　/　标准遭遇战','从不同开局学会临场选择','先让陪练尝试不同战术，再训练作战方向、侦察目标和海上任务。同一局面还会分成几条路线，比较每个决定的后果。训练和复测都使用游戏裁判，玩家录像没有用于更新参数。')+
     '<div class="facts">'+fact(nf(e),'多样性进化对局')+fact(nf(total),'PPO 训练对局')+fact(nf(examples),'策略决策样本')+fact(nf(sum(data.options,x=>x.n)),'同局面分支组数')+'</div>'+
     deployment()+positionStudy()+runwayStudy()+drills()+trials()+panel('陪练的战术分布','MAP-Elites 根据实际打出来的战术分类。前三阶段看主力类型、基地迁移、驻军时间和首次击毁节奏。之后另测绕墙和临场转产。每类只留综合评分最高的策略，防止训练对手只剩一种开局。','<div class="filters">'+choices('whichArchive','陪练阶段',phaseNames.map((q,i)=>[i,q]),archive)+'</div><div id="archivePanel"></div>')+
     panel('策略网络的训练记录','PPO 会按对局反馈更新决策概率。训练包含自对弈、延迟起步和真实败局接手，难度随阶段变化。批次胜率仅描述采样过程。','<div class="filters">'+choices('whichPolicy','训练阶段',iterations.map((q,i)=>[i,q]),version)+'</div><div id="policyPanel"></div>')+
     vision()+panel('同一局面，换一个决定','下表使用分组交叉验证。一次决策的全部分支放在同一折。开发过程比较过多组参数，表中表现会偏乐观，最终对战请看实战测试。','<div class="optionGrid">'+data.options.map((item,i)=>{
       const text=['不派运兵船','规则分配','原地发展','维持原策略','常规采购','常规生产'][i];
       return '<section><h3>'+options[i]+'　<span>'+item.n+' 组</span></h3><p>'+text+'　'+triplet(item.base)+'</p>'+bar(item.base)+
        '<p>模型选择　'+triplet(item.chosen)+'</p>'+bar(item.chosen)+'<div class="subtle"><span class="win">'+item.plus+' 组改善</span>　<span class="loss">'+item.minus+' 组变差</span></div>'+
        '<div class="parts">'+Object.entries(item.counts).sort((a,b)=>b[1]-a[1]).map(([k,v])=>'<span>'+html(i===2&&k==='coast'?'绕海穿插':actions[k]||k)+' <b>'+nf(v)+'</b></span>').join('')+'</div></section>'
     }).join('')+'</div>')+
     '<footer>以上数字分阶段列出。同一开局可以在不同训练阶段重用，不能相加当成互相独立的测试局数。开发分支包含失败实验。<a href="#score">查看实战测试 →</a></footer>';
   $('#whichPolicy').onchange=e=>{version=Number(e.target.value);netPanel()};
   $('#whichArchive').onchange=e=>{archive=Number(e.target.value);heatmap()};
   for(const id of ['landProfile','landSpending','landFamily'])if($('#'+id))$('#'+id).onchange=showLand;
   showLand();netPanel();heatmap()
 }
 scores();training()
})();
