'use strict';
(()=>{
const D=window.SCORES,el=k=>document.getElementById(k),txt=(k,v)=>el(k).textContent=v;
if(!D){txt('why','请将 scores10.js 与页面保存在同一文件夹。');return}
const safe=v=>String(v).replace(/[&<>"']/g,t=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'})[t]);
const nf=n=>n.toLocaleString('zh-CN'),sg=(v,n=1)=>(v>0?'+':'')+v.toFixed(n),fmt=x=>x<.0001?'< 0.0001':'= '+x.toPrecision(3),pc=(x,n)=>(100*x/n).toFixed(1)+'%';
const col=x=>x>0?'positive':x<0?'negative':'neutral';
const names={nonNeural:'保留规则与线性评分',routeRules:'保留路线规则',funding:'采购调整',repeat:'再次看预算',mainOnly:'仅主策略',off:'全部关闭',shipped:'原版完整策略','shipped:no-ppo':'只关 PPO',flotilla:'中路试玩版',challenger:'入选版本',sameRules:'新规则与旧权重',sameRulesOff:'新规则全关网络',seawall:'海堤',gale:'岚翼',strait:'海峡',bay:'海湾',native:'内置陪练',old:'早期对手',danger:'据点与扰矿',navy:'海上对手',own:'策略变体',tech:'机动对手',opening:'不同开局',foe:'专项陪练',blind:'未见对手',helm:'历史领航',behind:'逆风',lead:'领先',
ambush:'诱敌伏击',rotate:'轮换扰矿',blackout:'断电突袭',battery:'远程驻军',pivot:'转型攻势',coast:'海岸机动',field:'野战版',patrol:'巡防版',impossible_full:'全力不可能',impossible_attack:'进攻型不可能',Phoenix:'归潮',Breaker:'破阵',Roller:'碾压突袭',Nomad:'游牧开局',town:'驻军抢楼',outpost:'前哨控制',raider:'小队扰矿',bulwark:'路口攻防',industry:'产线转型',mobile:'机动混编',builder:'建设变体',maneuver:'机动转移',rival:'同系变体',
guard10:'空投避险',guard01:'驻军射程',guard11:'空投及驻军',supply:'采购响应',estimate:'多阶段选策',filtered:'阶段筛选',strict:'谨慎选策',combined:'规则组合',integrated:'综合候选',cash_band:'资金',f:'己方阵营',map:'地图',group:'战术类型',other:'对手'};
const label=id=>names[id]||(/^epoch\d+$/.test(id)?'第 '+id.slice(5)+' 次更新':/^blind\d$/.test(id)?'未见对手 '+(Number(id.slice(-1))+1):id);
const buttons=(slot,entries,index,onClick)=>{
 el(slot).innerHTML=entries.map((x,i)=>'<button type="button" aria-pressed="'+(i===index)+'">'+safe(x)+'</button>').join('');
 [...el(slot).children].forEach((b,i)=>b.onclick=()=>{onClick(i);el(slot).children[i].focus({preventScroll:true});el(slot).children[i].scrollIntoView({block:'nearest',inline:'nearest'})})
};
let study,test;
function chooseView(index){
 study=D.views[index];
 buttons('views',D.views.map(q=>q.title),index,chooseView);
 txt('question',({wiring:'保留相同规则，神经网络能多赢几局？',history:'模型开关能多赢几局？',recheck:'换一批对手，网络还管用吗？',lead:'领先后能把优势变成胜利吗？',behind:'落后时，网络能帮忙翻盘吗？',blind:'这轮训练让领航更强了吗？',transfer:'同一段战局，谁接手更好？'})[study.name]);
 txt('batch','等资对局　/　'+nf(study.n)+' 组');
 txt('samples',(study.name==='wiring'?'新增核验 ':'已核验 ')+nf(study.checked)+' 场 · '+nf(study.ticks)+' 帧');
 txt('why',study.description);
 txt('hash','本组题单摘要　'+study.hash);
 chooseMode(0);
}
function version(letter,key,z){
 const v=['win','loss','draw'].map((name,i)=>z[i]?'<i class="'+name+'" style="flex:'+z[i]+'"></i>':'').join('');
 return '<div><div class="mode-name"><span class="box '+(letter==='B'?'alt':'')+'">'+letter+'</span>'+safe(label(key))+'</div>'+
 '<div class="rate-line"><span class="rate">'+pc(z[0],test.n)+'</span><span class="record">'+z[0]+' 胜 '+z[1]+' 负 '+z[2]+' 未决</span></div><div class="rail">'+v+'</div></div>';
}
function chooseMode(k){
 test=study.rows[k];
 buttons('modes',study.rows.map(r=>r.title),k,chooseMode);
 const t=test,v=t.gain,[lo,hi]=t.range,check=t.adjusted??t.p;
 const sign=check<.05&&(lo>0||hi<0),formal=t.main||t.adjusted!=null;
 const phrasing=!formal?'探索性比较，仅作参考':sign?(lo>0?'本组支持胜率提高':'本组支持胜率下降'):'尚不能确认稳定增益';
 el('versions').innerHTML=version('A',t.a,t.old)+version('B',t.b,t.new);
 el('gain').className=col(v);
 el('gain').innerHTML=sg(v,2)+'<small>个百分点</small>';
 txt('verdict',phrasing);
 txt('budget',(t.adjusted!=null?'Holm 调整后 ':'')+'p '+fmt(check)+'　·　'+(t.main?'主比较':formal?'辅助比较':'描述性结果'));
 const lim=Math.max(5,Math.ceil(Math.max(-lo,hi)/5)*5),x=n=>50+50*n/lim;
 el('interval').innerHTML='<div class="axis '+col(v)+'" aria-label="配对胜率差区间"><span class="bar" style="left:'+x(lo)+'%;width:'+(x(hi)-x(lo))+'%"></span><span class="marker" style="left:'+x(v)+'%"></span></div><div class="row"><span>−'+lim+'</span><span>0</span><span>+'+lim+'</span></div>';
 let line='保守 95% 区间为 '+sg(lo,2)+' 到 '+sg(hi,2)+' 个百分点。';
 if(lo<=0&&hi>=0)line+='区间跨过零，仍可能没有收益。';
 if(study.name==='blind'&&t.main&&D.verdict)line+=D.verdict.eligible_for_release?'候选通过发布门槛。':'候选未通过全部发布门槛，保留原版。';
 txt('meaning',line);
 const verdicts=['win','draw','loss'],word={win:'胜',loss:'负',draw:'未决'};
 let cells='<span>A　↘　B</span>'+verdicts.map(q=>'<span>B '+word[q]+'</span>').join('');
 verdicts.forEach((old,i)=>{
 cells+='<span>A '+word[old]+'</span>';
 verdicts.forEach((next,j)=>{
   const n=t.matrix[old][next],cls=!n?'zero':i===j?'equal':i>j?'positive':'negative';
   cells+='<b class="'+cls+'" title="A '+word[old]+' → B '+word[next]+'，'+n+' 局">'+n+'</b>';
 });
 });
 el('grid').innerHTML=cells;
 txt('net',sg(t.up-t.down,0)+' 场');el('net').className='net '+col(v);
 txt('axis','行看基准 A，列看对照 B。每个格子代表开局数。');
 el('swing').innerHTML='<span class="positive">新增 '+t.up+' 胜</span><span class="negative">丢掉 '+t.down+' 胜</span><span>两版同胜或都未胜 '+(t.n-t.up-t.down)+'</span>';
 const menu=el('slice'),previous=menu.value;
 const keys=(study.name==='transfer'?['group','cash_band','f','map','other']:['cash_band','f','map','group','other']).filter(q=>q in t.groups);
 menu.innerHTML=keys.map(q=>'<option value="'+q+'">'+label(q)+'</option>').join('');
 if(k&&keys.includes(previous))menu.value=previous;
 grouped();
}
function grouped(){
 const key=el('slice').value;
 const rows=Object.entries(test.groups[key]);
 if(key==='cash_band')rows.sort(([a],[b])=>parseInt(a)-parseInt(b));
 const limit=Math.max(5,...rows.map(([,p])=>Math.abs(p.gain)));
 let html='<div class="line"><span>'+label(key)+'</span><span>开局</span><span>A 胜率</span><span>B 胜率</span><span class="ctr">胜率差</span><span>百分点</span><span>新增 / 丢掉</span></div>';
 for(const [name,p]of rows){
  const width=49*Math.abs(p.gain)/limit;
  const group=key==='cash_band'?name.split('-').map(n=>nf(+n)).join('–'):label(name);
  html+='<div class="line" title="'+safe(group)+'，新增 '+p.up+' 胜，失去 '+p.down+' 胜"><span>'+safe(group)+'</span><span>'+p.n+'</span><span>'+pc(p.old[0],p.n)+'</span><span>'+pc(p.new[0],p.n)+'</span>'+
  '<span class="track"><i class="'+col(p.gain)+'" style="left:'+(p.gain<0?50-width:50)+'%;width:'+width+'%"></i></span>'+
  '<span class="'+col(p.gain)+'">'+sg(p.gain)+'</span><span>'+p.up+' / '+p.down+'</span></div>';
 }
 el('grouped').innerHTML=html;
 txt('limits','各组分别计算，组数小时一局就可能造成大幅波动。没有把不同批次的结果合在一起。');
}
function training(t){
 if(!t)return;
 let html='<section class="card training"><h2>实际训练了什么</h2><p>从 384 场对手演化对局中保留了 '+t.field+' 种行为组合。PPO 在 '+nf(t.match)+' 场对局中记录 '+nf(t.samples)+' 次学习决策，含 '+t.handoff+' 场接手。重新计算全部 '+t.steps+' 批更新，每一份检查点的权重摘要都吻合。</p>';
 html+='<h3>每批首个决策选择正面施压的比例</h3><div id="bars" class="batches" role="group" aria-label="点击选择训练批次">';
 const summary=t.batches.map(([n,c,h,kl],idx)=>{
 const sum=Object.values(c).reduce((a,b)=>a+b,0),u=c.pressure||0;
 const tag='第 '+(idx+1)+' 批，'+sum+' 场有学习决策，其中 '+u+' 场先施压。';
 html+='<button aria-label="'+tag+'" title="'+tag+'" aria-pressed="false"><i style="height:'+Math.max(2,100*u/Math.max(1,sum))+'%"></i></button>';
 return tag+'策略熵 '+h.toFixed(2)+'，KL 散度 '+kl.toFixed(4)+'。';
 });
 html+='</div><p id="observation" aria-live="polite"></p><p>图中包含领先和逆风接手。训练时按概率探索，游戏里按最高分行动。是否变强要另开对照局检验。</p>';
 if(t.motion){
   const first=t.motion[0].groups.start,last=t.motion.at(-1),[m,r,s]=last.overall.switches;
   html+='<p>把 '+nf(last.overall.n)+' 个已记录的局面同时交给旧网络和第 24 次更新的网络，作战方向改变 '+nf(m)+' 次，侦察方向改变 '+nf(r)+' 次，海上行动改变 '+nf(s)+' 次。按游戏内的确定性选法，首个计划为正面施压的比例从 '+pc(first.choices.pressure,first.n)+' 变为 '+pc(last.groups.start.choices.pressure,last.groups.start.n)+'。</p>';
 }
 if(t.batches2)html+='<p>另用 '+nf(t.batches2)+' 场模拟比较同一个局面里继续原计划、保护、扩矿、重工和改变侦察方向的结果。决策前的双方状态逐帧相同，之后由两方独立应对。</p>';
 if(t.funding)html+='<p>采购网络另跑 '+nf(t.funding.trials)+' 场模拟，在 '+nf(t.funding.n)+' 个有效窗口中逐一比较继续原计划、反制、装甲、空军、侦察和扩矿。</p>';
 if(t.effects?.length){
   const titles={start:'开局第一步',contact:'首次接触阶段',middle:'中盘决策','28':'早期采购','62':'后续采购'};
   const choices={screen:'防守',recon:'侦察',prospect:'扩矿',industry:'工业',counter:'反制',column:'装甲',wing:'空军',expand:'扩矿'};
   const phases=['start','contact','middle','28','62'].filter(k=>t.effects.some(s=>s.phase===k));
   html+='<details class="effect"><summary>换了计划，部队和订单真的变了吗？</summary><p>同一局面只改一次决策。下表统计之后最多 34 秒内，至少一次游戏状态不同、成功支付的订单不同，以及忽略下单先后仍买了不同品种或数量的局数。最后一列比较整局胜、未决、负的升降。</p>';
   for(const key of phases){
     const set=t.effects.filter(s=>s.phase===key);
     html+='<h3>'+titles[key]+' · 各 '+nf(set[0].n)+' 组</h3><div class="auditrow"><b>尝试</b><b>状态变</b><b>订单变</b><b>品种量变</b><b>变好 / 变差</b></div>';
     html+=set.map(s=>'<div class="auditrow"><span>'+safe(choices[s.arm])+'</span><span>'+s.state+'</span><span>'+s.purchase+'</span><span>'+s.basket+'</span><span><em class="positive">'+s.better+'</em> / <em class="negative">'+s.worse+'</em></span></div>').join('');
   }
   html+='<p>同一行的各项可能重叠。订单按同一时刻、种类和价格抵消。短局只看两边仍在对战的时间。训练分支共享开局，仅用于解释决策能否落地。</p></details>';
 }
 if(t.gates.length)html+='<div class="study-grid">'+t.gates.map(g=>'<div><h3>'+g.name+' · '+g.n+' 组</h3><div class="tally"><span>开发版</span><span>胜 / 负 / 未决</span><span>胜率</span></div>'+
 g.order.map(k=>'<div class="tally '+(k==='shipped'?'winner':'')+'"><span>'+safe(g.name==='候选复赛'&&k==='opening'?'只改开局':label(k))+'</span><span>'+g.scores[k].join(' / ')+'</span><span>'+pc(g.scores[k][0],g.n)+'</span></div>').join('')+'</div>').join('')+'</div><p>这几组用于筛选，没有计入盲测。入选时还要检查低资金和剔除单一对手后的成绩。</p>';
 txt('training','');
 el('training').innerHTML=html+'<p class="mono">复算后的权重摘要　'+t.proof.slice(0,18)+'</p></section>';
 const buttons=[...el('bars').children];
 const show=j=>{buttons.forEach((b,k)=>b.setAttribute('aria-pressed',k===j));txt('observation',summary[j])};
 buttons.forEach((b,i)=>b.onclick=()=>show(i));
 show(buttons.length-1);
}
el('slice').onchange=grouped;
const requested=location.hash.slice(1);
chooseView(Math.max(0,D.views.findIndex(q=>q.name===(D.views.some(v=>v.name===requested)?requested:D.open))));
training(D.training);
})();
