'use strict';
(()=>{
const D=window.CHRONICLE;
const $=id=>document.getElementById(id);
if(!D){$('desc').textContent='找不到对照数据。请把页面和 history10.js 放在同一目录。';return;}
const titles={Phoenix:'归潮 0.11.7',preview:'最早试玩版',rc:'候选版',field:'野战版',patrol:'巡防版',flotilla:'中路试玩版',off:'新版 · 无网络',shipped:'新版 · 完整', 'shipped:no-ppo':'新版 · 关 PPO'};
const foe={ambush:'诱敌伏击',rotate:'轮换扰矿',blackout:'断电突袭',battery:'远程驻军',pivot:'转型攻势',coast:'海岸机动',opening:'开局变招',field:'野战版',patrol:'巡防版',flotilla:'中路试玩版',impossible_full:'全力不可能',impossible_attack:'进攻型不可能',Phoenix:'归潮',Breaker:'破阵',Roller:'碾压突袭',Nomad:'游牧开局',town:'驻军抢楼',outpost:'前哨控制',raider:'小队扰矿',bulwark:'路口攻防',industry:'产线转型',mobile:'机动混编'};
const names={pressure:'正面施压',screen:'就近保护',prospect:'开矿',flank:'绕侧翼',flight:'空军',industry:'重工',production:'查产线',economy:'查经济',coast:'巡海岸',track:'跟踪',survey:'海上侦察',feint:'佯攻',land:'登陆',island:'争岛'};
const seat={seawall:'海堤',gale:'岚翼'},result={win:'胜',draw:'未决',loss:'负'},pts={win:1,draw:0,loss:-1};
const studyTitle={recheck:'独立复测',history:'标准开局',lead:'优势接手',behind:'逆风接手'};
const info={recheck:'在训练前追加 512 个未重复的开局，固定三个网络设置。每类对手各 32 局。复测和首轮 96 组分开计分。',history:'开局和对手固定，双方资金相同。对手会随战况重新决策。先按版本看战绩，再对照新版开关神经网络时的结果。',lead:'同一段交锋打到优势出现，再让不同版本接手。每一对共用交接前的逐帧状态。接手方继承己方侦察记录，重新制定计划。',behind:'在相同的不利局面接手。只有摧毁对方全部有效据点才记为胜，拖到时间上限仍计为未决。'};
const esc=x=>String(x).replace(/[&<>"]/g,k=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[k]));
const nf=n=>Number(n).toLocaleString('zh-CN'),pad=n=>String(n).padStart(2,'0'),time=t=>t==null?'—':pad(Math.floor(t/60))+':'+pad(Math.floor(t%60)),sg=x=>(x>0?'+':'')+x.toFixed(1);
let S,A,B,selected=0,mode='all',pool=[],offset=0;
const label=m=>titles[m]||m;
const verdicts={all:'全部',better:'改善',worse:'退步',same:'持平'};
const diff=row=>Math.sign(pts[row.stages[B].r]-pts[row.stages[A].r]);
const filter=(row,key)=>key==='all'||diff(row)===({same:0,better:1,worse:-1})[key];
function study(index){
 S=D.studies[index];
 $('sections').innerHTML=D.studies.map((s,i)=>'<button aria-pressed="'+(i===index)+'" data-section="'+i+'">'+studyTitle[s.label]+'</button>').join('');
 $('checked').textContent=S.checked?'已核验 '+nf(S.checked)+' 场录像':'阶段数据 · 等待逐帧复核';
 $('title').textContent=S.label==='recheck'?'换一批开局，网络还有用吗？':S.label==='history'?'领航的神经网络有效吗？':S.label==='lead'?'领先后，谁能赢下来？':'落后时，还有多少翻盘机会？';
 $('scope').textContent='同局验证　 /　'+S.rows.length+' 组　 /　每方 4,000 至 50,000';
 $('desc').textContent=info[S.label];
 const p=S.primary;
 if(p){
   const [lo,hi]=p.win_ci95_pp,change=p.delta_win_pp;
   const yes=p.p_win<.05&&(lo>0||hi<0);
   const conclusion=yes?(change>0?'本组支持网络提高胜率':'本组显示开启网络后胜率下降'):'胜率差仍有不确定性';
   $('verdict').innerHTML='<b class="'+(yes&&change>0?'pass':'')+'">'+conclusion+'</b>新版完整对比无网络，胜率差 '+sg(change)+' 个百分点。启用后新增 '+p.win_up+' 场胜利，原来能赢的有 '+p.win_down+' 场没赢。<br>95% 区间 '+sg(lo)+' 至 '+sg(hi)+' 个百分点，配对检验 p '+(p.p_win<.0001?'&lt; 0.0001':'= '+p.p_win.toFixed(4))+'。';
 }else $('verdict').textContent='完整版本和无网络对照都完成后，才能核对同一代码下的差异。';
 const versions=S.methods.map((m,i)=>'<option value="'+i+'">'+esc(label(m))+'</option>').join('');
 $('left').innerHTML=$('right').innerHTML=versions;
 A=S.methods.indexOf('off');B=S.methods.indexOf('shipped');
 if(A<0||B<0){A=0;B=S.methods.length-1}
 $('group-note').textContent=S.label==='history'?'前六行按版本先后排列。候选、野战、巡防使用同一套权重。中路试玩和新版也共用一套权重。最后三行只改变网络开关。':'同列共用战场和先前指令，接手方重新规划，不继承原指挥的内部计划。收入曲线和订单从接手时算起，击毁与损失按整局统计。';
 if(S.label==='recheck')$('group-note').textContent='胜率按全部 512 组计算。每页展示 64 局，按编号分段。对手包括全力与进攻型不可能、旧版领航、反复扰矿、远程驻军和断电突袭等。';
 $('signature').textContent=S.engine?'裁判摘要　'+S.engine.slice(0,16):'尚未完成校验';
 $('notes').innerHTML='<p>先看旧版和新版的总体表现，再看同一版里仅切换网络后的差异。巡防和当时的指挥台版代码相同，故合并。中路试玩是这次测试前最新安装的版本。关 PPO 仅关闭负责作战方向、侦察与海上行动的主网络。无网络会同时关闭其余辅助模型。部分导航判断随辅助模块一同关闭，所以完整与无网络之间的变化包含下游规则的影响。</p>'+
 '<p>标准开局是事先指定的主要比较。每 0.1 秒可提交一次指令，常规规划约每 0.5 秒执行一次。高层计划通常间隔 18 至 36 秒，在出现新警报时可提前。900 秒仍未结束的对局保留在分母中。胜率按胜场除以全部开局计算，改善与退步则按胜、未决、负的顺序比较。配对检验采用双侧精确 McNemar 检验，区间采用两类胜负转化率的保守联合界限。</p>'+
 '<p>接手取样在 70 至 240 秒之间。领先方有已配车矿，累计收入落后不超过 400，且按血量折算的战力高出 860 以上，或配车矿更多且战力高出 200 以上。开局和接手组分别报告。对手会随战况回应，统计只适用于这批题目，不能推算对真人的胜率。</p>'+
 '<p>默认先定位两版有分歧的开局。总收入包含补给站等收入。累计收入图取赛后双席快照，内置对手没有此曲线。版本代号、资金、席位、终局摘要和回放路径在 matches.csv。播放器可以通过文件名定位到原始 .tfr。</p>';
 if(S.label==='recheck'){
   const changes=Object.values(S.robust).map(q=>q.delta_win_pp);
   $('notes').innerHTML+='<p>在 16 个对手配置中，相同实现的变体合并为一个对手族。每次去掉不同的一族，开关全部网络的胜率差在 '+sg(Math.min(...changes))+' 至 '+sg(Math.max(...changes))+' 个百分点之间。这里只作敏感性分析。</p>';
   for(const s of S.aux){
     const title=s.candidate==='shipped'?'保留辅助网络后，再开启 PPO':'关闭 PPO 时，只启用辅助网络及相关规则';
     $('notes').innerHTML+='<p>'+title+'，胜率差 '+sg(s.delta_win_pp)+' 个百分点。新增 '+s.win_up+' 胜，失去原来的 '+s.win_down+' 胜。两项辅助对比的 Holm 校正 p = '+s.adjusted_aux.toPrecision(3)+'。</p>';
   }
 }
 if(D.probe&&S.label==='history'){
   const probes=D.probe;
   $('notes').innerHTML+='<p>另取 110 秒的相同开局做运行检查。全关版读取策略文件 '+probes[0].read+' 次，只关 PPO 时有 '+probes[1].read+' 次策略查询和 '+probes[1].forward+' 次主网络计算，完整版本有 '+probes[2].forward+' 次主网络计算。查询会使用缓存，次数只用于检查开关。每个配置都在取消监测后重跑，终局校验、决策记录和采购记录一致。</p>';
 }
 mode='all';selected=Math.max(0,S.rows.findIndex(r=>diff(r)<0));
 if(selected===0&&!diff(S.rows[0]))selected=Math.max(0,S.rows.findIndex(r=>diff(r)>0));
 makeTable();change(false);
}
function makeTable(){
 const t=$('table'),page=$('page-nav');
 const width=S.rows.length>96?64:S.rows.length;
 offset=Math.floor(selected/width)*width;
 const visible=S.rows.slice(offset,offset+width);
 page.hidden=S.rows.length<=width;
 page.innerHTML=page.hidden?'':Array.from({length:Math.ceil(S.rows.length/width)},(_,p)=>'<button data-start="'+(p*width)+'" aria-pressed="'+(offset===p*width)+'">'+(1+p*width)+'–'+Math.min((p+1)*width,S.rows.length)+'</button>').join('');
 t.style.setProperty('--cases',visible.length);
 t.scrollLeft=0;
 let str='<div class="resultRow"><span class="version">参赛版本</span><div class="axis">'+visible.map((r,j)=>'<span data-n="'+(j+offset)+'">'+(j===0||r.number%8===0?r.number:'')+'</span>').join('')+'</div><span class="tally"><span>胜</span><span>负</span><span>未决</span></span><span class="rate">胜率</span></div>';
 for(const [i,m]of S.methods.entries()){
   const v=S.totals.methods[m];
   str+='<div class="resultRow '+(m==='off'?'base':'')+'" data-idx="'+i+'"><div class="version"><i>v'+pad(i)+'</i>'+esc(label(m))+'</div><div class="ribbon">'+visible.map((r,j)=>{
      const x=r.stages[i],note='第 '+r.number+' 组 · '+label(m)+' · '+result[x.r]+' · '+time(x.t)+' · '+nf(r.cash);
      return '<button type="button" class="'+x.r[0]+'" title="'+esc(note)+'" aria-label="'+esc(note)+'" data-n="'+(j+offset)+'" tabindex="-1"></button>'
   }).join('')+'</div><div class="tally"><span class="w">'+v.win+'</span><span class="l">'+v.loss+'</span><span class="d">'+v.draw+'</span></div><div class="rate">'+v.win_pct.toFixed(1)+'%</div></div>';
 }
 t.innerHTML=str;
}
function change(keep=true){
 $('left').value=A;$('right').value=B;
 const a=S.methods[A],b=S.methods[B];
 const pair=S.totals.contrasts.find(x=>x.candidate===a&&x.reference===b||x.candidate===b&&x.reference===a);
 if(pair){
   const f=pair.candidate===b,up=f?pair.win_up:pair.win_down,down=f?pair.win_down:pair.win_up;
   const [lo,hi]=f?pair.win_ci95_pp:pair.win_ci95_pp.map(t=>-t).reverse();
   $('pair-result').textContent='所选两版共 '+pair.n+' 组。'+label(b)+' 比 '+label(a)+' 新增 '+up+' 场胜利，原先赢下的有 '+down+' 场没赢。胜率差 '+sg((f?1:-1)*pair.delta_win_pp)+' 个百分点，95% 区间 '+sg(lo)+' 至 '+sg(hi)+'。两版有 '+pair.same_checksum+' 局终局校验值相同。';
 }else $('pair-result').textContent='';
 for(const el of $('table').querySelectorAll('[data-idx]')){
   el.classList.toggle('focus',Number(el.dataset.idx)===B);el.classList.toggle('chosen',Number(el.dataset.idx)===A);
 }
 const matches=k=>S.rows.filter(r=>filter(r,k));
 if(!matches(mode).length)mode='all';
 pool=matches(mode).map(t=>t.number-1);
 if(!keep||!pool.includes(selected))selected=pool.includes(selected)?selected:pool[0];
 $('flips').innerHTML=Object.entries(verdicts).map(([k,x])=>'<button data-flip="'+k+'" aria-pressed="'+(k===mode)+'" '+(matches(k).length?'':'disabled')+'>'+x+' '+matches(k).length+'</button>').join('');
 $('match').innerHTML=pool.map(j=>{
   const q=S.rows[j],r=q.stages;
   return '<option value="'+j+'">第 '+q.number+' 组　'+result[r[A].r]+' → '+result[r[B].r]+'　'+nf(q.cash)+'</option>'
 }).join('');
 $('prev').disabled=$('next').disabled=pool.length<2;
 pick(selected);
}
function plot(v,maxX,maxY,start){
 if(!v.curve.length)return '';
 const path=v.curve.map(([t,c],j)=>(j?'L':'M')+(13+434*(t-start)/Math.max(.1,maxX-start)).toFixed(1)+','+(77-c/Math.max(1,maxY)*67).toFixed(1)).join(' ');
 return '<div class="graph"><svg viewBox="0 0 466 100" role="img" aria-label="累计收入曲线"><line x1="13" x2="447" y1="10" y2="10"/><line x1="13" x2="447" y1="43" y2="43"/><line x1="13" x2="447" y1="77" y2="77"/><path d="'+path+'"/><text x="13" y="94">'+time(start)+'</text><text x="447" y="94" text-anchor="end">'+time(maxX)+'</text></svg></div>';
}
function pick(value){
 selected=Number(value);const q=S.rows[selected];
 if(S.rows.length>96&&Math.floor(selected/64)*64!==offset){ makeTable();change();return; }
 $('match').value=String(selected);
 const t=$('table');
 t.querySelectorAll('[data-n].on').forEach(el=>{el.classList.remove('on');if(el.tagName==='SPAN')el.textContent=(+el.dataset.n===offset||(+el.dataset.n+1)%8===0)?+el.dataset.n+1:''});
 t.querySelectorAll('[data-n="'+selected+'"]').forEach(el=>{el.classList.add('on');if(el.tagName==='SPAN')el.textContent=q.number;});
 const point=t.querySelector('.ribbon .on');
 const dx=point.getBoundingClientRect().left-t.getBoundingClientRect().left;
 if(dx<163||dx>t.clientWidth-12)t.scrollLeft+=dx-Math.max(181,t.clientWidth*.5);
 const tag=(q.map==='strait'?'双岬海峡':'断潮湾')+'　'+seat[q.f]+' 对 '+seat[q.ef]+'　'+(foe[q.other]||q.other);
 $('selected').textContent='第 '+q.number+' 组　'+tag+(q.turn?'　'+time(q.turn)+' 接手':'');
 const pair=[A,B].map(i=>q.stages[i]),maxX=Math.max(...pair.map(v=>v.t)),maxY=Math.max(...pair.map(v=>v.taken));
 const item=(k,v)=>'<span>'+k+'<strong>'+v+'</strong></span>';
 const log=(t,v)=>'<div class="decision"><em>'+time(t)+'</em><span>'+esc(v)+'</span></div>';
 $('detail').innerHTML=[A,B].map(i=>{
   const v=q.stages[i],purchase=v.orders.slice(0,4),decision=v.plan[0];
   const rec=S.label+'/'+String(q.number).padStart(3,'0')+'/v'+pad(i)+'.tfr';
   return '<article class="one"><div class="scores"><h3>'+esc(label(S.methods[i]))+'</h3><div class="duration"><b class="'+v.r[0]+'">'+result[v.r]+'</b>'+time(v.t)+'</div></div>'+
    '<div class="scoreline">'+item(q.turn?'接手后收入':'总收入',nf(v.taken))+item('整局击毁 / 损失',v.kills.join(' / '))+item('重工下单',time(v.factory))+item('首辆坦克',time(v.tank))+'</div>'+
    (v.curve.length?'<div class="sub">'+(q.turn?'接手后累计收入':'累计收入')+'　共用上限 '+nf(maxY)+'</div>'+plot(v,maxX,maxY,q.turn||0):'<p class="hint">内置对手局仅有最终收入。</p>')+
    '<div class="sub">'+(q.turn?'接手后':'开局')+'首批付款记录</div>'+
    (purchase.length?purchase.map(([t,k])=>log(t,D.units[q.f][k]||k)).join(''):'<p>没有已受理的生产订单</p>')+
    (decision?'<div class="sub" style="margin-top:10px">首次战略记录</div>'+log(decision[0],decision[1].split('+').filter(k=>k!=='none').map(k=>names[k]||k).join(' · ')):'')+
    '<code class="path">'+rec+'</code><code>终局　'+esc(v.h)+'</code></article>';
 }).join('');
 $('open').textContent='双方初始资金各 '+nf(q.cash)+'。解压「'+(S.label==='recheck'?'网络复测与完整录像.zip':'对照录像与逐局数据.zip')+'」，从游戏回放入口选择对应路径的文件。首辆坦克按付款时间记录。';
}
function stepBy(n){pick(pool[(pool.indexOf(selected)+n+pool.length)%pool.length])}
$('sections').onclick=e=>{if(e.target.dataset.section!=null)study(Number(e.target.dataset.section))};
$('left').onchange=()=>{const k=+$('left').value;if(k===B)B=A;A=k;mode='all';change()};
$('right').onchange=()=>{const k=+$('right').value;if(k===A)A=B;B=k;mode='all';change()};
$('swap').onclick=()=>{[A,B]=[B,A];mode='all';change()};
$('flips').onclick=e=>{if(e.target.dataset.flip){mode=e.target.dataset.flip;change()}};
$('match').onchange=e=>pick(e.target.value);
$('next').onclick=()=>stepBy(1);$('prev').onclick=()=>stepBy(-1);
$('page-nav').onclick=e=>{if(e.target.dataset.start!=null){mode='all';selected=+e.target.dataset.start;makeTable();change()}};
$('table').onclick=e=>{
 const el=e.target.closest('[data-n]');if(!el)return;
 selected=+el.dataset.n;
 const row=el.closest('[data-idx]');
 if(row&&![A,B].includes(+row.dataset.idx))B=+row.dataset.idx;
 mode='all';change();$('table').focus({preventScroll:true});
};
$('table').onkeydown=e=>{
 if(e.key==='ArrowRight'||e.key==='ArrowLeft'){e.preventDefault();stepBy(e.key==='ArrowLeft'?-1:1)}
 if(e.key==='Enter')$('selected').focus();
};
study(0);
})();
