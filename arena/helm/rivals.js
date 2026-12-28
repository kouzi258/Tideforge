'use strict';
(()=>{
 const $=s=>document.querySelector(s);
 const data=window.LEVELS;
 if(!data){$('#total').textContent='缺少逐局数据，请在完整的游戏目录里打开本页。';return;}
 const p={rush:'疾潮',Nomad:'转场',Breaker:'破阵',harbor:'远港',student:'示范学习',Roller:'铁辙',Drifter:'游弋',Phoenix:'归潮'};
 const label={win:['胜','w'],loss:['负','l'],draw:['未决','d']};
 const maps={bay:'断潮湾',strait:'双岬海峡'};
 const factions={seawall:'海堤',gale:'岚翼'};
 const money=n=>n?n.toLocaleString('zh-CN'):'无限';
 const dur=t=>Math.floor(t/60)+':'+String(Math.floor(t%60)).padStart(2,'0');
 const modes=document.querySelectorAll('button[data-mode]');
 let mode='standard';
 function card(plays,name){
   const n=plays.length,tally={win:0,loss:0,draw:0};
   plays.forEach(v=>tally[v.status]++);
   const keys=Object.keys(tally);
   const score=keys.map(k=>'<span class="'+label[k][1]+'">'+tally[k]+' '+label[k][0]+'</span>').join('');
   const bar=keys.map(k=>'<span class="'+label[k][1]+'" style="background:currentColor;width:'+100*tally[k]/(n||1)+'%"></span>').join('');
   return '<article><h3>'+name+'</h3><div class="scale">'+score+'</div><div class="rail" aria-hidden="true">'+bar+'</div></article>';
 }
 function render(){
   for(const b of modes)b.setAttribute('aria-pressed',String(mode===b.dataset.mode));
   const blitz=mode==='blitz';
   $('#funds').hidden=blitz;
   const selected=data.cases.filter(x=>x.mode===mode&&['faction','map',...blitz?[]:['cash']].every(k=>!$('#'+k).value||$('#'+k).value===String(x[k])));
   const rows=new Map();
   for(const q of selected){
     if(!rows.has(q.case))rows.set(q.case,{});
     rows.get(q.case)[q.rival]=q;
   }
   const n=rows.size;
   $('#scorecards').innerHTML=n?data.levels.map((level,i)=>card(selected.filter(q=>q.rival===level),data.names[i])).join(''):'';
   $('#total').textContent=n?'每档 '+n+' 局，合计 '+selected.length+' 局。':'这个组合没有对局，换一个条件或清除筛选。';
   $('#limit').textContent=blitz?'双方预建基地与部队，单局上限 7 分钟。':'双方开局等额，单局上限 15 分钟。';
   $('#matrix').hidden=!n;
   const file=$('#files').checked;
   const head=['挑战者','地图','对手阵营','资金',...data.names];
   let html='<table><thead><tr>'+head.map(s=>'<th scope="col">'+s+'</th>').join('')+'</tr></thead><tbody>';
   for(const [i,row] of rows){
     const a=row[data.levels[0]];
     html+='<tr><th scope="row">'+String(i).padStart(2,'0')+'　'+p[a.pressure]+'</th><td>'+maps[a.map]+'</td><td>'+factions[a.faction]+'</td><td>'+money(a.cash)+'</td>';
     for(const k of data.levels){
       const q=row[k], [s,c]=label[q.status];
       html+='<td title="'+q.replay+'"><b class="'+c+'">'+s+'</b><small>'+dur(q.seconds)+'</small>'+(file?'<code class="file">'+q.replay.split('/').pop()+'</code>':'')+'</td>';
     }
     html+='</tr>';
   }
   $('#matrix').innerHTML=html+'</tbody></table>';
   $('#matrix').scrollTop=0;
 }
 for(const b of modes)b.addEventListener('click',()=>{mode=b.dataset.mode;render()});
 for(const s of document.querySelectorAll('select,input'))s.addEventListener('change',render);
 $('#clear').addEventListener('click',()=>{for(const s of document.querySelectorAll('select'))s.value='';render()});
 $('#verified').textContent='全表 '+data.cases.length+' 局，已逐帧核验 '+data.ticks.toLocaleString('zh-CN')+' 帧。';
 render();
})();
