'use strict';
window.TRACKS = {};
const $ = (query, root=document) => root.querySelector(query);
const $$ = (query, root=document) => Array.from(root.querySelectorAll(query));
const nf = n => Math.round(n).toLocaleString('en-US');
const pad = i => String(i).padStart(2,'0');
const clock = t => pad(Math.floor(t/60))+':'+pad(Math.floor(t%60));
const outcome = {win:'胜',draw:'到时未决',loss:'负',drill:'演练'};
const faction = {seawall:'海堤',gale:'岚翼'};
const maps = {bay:'断潮湾',strait:'双岬海峡'};
const names = {impossible_full:'不可能 · 全力',impossible_attack:'不可能 · 强攻',Breaker:'破阵',Phoenix:'归潮',gambit:'陌生开局',undertow8:'陌生海陆战术',Drifter:'游弋',training:'演练',DrillMCV:'基地车碾压演练',DrillScout:'侦察车袭矿演练',BatteryMortar:'迫击炮测试',BatteryBombard:'远程重炮测试',BatteryGun:'自行火炮测试',BatteryBarrage:'火箭弹测试',strong:'归潮',swarm:'破阵',AI:'不可能 · 全力','all-in':'不可能 · 强攻',harass:'矿区袭扰','sea-mine':'绕海抢矿'};
const roles = {pressure:'主动压制',screen:'掩护防守',prospect:'矿区扩张',flank:'侧翼袭扰',flight:'空中作战',industry:'生产升级',track:'跟踪机动目标',production:'查生产线',economy:'侦察矿区',coast:'巡视海岸',none:'暂不派船',land:'直接登陆',survey:'沿岸侦察',feint:'空船佯攻',island:'岛屿中转',neutral:'常规配兵','anti-ship':'反舰','anti-armor':'反装甲','anti-infantry':'反步兵','anti-air':'防空','air-raids':'突袭后方',siege:'攻坚',free:'常规调度',workshop:'重工优先',air:'空军优先',fleet:'造船优先',twin:'第二辆基地车',mixed:'多线生产',picket:'据点先行',secure:'稳住主基地',study:'科技优先',stay:'原地发展',support:'近距离支援',extend:'移向矿区',gate:'突入生产区',forward:'向据点转移'};
const theme={blue:'#62ebd4',red:'#ff8273',gold:'#ffcd80',white:'#f8ffff'};
const sources = new Map(), fetching = new Map(), renderedMaps = new Map();
const store = {caseIndex:0, choices:[0,1],time:0,speed:4,end:0,playing:false,previous:0,pov:0,zoom:false,ticket:0,panes:[],focus:'Lander'};
const palette = {L:'#3e5546',b:'#756947',W:'#0e2c42',s:'#153f52',a:'#38554c','#':'#1b2932'};
function makeMap(key){
  if(renderedMaps.has(key))return renderedMaps.get(key);
  const d=FILMS.world[key],c=document.createElement('canvas');c.width=d.width;c.height=d.height;
  const g=c.getContext('2d');const rows=d.terrain;
  for(let y=0;y<d.height;y++){
    const row=rows[y];let begin=0;
    for(let x=1;x<=d.width;x++)if(row[begin]!==row[x]){
      g.fillStyle=palette[row[begin]]||'#285157';g.fillRect(begin,y,x-begin,1);begin=x;
    }
  }
  renderedMaps.set(key,c);return c;
}
function group(){return FILMS.groups[store.caseIndex]}
function side(f){return store.pov===0?-1:store.pov===1?f.side:1-f.side}
function tag(u){return FILMS.kinds[u[1]]}
function allowed(u,viewer){return viewer===-1||viewer===u[2]||Boolean(u[5]&(1<<viewer))}
function describe(u,f){
  const k=tag(u),watch=side(f);
  if(k==='Station')return ['设施','补给站','医院','汽修厂'][u[7]];
  const nation=u[2]===0?f.f:f.ef;
  let text=FILMS.names[nation][u[1]];
  if(k==='Lander')text+=' · '+(watch===-1||u[2]===watch?(u[7]?'载员 '+u[7]+' 人':'空船'):'载员未知');
  if(k==='House'&&(u[2]===watch||watch===-1)&&u[7])text+=' · 驻军 '+u[7];
  return text;
}
function getFrame(frames,t){
  let lo=0,hi=frames.length;
  while(lo<hi){const mid=(lo+hi)>>1;if(frames[mid][0]<=t+.0001)lo=mid+1;else hi=mid}
  return Math.max(0,lo-1)
}
function loadTrack(id){
  if(!/^[a-z0-9-]+$/i.test(id))throw new Error('无效的复盘编号');
  // An evening of browsing should not keep every match's unit history alive.
  if(sources.has(id)){
    const cached=sources.get(id);sources.delete(id);sources.set(id,cached);
    return Promise.resolve(cached)
  }
  if(!fetching.has(id)){
    const sc=document.createElement('script');sc.src='data/'+id+'.js';
    const pending=new Promise((resolve,reject)=>{
      sc.onload=()=>{
        const record=TRACKS[id];
        if(!record?.frames?.length){reject(new Error('采样文件不完整 '+id));return}
        sources.set(id,record);
        while(sources.size>6)sources.delete(sources.keys().next().value);
        resolve(record)
      };
      sc.onerror=()=>reject(new Error('未找到本地采样文件 '+id));
      document.head.appendChild(sc);
    }).finally(()=>{sc.remove();delete TRACKS[id];fetching.delete(id)});
    fetching.set(id,pending)
  }
  return fetching.get(id);
}
function showEvent(event,f) {
  const [t,op,a,b,c]=event;
  const name=u=>FILMS.names[f.side===0?f.f:f.ef][FILMS.kinds.indexOf(u)]||u;
  const move=a==='coast'?'绕海接近':roles[a]||a;
  switch(op){
    case 'strength':return '存活 '+a+' 个单位 · 耐久 '+nf(b);
    case 'sidestep':return a+' 个单位规避弹着区';
    case 'spread':return a+' 个单位拉开间距';
    case 'trail':return '首次看见弹道';
    case 'gun-seen':return '发现火炮';
    case 'miner-lost':return '矿车被毁';
    case 'link-start':return '预备电厂 · 向岸上延伸';
    case 'link-live':return '电厂就位 · 再选兵营位置';
    case 'opening-lane':return '首轮建造 · '+name(a)+'，预计需 '+nf(b);
    case 'opening-cancel':return '预算变化，先不建'+name(a);
    case 'seal-start':return '开始封矿 · 预留 '+nf(c);
    case 'seal-line':return '铺设矿道侧墙';
    case 'sealed':return '两侧封闭，矿车能通行';
    case 'breach':return '矿道失去保护';
    case 'mcv-denied':return '矿道封闭，改找落脚点';
    case 'budget-plan':return '采购 · '+({normal:'维持原计划',counter:'转产克制兵种',column:'地面装甲',wing:'航空',recon:'侦察和占点',expand:'扩张'}[a]||a);
    case 'inspect':return name(a)+'复查'+(c==='Hauler'?'矿区':name(c))+'附近';
    case 'inspect-end':return '复查 · '+({seen:'重新定位',clear:'查完旧址',lost:'失去侦察单位',return:'解除任务'}[b]||'结束');
    case 'mine-guard':return name(b)+'留守矿区';
    case 'budget-retool-travel':return '转场时预留'+(a==='air'?'机场':'重工')+'资金';
    case 'budget-retool-land':return '提前展开 · '+({pressure:'防守吃紧',blind:'前线情报不足',funded:'已够建设资金'}[c]||'重启建设');
    case 'budget-retool-late':return '来不及攒够资金，解除预留';
    case 'budget-retool-release':return '解除生产预留';
    case 'budget-retool-paid':return '生产预留下单 · '+name(a);
    case 'budget-retool-start':return '预留生产资金 · '+({cover:'先补塔',air:'机场',motor:'重工'}[a]||a);
    case 'budget-retool-ready':return '转产下单 · '+name(b);
    case 'budget-pay':return '下单 · '+name(a);
    case 'budget-defer':return '暂缓 · '+name(a);
    case 'decision':return a.split('+').slice(0,2).map(q=>roles[q]).join(' · ');
    case 'intent':return '准备'+roles[a];
    case 'option':return '航线选择 · '+roles[a];
    case 'sail':return roles[b]+' · 下水';
    case 'loaded':return '登船完成 · '+b+' 人';
    case 'board':return '下令登船 · '+b.length+' 人';
    case 'island-cache':return '岛上隐蔽 · '+b+' 人';
    case 'leave-island':return '准备离岛';
    case 'approach':return '抵达岸边';
    case 'landed':return '登陆 · '+b+' 人';
    case 'signal':return '另一线开始行动';
    case 'sail-light':return '改为空船侦察';
    case 'beach-contact':return '滩头接触';
    case 'build':return '开建'+name(a);
    case 'evacuate':return '基地车撤离';
    case 'move-yard':return '向新矿区转移';
    case 'allocation':return '生产方向 · '+(roles[a]||a);
    case 'gate':return '调整兵营集结点';
    case 'return-to-mine':return '矿车复工';
    case 'prospector':return '增派矿车';
    case 'sell-withdraw':case 'sell-convert':return '出售'+name(a);
    case 'dispatch':return name(a)+' · '+roles[c];
    case 'intercept':return '发现来袭基地车';
    case 'crossing-patrol':return '派 '+b+' 人抢楼 ('+a.join(', ')+')';
    case 'crossing-held':return '确认占楼 · 驻军 '+b+' 人';
    case 'crossing-denied':return '发现火力覆盖 · 放弃抢楼';
    case 'leave-post':return '通知路口驻军撤出';
    case 'go-around':return name(a)+'绕开'+(b==='House'?'驻军火力':'防御阵地');
    case 'wing-relief':return '调派空中支援';
    case 'screen-pad':return '派兵掩护矿位 '+b;
    case 'ground-order':return '优先准备'+name(a);
    case 'flank-survey':return '侦察侧翼';
    case 'worker-outside':return '发现矿车被隔在墙外';
    case 'inner-worker':return '尝试在墙内补造矿车';
    case 'open-lane':return '卖墙让出矿道';
    case 'last-drill':return name(c)+'保护最后一条矿线';
    case 'restart-drill':return '卖建筑，筹钱补矿车';
    case 'protect-pad':return '准备在矿道旁建塔';
    case 'outside-arc':return name(a)+'退出火力范围';
    case 'covered-engineer':return '工程师借驻军掩护抢补给站';
    case 'survey-behind-line':return '计划扩矿 · '+b+' 个单位掩护';
    case 'delay-survey':return '预计到达时资金不足，暂缓转场';
    case 'turn-to-mine':return '基地车改道矿位 '+a;
    case 'escort-truck':return '准备派矿车延伸建造范围';
    case 'gatehouse':return '确认厂区路口已驻军';
    case 'door-watch':return name(b)+'前往厂区路口';
    case 'occupy':return '尝试接管'+name(b);
    case 'sortie':return '命令驻军出击';
    case 'salvo':return name(a)+'齐射';
    case 'dodge':return '矿车规避碾压';
    case 'navy':return '发现海上威胁';
    case 'reserve-on':return '启用残局生产方案';
    case 'radar-order':return '信标指令 · '+({front:'标记交战区',rear:'探查后方设施',perimeter:'搜索失联区域'}[a]||'探查');
    case 'wing-order':return '支援指令 · '+(a==='run'?'掠火走廊':'破阵空降');
    case 'scan':return '侦察技能';
    case 'answer':return '应对 · '+(roles[a]||a);
    case 'save':return '预留'+name(a)+'资金';
    case 'beacon-online':return '前线矿车展开';
    case 'assault':return '开始合击';
    case 'mcv-transfer':return '基地车 · '+move;
    case 'mcv-dock':return '指挥部展开完成'+(Number.isFinite(event[6])?' · 余款 '+nf(event[6]):'');
    case 'mcv-fallback':return '基地车避险';
    case 'mcv-ram':return '尝试碾压'+name(a);
    case 'mcv-plant':return '寻找展开位置';
    case 'mcv-decision':return '基地车决策 · '+move;
    default:return '';
  }
}
function point(g,x,y,r,fill,stroke){
  g.beginPath();g.arc(x,y,r,0,2*Math.PI);
  if(fill){g.fillStyle=fill;g.fill()}
  if(stroke){g.strokeStyle=stroke;g.stroke()}
}
function walk(g,path,color,w,fill=false) {
  g.beginPath();let first=true;
  for(const a of path){if(first)g.moveTo(...a);else g.lineTo(...a);first=false}
  if(fill){g.fillStyle=color;g.fill()}
  else{g.lineWidth=w;g.strokeStyle=color;g.stroke()}
}
const aerial=new Set(['Bomber','Interceptor','Gunship','Seeker','Lift','Sentinel','Mariner']);
const navy=new Set(['Sub','Cruiser','Carrier','Lander','Cutter','Frigate','Tender']);
const armor=new Set(['Tank','Siege','Flak','Barrage','Gun','Bombard','Scout','MCV','Hauler']);
function setMagnifier(active) {
  store.zoom=active;$('#magnify').setAttribute('aria-pressed',active);
  $('#magnify').textContent=active?'显示全图':'局部放大';
}
function fineClock(t) {
  return (group()?.precision||group()?.stepSeconds||group()?.films?.[0]?.blitz) ? clock(t)+'.'+pad(Math.min(99,Math.floor((t%1)*100+.0001))):clock(t);
}
function rounds(g,frames,index,X,Y,scale){
  const [t,,,shots]=frames[index];
  if(!shots)return;
  g.save();
  for(const [x1,y1,x2,y2,born,flight,radius] of shots){
    const lerp=(v,x,y)=>x+v*(y-x);
    const a=Math.max(0,Math.min(1,(t-born)/flight)),b=Math.max(0,a-.19);
    const x=X(lerp(a,x1,x2)),y=Y(lerp(a,y1,y2));
    g.lineWidth=1.7;g.setLineDash([4,3]);
    point(g,X(x2),Y(y2),radius*scale,'#ff83441f','#ffad63ee');
    g.setLineDash([]);
    walk(g,[[X(lerp(b,x1,x2)),Y(lerp(b,y1,y2))],[x,y]],'#ffa75c',3.5);
    point(g,x,y,5.8,'#ff884545');point(g,x,y,3.4,'#fff1bd','#ff9a54');
    g.fillStyle='#fff3ce';g.font='bold 12px Consolas, monospace';
    g.textAlign='center';g.fillText((Math.max(0,born+flight-t)).toFixed(2)+' s',X(x2),Y(y2)-radius*scale-6);
  }
  g.restore();
}
function sightline(g,contacts,X,Y,scale){
  if(!contacts)return;
  g.save();
  for(const [tail,guess] of contacts){
    const path=tail.map(([x,z])=>[X(x),Y(z)]);
    if(guess){
      // This mark is the estimate from the local observations. It never
      // refers to the impact data drawn by the separate spectator view.
      const [x,z,dt,r]=guess,px=X(x),py=Y(z);
      g.setLineDash([3,5]);g.lineWidth=1.7;
      point(g,px,py,r*scale,'#b2cfff0c','#b9dcffb8');
      g.setLineDash([]);
      walk(g,[[px-5,py],[px+5,py]],'#bcdeff',1.5);
      walk(g,[[px,py-5],[px,py+5]],'#bcdeff',1.5);
      const text='预估  '+dt.toFixed(2)+' s';
      g.textAlign='center';g.font='bold 12px "Microsoft YaHei", sans-serif';
      const width=g.measureText(text).width+14,top=Math.max(2,py-r*scale-25);
      g.fillStyle='#081b2ccf';g.fillRect(px-width/2,top,width,20);
      g.fillStyle='#c5e2ff';g.fillText(text,px,top+14);
    }
    if(path.length>1)walk(g,path,'#ffb869',3.1);
    for(const [x,y]of path.slice(1))point(g,x,y,2.7,'#f8ba79');
    point(g,...path[0],7,'#ff914939');point(g,...path[0],4,'#fff0ca','#ff9441');
  }
  g.restore();
}
function chart(p,index) {
  const {canvas,meta:f,track}=p,frames=track.frames,[t,stats,actors]=frames[index];
  const w=canvas.clientWidth,h=canvas.clientHeight;if(!w||!h)return;
  const ratio=Math.min(2.4,Math.max(1.4,devicePixelRatio));
  if(canvas.width!==Math.round(w*ratio)||canvas.height!==Math.round(h*ratio)){canvas.width=Math.round(w*ratio);canvas.height=Math.round(h*ratio)}
  const g=canvas.getContext('2d');g.setTransform(ratio,0,0,ratio,0,0);
  const map=FILMS.world[f.map],viewer=side(f),visible=actors.filter(u=>allowed(u,viewer));
  const k=store.focus, active=group().precision&&store.zoom;
  const emphasis=u=>active ? u[2]===f.side&&(k==='Warden'?['Warden','Rocket']:['Tank','Scout']).includes(tag(u)) : tag(u)===k;
  const accents=visible.filter(emphasis);
  const mark=accents.find(u=>u[2]===(k==='MCV'&&store.caseIndex===2?1-f.side:f.side))||accents[0];
  const scene=group().scene;
  const anchor=scene?[null,null,null,scene[0],scene[1]]:mark||visible.find(u=>tag(u)==='Base'&&u[2]===1-f.side);
  const z=store.zoom?2.05:1,scale=store.zoom&&scene?Math.min(w/scene[2],h/(scene[3]||scene[2]*.6)):Math.min(w/map.width,h/map.height)*z;
  const offset=(d,extent,center)=>d/2+(store.zoom&&anchor?Math.max(-(extent*scale-d)/2,Math.min((extent*scale-d)/2,-center*scale)):0);
  const ox=offset(w,map.width,anchor?.[3]),oy=offset(h,map.height,anchor?.[4]);
  const X=a=>ox+a*scale,Y=b=>oy+b*scale;
  const left=X(map.origin[0]-.5),top=Y(map.origin[1]-.5);
  g.fillStyle='#0e2435';g.fillRect(0,0,w,h);
  g.imageSmoothingEnabled=!(store.zoom&&scene);
  g.drawImage(makeMap(f.map),left,top,map.width*scale,map.height*scale);
  const cell=(scene&&store.zoom?5:f.map==='strait'?50:15)*scale;
  g.lineWidth=1;g.strokeStyle='#789ca11e';g.beginPath();
  for(let x=ox%cell;x<w;x+=cell){g.moveTo(x,.0);g.lineTo(x,h)}
  for(let y=oy%cell;y<h;y+=cell){g.moveTo(0,y);g.lineTo(w,y)}
  g.stroke();
  g.strokeStyle='#729dac55';g.strokeRect(left,top,map.width*scale,map.height*scale);
  g.fillStyle='#93b3c5';g.font='11px Consolas,monospace';g.textAlign='center';g.fillText('N',16,19);
  walk(g,[[11,34],[16,23],[21,34],[16,31],[11,34]],'#93b3c5',1.15);
  for(const [x,y,sea] of map.mines){
    const a=X(x),b=Y(y);g.save();g.translate(a,b);g.rotate(.7854);
    g.fillStyle=sea?'#a8986266':'#bcb16e53';g.fillRect(-5,-5,10,10);g.fillStyle='#edc77b';g.fillRect(-3,-3,6,6);
    if(sea){g.lineWidth=1;g.strokeStyle='#f6d585aa';g.strokeRect(-5,-5,10,10)}
    g.restore()
  }
  if(viewer>=0){
    g.setLineDash([3,2]);g.lineWidth=1.5;g.strokeStyle='#dbd9c699';
    for(const [id,x,y] of stats[viewer][7])g.strokeRect(X(x)-4,Y(y)-4,8,8);
    g.setLineDash([]);
  }
  if(viewer===-1)rounds(g,frames,index,X,Y,scale);
  else if(track.eyes)sightline(g,track.eyes[viewer][Math.round(t*20)],X,Y,scale);
  // Break the trail at every disappearance. A hidden passenger amount
  // is never part of either the glow, tooltip or the choice of a marker.
  for(const u of accents){
    let prev=null;
    for(let i=index;i>=0&&t-frames[i][0]<=(scene?2.4:42);i--){
      const found=frames[i][2].find(q=>q[0]===u[0]&&tag(q)===tag(u)&&allowed(q,viewer));
      if(!found)break;
      const pos=[X(found[3]),Y(found[4])];
      if(prev){g.globalAlpha=Math.max(.02,.9-(t-frames[i][0])*(scene ? .35 : .018));walk(g,[prev,pos],theme.gold,2.2)}
      prev=pos;
    }
    g.globalAlpha=1;
  }
  p.hit=[];
  const sortKey=u=>emphasis(u)?10:u[2]<0?0:u[5]&8?1:2;
  const ordered=visible.slice().sort((a,b)=>sortKey(a)-sortKey(b));
  for(const u of ordered){
    const a=X(u[3]),b=Y(u[4]),kind=tag(u),highlight=emphasis(u);
    if(a<-14||b<-14||a>w+14||b>h+14)continue;
    const color=u[2]===f.side?theme.blue:u[2]===-1?'#b7bca6':theme.red;
    const accent=highlight||kind==='Base';
    const r=highlight?(active?Math.max(4,Math.min(6.2,scale*.39)):6.2):scene&&store.zoom&&['MCV','Sentinel'].includes(kind)?6:kind==='Base'?6.2:kind==='House'?4.5:u[5]&8?4.1:armor.has(kind)||navy.has(kind)?3.65:3.1;
    p.hit.push([a,b,r,u]);g.save();g.translate(a,b);
    if(u[5]&4)point(g,0,0,r+4,color+'44');
    if(highlight){g.lineWidth=1.6;point(g,0,0,active?r+2.6:11,'#d7a85127',theme.gold)}
    g.strokeStyle='#0a1b20';g.fillStyle=color;g.lineWidth=1.1;
    if(kind==='Wall'&&scene&&store.zoom){
      const edge=scale*.94;g.fillStyle='#b7cbd0';g.fillRect(-edge,-edge,edge*2,edge*2);
      g.strokeRect(-edge,-edge,edge*2,edge*2);g.fillStyle=color;g.fillRect(-edge,-edge,edge*2,2);
    }else if(kind==='Station'){
      point(g,0,0,4.6,'#0e2229',color);g.fillStyle=color;
      g.fillRect(-.8,-3.1,1.6,6.2);g.fillRect(-3.1,-.8,6.2,1.6);
    }else if(kind==='House'||u[5]&8&&kind!=='MCV'){
      g.fillRect(-r,-r,2*r,2*r);g.strokeRect(-r,-r,2*r,2*r);
      g.fillStyle='#182832';g.fillRect(-r*.48,-r*.48,r*.96,r*.96);
      if(kind==='Base'||kind==='House'&&u[2]>=0){
        g.strokeStyle=color;g.lineWidth=1;g.strokeRect(-r-2,-r-2,2*r+4,2*r+4);
      }
    }else if(navy.has(kind)){
      const size=kind==='Lander'?r*1.33:r*1.03;
      g.beginPath();g.moveTo(-size,-r*.59);g.lineTo(size,-r*.59);g.lineTo(.59*size,r*.59);g.lineTo(-.59*size,r*.59);g.closePath();g.fill();g.stroke();
      if(kind==='Lander'){g.fillStyle=color;g.fillRect(-3,-r*.92,6,3)}
    }else if(aerial.has(kind)){
      g.beginPath();g.moveTo(0,-r*1.5);g.lineTo(1.43*r,r);g.lineTo(-1.43*r,r);g.closePath();g.fill();g.stroke()
    }else if(armor.has(kind)){
      g.fillRect(-1.17*r,-.77*r,2.34*r,1.54*r);g.strokeRect(-1.17*r,-.77*r,2.34*r,1.54*r);
      if(kind==='MCV'){g.fillStyle='#263746';g.fillRect(-1.25,-.45*r,2.5,.9*r)}
    }else {
      point(g,0,0,r,color,'#0f242b');
      if(active&&kind==='Rocket'){g.lineWidth=1.65;walk(g,[[-r*.55,1],[0,-r*.45],[r*.55,1]],'#0a2735',1.6)}
    }
    if((accent||scene)&&u[6]<19){
      g.fillStyle='#0b1c27';g.fillRect(-8,r+3,16,2);g.fillStyle=color;g.fillRect(-8,r+3,.8*u[6],2);
    }
    g.restore();
  }
  const pin=store.pov!==2&&track.ores&&p.oreFocus;
  if(pin&&t>=pin.at&&t-pin.at<4){
    const site=track.ores.sites[pin.idx];
    const x=X(site.pad[0]),y=Y(site.pad[1]),txt=mineTitle(site,pin.idx)+' · '+pin.event;
    const source=map.mines[pin.idx];
    g.save();g.lineWidth=1.8;
    if(source)walk(g,[[X(source[0]),Y(source[1])],[x,y]],theme.gold,2.1);
    point(g,x,y,12,'#efbc4322',theme.gold);
    g.font='bold 12px "Microsoft YaHei", sans-serif';
    const size=g.measureText(txt).width+18;
    const lx=Math.max(4,Math.min(w-size-4,x-size*.5)),ly=y<50?y+16:y-40;
    g.fillStyle='#14212ef5';g.fillRect(lx,ly,size,23);g.fillStyle=theme.gold;
    g.textAlign='center';g.fillText(txt,lx+size*.5,ly+16);
    g.restore();
  }else if(!scene&&mark&&X(mark[3])>=0&&X(mark[3])<w&&Y(mark[4])>=0&&Y(mark[4])<h){
    const x=X(mark[3]),y=Y(mark[4]),txt=describe(mark,f);g.font='bold 12px "Microsoft YaHei", sans-serif';
    const size=g.measureText(txt).width+18;
    const anchorX=Math.max(4,Math.min(w-size-4,x-size*.5)),anchorY=y<50?y+15:y-39;
    g.fillStyle='#112433ef';g.fillRect(anchorX,anchorY,size,23);g.lineWidth=1;g.strokeStyle='#ad936a';g.strokeRect(anchorX,anchorY,size,23);
    g.fillStyle=theme.gold;g.fillText(txt,anchorX+size*.5,anchorY+16);
  }
  p.info.textContent=(store.time>=f.ticks/20?'已结束 · ':'')+fineClock(t)+'  /  '+clock(f.ticks/20);
}

// Keep information from the other seat out of the inspection UI, too.
function tooltip(p,event){
  const bounds=p.canvas.getBoundingClientRect(),mx=event.clientX-bounds.left,my=event.clientY-bounds.top;
  const t=p.tip;t.hidden=true;
  let best=12,u;
  for(const [x,y,r,v] of p.hit||[]){
    const d=Math.hypot(mx-x,my-y)-r*.3;
    if(d<=best){best=d;u=v}
  }
  if(!u)return;
  const who=u[2]===p.meta.side?'研究方':u[2]<0?'中立':'对手';
  const taken=u[2]===side(p.meta)||side(p.meta)===-1;
  const detail=taken&&tag(u)==='Hauler'&&u[7]?' · 已展开':'';
  t.textContent=who+'  '+describe(u,p.meta)+detail+'\n坐标 ('+u[3]+', '+u[4]+')   耐久约 '+(u[6]*5)+'%';
  t.hidden=false;t.style.left=Math.max(4,Math.min(bounds.width-t.offsetWidth-4,mx+10))+'px';
  t.style.top=(my+t.offsetHeight+14>bounds.height?Math.max(2,my-t.offsetHeight-13):my+13)+'px';
}
function button(title,t){
  const b=document.createElement('button');b.type='button';b.dataset.at=t;
  b.textContent=title;b.addEventListener('click',()=>{playing(false);seek(t)});
  return b;
}
function meter(p,stats) {
  const f=p.meta,viewer=side(f),order=[f.side,1-f.side];
  p.meter.replaceChildren();
  if(p.track.strength&&viewer!==1-f.side){
    const t=p.track.frames[p.frame][0];
    const values=p.track.strength.filter(a=>a[0]<=t);
    const el=document.createElement('span');
    el.textContent=values.length?'存活 '+values.at(-1)[1]+' / '+values[0][1]+'　合计耐久 '+nf(values.at(-1)[2])+' / '+nf(values[0][2]):'双方正在就位';
    p.meter.append(el);return;
  }
  for(const id of order) {
    const span=document.createElement('span'),dot=document.createElement('i');
    dot.className=id===f.side?'ours':'theirs';span.append(dot);
    if(viewer>=0&&id!==viewer){
      span.append('可见目标 ');
      const b=document.createElement('b');b.textContent=p.track.frames[p.frame][2].filter(u=>u[2]===id&&allowed(u,viewer)).length;
      span.append(b);p.meter.append(span);continue;
    }
    const [cash,income,kills,lost,tech,bases,mines]=stats[id];
    const report=f.blitz?[['资金','∞'],['存续',bases],['击毁',kills]]:p.track.wall_cost!==undefined?[['采回',nf(income)],['采矿点',mines]]:[['资金',nf(cash)],['矿',mines],['击毁',kills]];
    for(const [text,val] of report){
      const b=document.createElement('b');b.textContent=val;
      span.append(text+' ',b,'　');
    }
    span.title=(f.blitz?'满编决战 · 无限供给':'累计收入 '+nf(income))+' · 损失 '+lost+' · 胜负建筑与基地车 '+bases+' · 科技 '+tech;
    p.meter.append(span);
  }
}
function mineTitle(site,idx){
  if(site.pad[0]===0&&!site.sea)return '中心矿';
  return (site.sea?'海矿 ':'陆矿 ')+idx;
}
function oreLedger(p,t,onSide){
  const box=$('.orelog',p.comment),ore=p.track.ores;
  box.hidden=!ore||!onSide;
  if(box.hidden){box.replaceChildren();p.oreKey=null;return}
  const seen=ore.events.filter(row=>row[0]<=t+.0001);
  if(seen.length===p.oreKey)return;
  p.oreKey=seen.length;
  const mines=new Map();
  let total=0;
  for(const [at,idx,key,value]of seen){
    if(!mines.has(idx))mines.set(idx,{paid:0,count:0});
    const row=mines.get(idx);
    if(key==='paid'){
      row.paid+=value;total+=value;row.count++;
      row.first??=at;row.last=at;
    }else{
      row.status=key;row.changed=at;
      if(key==='site')row.site??=at;
      if(key==='worker')row.worker??=at;
    }
  }
  const bar=document.createElement('div'),title=document.createElement('b'),sum=document.createElement('strong');
  title.textContent='各矿已确认交款';sum.textContent=nf(total);
  bar.className='paid-head';bar.append(title,sum);
  box.replaceChildren(bar);
  if(!mines.size){
    const empty=document.createElement('div');empty.className='ore-note';empty.textContent='尚未观察到己方精炼厂运转。';box.append(empty);return
  }
  for(const [i,r]of mines){
    const s=ore.sites[i],item=document.createElement('div'),label=document.createElement('b'),state=document.createElement('span'),amount=document.createElement('strong'),times=document.createElement('div');
    item.className='ore-line';times.className='ore-times';
    label.textContent=mineTitle(s,i);
    label.title='精炼厂位置 ('+s.pad.join(', ')+')';
    state.textContent=({worker:'已配车',idle:'缺矿车',site:'待配车',lost:'已失去'})[r.status];
    amount.textContent=r.count+' 车 · '+nf(r.paid);
    if(s.pad[0]===0&&!s.sea)item.classList.add('ore-center');
    if(['idle','lost'].includes(r.status))state.className='ore-down';
    const points=[['建好',r.site],['配车',r.worker],['首车',r.first]];
    if(r.last!==r.first)points.push(['最近交矿',r.last]);
    if(r.status==='lost'||r.status==='idle')points.push([state.textContent,r.changed]);
    for(const [name,when]of points){
      if(when==null)continue;
      const b=button(name+' '+fineClock(when),when);
      b.setAttribute('aria-label',label.textContent+' '+b.textContent);
      b.addEventListener('click',()=>{
        p.oreFocus={at:when,idx:i,event:name};chart(p,p.frame);
        const view=p.canvas.getBoundingClientRect();
        if(view.top<0||view.bottom>innerHeight)p.article.scrollIntoView({block:'center'});
      });
      times.append(b)
    }
    item.append(label,state,amount,times);box.append(item)
  }
  const note=document.createElement('div');
  note.className='ore-note';
  note.textContent='点击时间回看。按矿位累计，首次建好和配车取最早记录。每半秒核对卸货，交矿后立即损失的车辆可能漏计。补给站和协议收入另计。';
  box.append(note);
}
const ordersKey = {
  basic:['步枪兵与火箭兵','#f5c173'],infantry:['其他步兵','#b9acfa'],
  vehicle:['战车','#73ebd9'],aircraft:['空军','#7bbdfd'],ship:['海军','#ed8ba7']
};
const contactsKey={
  capital_ship:'大型水面舰',submarine:'潜艇',naval_transport:'运兵船',gunship:'武装直升机',
  artillery:'远程火力',strike_air:'固定翼飞机',fire_base:'重型防御塔',shipyard:'船厂',armor:'重装甲'
};
function ledger(p,onSide){
  const box=$('.receipts',p.comment),f=p.meta;
  box.hidden=!onSide||!f.receipts?.length;
  if(box.hidden){box.replaceChildren();p.paidKey=null;return}
  const t=Math.min(store.time,f.ticks/20),orders=f.receipts.filter(row=>row[0]<=t+.0001);
  const events=Object.entries(f.contacts||{}).filter(([id,s])=>contactsKey[id]&&s<=t).sort((a,b)=>b[1]-a[1]);
  const key=orders.length+'-'+events.length;
  if(p.paidKey===key)return;
  p.paidKey=key;
  const totals=Object.fromEntries(Object.keys(ordersKey).map(key=>[key,0]));
  let total=0,misc=0;
  for(const [,,cost,k] of orders){
    if(k==='infrastructure'){misc+=cost;continue}
    total+=cost;totals[k]+=cost;
  }
  const title=document.createElement('div'),bar=document.createElement('div'),keyline=document.createElement('div');
  title.className='paid-head';bar.className='paid-bar';keyline.className='paid-key';
  const value=document.createElement('b');value.textContent='作战单位下单额　'+nf(total);
  title.append(value,document.createTextNode('基础步兵占 '+(total?Math.round(100*totals.basic/total)+'%':'—')));
  for(const [k,[label,color]] of Object.entries(ordersKey)){
    if(!totals[k])continue;
    const v=document.createElement('i'),o=document.createElement('span');
    v.style.width=(100*totals[k]/total)+'%';v.style.background=color;
    v.title=label+' '+nf(totals[k]);bar.append(v);
    o.textContent=v.title;o.style.setProperty('--sector',color);keyline.append(o);
  }
  const detail=document.createElement('details'),info=document.createElement('summary');
  detail.open=$('details',box)?.open??false;
  info.textContent='全部下单记录 · '+orders.length+' 笔';
  detail.append(info);
  const more=document.createElement('div');
  more.className='paid-list';
  const name=i=>FILMS.names[f.side===0?f.f:f.ef][i]||FILMS.kinds[i];
  for(const [s,i,cost] of orders.slice().reverse()){
    const b=button('',s),stamp=document.createElement('b'),v=document.createElement('span');
    stamp.textContent=fineClock(s);
    v.textContent=nf(cost);
    b.append(stamp,name(i),v);
    more.append(b);
  }
  detail.append(more);
  const note=document.createElement('div');note.className='paid-note';
  note.textContent='建筑、基地车、工程师和矿车另计 '+nf(misc)+'。只统计已受理的生产订单，未扣取消和出售退款。';
  if(f.turnover)note.textContent+=' 包含 '+fineClock(f.turnover)+' 接管前的订单。';
  const intel=document.createElement('div');intel.className='paid-sighting';
  for(const [id,s] of events.slice(0,3)){
    const b=button(fineClock(s)+'　发现'+contactsKey[id],s);
    b.title='跳到录像中首次采样到此类目标的时刻';
    intel.append(b);
  }
  box.replaceChildren(title,bar,keyline,intel,detail,note);
}
// These are archived seat-local estimates. Compare them with the most recent
// world sample at each decision only in the full post-game view.
function reasoning(p){
  const host=$('.reasoning',p.comment);
  const rows=p.decisions.filter(r=>r[0]<=store.time+.0001);
  const world=store.pov===0;
  const key=rows.length+'-'+store.pov;
  if(key===p.decisionKey)return;
  p.decisionKey=key;
  host.hidden=store.pov===2||!rows.length;
  host.replaceChildren();
  if(host.hidden)return;
  const [t,,plan,cash,spent,bank,age]=rows.at(-1);
  const at=getFrame(p.track.frames,t);
  const frame=p.track.frames[at];
  const summary=document.createElement('summary');
  const label=document.createElement('span');
  label.textContent=fineClock(t)+'　'+plan.split('+').slice(0,2).map(k=>roles[k]||k).join(' · ');
  summary.append('侦察与判断　',label);
  host.append(summary);
  const hand=document.createElement('div');
  hand.className='brief-grid';
  function item(k,v,color){
    const entry=document.createElement('div'),amount=document.createElement('b');
    amount.style.color=color;amount.textContent=nf(v);entry.append(k,amount);hand.append(entry);
  }
  item('己方资金',cash,theme.white);
  item('推算对手支出',spent,theme.blue);
  item('待查资金',bank,theme.gold);
  if(world)item('对手实有资金',frame[1][1-p.meta.side][0],theme.red);
  host.append(hand);
  const legend=document.createElement('div');
  legend.className='brief-legend';
  const lane=(name,color)=>{
    const el=document.createElement('span');el.textContent=name;
    el.style.setProperty('--series',color);legend.append(el);
  };
  lane('待查资金',theme.gold);
  if(world)lane('对手实有资金',theme.red);
  const numbers=rows.map(row=>{
    if(!world)return [row[0],row[5]];
    const i=getFrame(p.track.frames,row[0]);
    return [row[0],row[5],p.track.frames[i][1][1-p.meta.side][0]];
  });
  const ceiling=Math.max(500,Math.ceil(Math.max(...numbers.flatMap(r=>r.slice(1)))/500)*500);
  const scale=document.createElement('span');scale.textContent='纵轴 0 至 '+nf(ceiling);
  legend.append(scale);
  const plot=document.createElement('div');plot.className='brief-plot';
  const shape=(tag,attrs={})=>{
    const node=document.createElementNS('http://www.w3.org/2000/svg',tag);
    for(const [k,v] of Object.entries(attrs))node.setAttribute(k,v);
    return node;
  };
  const area=shape('svg',{viewBox:'0 0 500 100',preserveAspectRatio:'none','aria-hidden':'true'});
  const x=tick=>8+484*tick/Math.max(1,t);
  const y=v=>94-86*v/ceiling;
  for(const y0 of [8,51,94])area.append(shape('line',{x1:8,x2:492,y1:y0,y2:y0,stroke:'#2b4050'}));
  const series=(k,color,dash)=>{
    const points=numbers.map(v=>x(v[0])+','+y(v[k])).join(' ');
    area.append(shape('polyline',{points,fill:'none',stroke:color,'stroke-linejoin':'round',
        'stroke-width':2,'stroke-dasharray':dash,'vector-effect':'non-scaling-stroke'}));
  };
  if(world)series(2,theme.red,'4 4');
  series(1,theme.gold,'none');
  plot.append(area);
  for(const row of numbers){
    const point=button('',row[0]);
    point.className='brief-point';
    point.title=fineClock(row[0])+'　待查 '+nf(row[1])+(world?'　对手实有 '+nf(row[2]):'');
    point.setAttribute('aria-label',point.title);
    point.style.left=x(row[0])/5+'%';
    point.style.top=y(row[1])+'%';
    plot.append(point);
  }
  const ends=document.createElement('div');
  ends.className='brief-ends';
  for(const text of ['00:00','选择圆点回看判断',fineClock(t)]){
    const entry=document.createElement('span');entry.textContent=text;ends.append(entry);
  }
  const note=document.createElement('div');note.className='paid-note';
  note.textContent='待查资金按开局金额加推算收入、减去已观察到的支出计算。钱可能已花在视野外。基地与产线情报空窗 '+(age===180?'至少 ':'')+age+' 秒。';
  if(world)note.textContent+=' 实有资金只在赛后全局显示，取决策时或之前最近的录像采样，本次取自 '+fineClock(frame[0])+'。';
  else note.textContent+=' 切换全局可核对当时的对手余额。';
  host.append(legend,plot,ends,note);
}
function dispatch(p){
  const frame=p.track.frames[p.frame],when=frame[0];
  meter(p,frame[1]);
  const onSide=side(p.meta)===p.meta.side||store.pov===0,events=$('.events',p.comment);
  events.replaceChildren();
  oreLedger(p,when,onSide);
  if(!onSide){events.textContent='对手看不到研究方的指令和载员。';return}
  const valid=p.events.filter(e=>e.time<=when+.0001);
  if(!valid.length){events.textContent=group().drill?'对照演练没有策略日志。':'暂无已记录的关键指令。';return}
  const recent=new Set();
  for(let i=valid.length-1;i>=0&&recent.size<5;--i){
    const e=valid[i];
    if(recent.has(e.label))continue;
    recent.add(e.label);
    const b=button(e.label,e.time),stamp=document.createElement('b');
    stamp.textContent=fineClock(e.time);b.prepend(stamp);events.append(b)
  }
}
function seek(t,force=false){
  store.time=Math.min(store.end,Math.max(0,t));
  $('#seek').value=store.time;$('#now').textContent=fineClock(store.time);
  for(const p of store.panes){
    const i=getFrame(p.track.frames,store.time);
    ledger(p,store.pov!==2);
    reasoning(p);
    if(force||i!==p.frame){
      p.tip.hidden=true;p.frame=i;chart(p,i);dispatch(p)
    }
  }
  for(const b of $$('#jumps button'))b.classList.toggle('current',Math.abs(store.time-Number(b.dataset.at))<(group().stepSeconds?group().stepSeconds/2:group().precision ? .0499 : .75));
  if(store.time>=store.end&&store.playing)playing(false);
}
function animate(now){
  if(!store.playing)return;
  const delta=store.previous?Math.min(.2,(now-store.previous)/1000):0;store.previous=now;
  seek(store.time+delta*store.speed);
  if(store.playing)store.raf=requestAnimationFrame(animate)
}
function playing(state){
  if(store.raf)cancelAnimationFrame(store.raf);
  if(state&&store.time>=store.end)seek(0);
  store.playing=state;store.previous=0;
  $('#play').textContent=state?'Ⅱ 暂停':'▶ 播放';
  if(state)store.raf=requestAnimationFrame(animate)
}
function context(){
  const g=group(),f=g.films[0],us=f.side===0?f.f:f.ef,enemy=f.side===0?f.ef:f.f;
  $('#headline').textContent=g.title;$('#intro').textContent=store.pov===2?'仅显示对手当前能看到的单位和记忆中的建筑。隐藏分支意图、研究方的指令、资金和载员。':g.intro;
  $('#scenario').textContent=maps[f.map]+'　'+faction[us]+' 对 '+faction[enemy]+(f.blitz?'　决战编组':'　各 '+nf(f.cash))+'　'+(names[f.opponent]||f.opponent);
  $('#sidenote').textContent=['赛后全局数据 · 可切换可见单位','研究方视野 · 虚线框是建筑残影','对手视野 · 虚线框是建筑残影'][store.pov];
  $('#emphasis').textContent=g.precision?(g.focus==='Warden'?'步兵小队 · 箭头标记火箭兵':'战车小队'):'高亮'+({Lander:'运兵船',MCV:'基地车',Scout:'侦察车',Hauler:'矿车',Base:'指挥部',Engineer:'工程师',Cruiser:'巡洋舰'}[g.focus]||FILMS.names[us][FILMS.kinds.indexOf(g.focus)]||'目标');
  for(const p of store.panes){
    const f=p.meta,scope=store.pov===2;
    for(const [i,option] of Array.from(p.select.options).entries())option.textContent=scope?'分支 '+(i+1):g.films[i].title;
    $('h3',p.comment).textContent=p.letter+'　'+p.select.selectedOptions[0].textContent;
    $('p',p.comment).textContent=scope?'':f.caption;
    p.outcome.hidden=scope;
  }
  for(const el of $$('[data-pov]'))el.setAttribute('aria-pressed',Number(el.dataset.pov)===store.pov);
}
function pane(meta,track,i){
  const article=$('#chart').content.firstElementChild.cloneNode(true);
  const comment=$('#comment').content.firstElementChild.cloneNode(true);
  const letter='AB'[i],select=$('.branch',article),result=$('.outcome',article),film=$('.film',article);
  $('.letter',article).textContent=letter;
  result.classList.add(meta.score);result.textContent=outcome[meta.score]||meta.score;
  film.href=meta.path;film.download=meta.id+'.tfr';film.textContent=meta.id+' ↓';
  film.title='下载完整录像 '+meta.id+'.tfr';
  select.setAttribute('aria-label','选择分支 '+letter);
  group().films.forEach((f,n)=>select.add(new Option(f.title,n)));
  select.selectedIndex=store.choices[i];
  select.addEventListener('change',()=>{
    const next=[...store.choices],target=select.selectedIndex;
    if(target===next[1-i])next[1-i]=next[i];
    next[i]=target;compare(store.caseIndex,next,store.time)
  });
  const p={article,comment,meta,track,letter,frame:-1,select,outcome:result,
    canvas:$('canvas',article),tip:$('.tip',article),meter:$('.meter',article),info:$('.info',article),
    decisions:track.events.filter(v=>v[1]==='decision'&&v.length>=9&&!meta.blitz&&meta.score!=='drill'),
    events:[...track.events,...(meta.shift||[]).map(([t,key,...args])=>[t,'budget-retool-'+key,...args])]
      .map(e=>({time:e[0],label:showEvent(e,meta)})).filter(e=>e.label).sort((a,b)=>a.time-b.time)};
  p.canvas.setAttribute('aria-label',letter+' 分支战术地图');
  p.canvas.addEventListener('pointermove',e=>tooltip(p,e));
  p.canvas.addEventListener('pointerdown',e=>tooltip(p,e));
  p.canvas.addEventListener('pointerleave',()=>p.tip.hidden=true);
  return p;
}
const openingTimes=[96,90,65,55,92,46,169,94,106,64];
async function compare(index,choices,time){
  playing(false);
  const g=FILMS.groups[index],ticket=++store.ticket;
  if(!g)return;
  const selected=choices||g.default,meta=selected.map(i=>g.films[i]);
  $('#panes').setAttribute('aria-busy',true);$('#case').selectedIndex=index;
  const tracks=await Promise.all(meta.map(f=>loadTrack(f.id))).catch(e=>{
    if(ticket===store.ticket){
      $('#panes').removeAttribute('aria-busy');
      $('#panes').textContent=e.message+'。请保留完整的 arena/helm 文件夹，再从战术档案重新选择。';
      $('#readouts').replaceChildren();
      store.panes=[];
    }
    return null
  });
  if(ticket!==store.ticket||!tracks)return;
  const fresh=!store.panes.length||index!==store.caseIndex;
  store.caseIndex=index;store.choices=selected.slice();store.focus=g.focus;
  if(fresh){
    setMagnifier(Boolean(g.scene));
    store.speed=g.precision||g.stepSeconds ? .5 : (g.films[0].blitz&&g.stride<10?1:4);$('#rate').value=store.speed===.5?'.5':String(store.speed);
    for(const [id,dir,sgn] of [['back','后退','−'],['forward','前进','+']]){
      const el=$('#'+id),s=g.stepSeconds||(g.precision?0.1:5);
      el.textContent=sgn+s;el.title=dir+' '+s+' 秒';el.setAttribute('aria-label',el.title);
    }
  }
  store.end=Math.max(...meta.map(f=>f.ticks/20));
  store.panes=meta.map((m,i)=>pane(m,tracks[i],i));context();
  $('#panes').replaceChildren(...store.panes.map(p=>p.article));$('#panes').removeAttribute('aria-busy');
  $('#readouts').replaceChildren(...store.panes.map(p=>p.comment));
  $('#seek').max=store.end;$('#end').textContent=clock(store.end);
  $('#jumps').replaceChildren(...g.jump.filter(t=>t<=store.end).map(t=>button(fineClock(t),t)));
  const stride=meta[0].stride/20;
  $('#resolution').textContent=(g.drill?'受控演练':g.official?'冻结测试对照':'开发期战术对照')+' · 每 '+stride+' 秒取样。'+(g.precision||g.observe_trails?'全局橙圈标出实际落区。单方视野只显示可见弹迹，浅蓝圈是研究方根据弹道推算的落区。方向键每次移动 '+(g.stepSeconds||0.1)+' 秒。':'结束的分支停在终局。策略指令不等于执行结果。');
  $('#verified').textContent='逐帧核验　'+nf(meta.reduce((s,f)=>s+f.ticks,0))+' 帧';
  $('#which').replaceChildren(...store.panes.map(p=>{
    const a=document.createElement('a');a.textContent=p.letter+'　'+p.meta.id+'.tfr ↓';
    a.href=p.meta.path;a.download=p.meta.id+'.tfr';return a
  }));
  seek(time??g.start??openingTimes[index]??g.jump[1]??0,true);
}
function route(){
  const id=location.hash.slice(1),page=['score','training'].includes(id)?id:'compare';
  for(const s of $$('main>section'))s.hidden=s.id!==page;
  for(const el of $$('nav a'))el.classList.toggle('active',el.hash==='#'+page);
  if(page!=='compare')playing(false);
  else{
    const groupId=/^g(\d+)$/.exec(id),n=Number(groupId?.[1])-1;
    if(FILMS.groups[n]&&n!==store.caseIndex)compare(n);
    else if(!store.panes.length)compare(Number.isInteger(n)&&FILMS.groups[n]?n:0);
    else seek(store.time,true);
  }
  window.scrollTo(0,0)
}
const chapters={1:'登陆、侦察与经济',7:'逆风、佯攻与迁移',11:'反碾压与守矿',14:'分散与躲炮',18:'决战开场',20:'转型与救援',27:'穿过炮火',30:'近岸建造与反舰',34:'战场决策',39:'基地转移',41:'自主搜索的陪练',44:'低预算转产',47:'沿岸建造与兵种配合',50:'岚翼协议试验',52:'首轮选拔',55:'驻军、开矿与保卫矿线'};
FILMS.groups.forEach((g,i)=>{
  const select=$('#case');
  if(chapters[i+1]){
    const block=document.createElement('optgroup');
    block.label=chapters[i+1];select.appendChild(block)
  }
  select.lastElementChild.appendChild(new Option(pad(i+1)+'　'+g.title,i))
});
$('#case').addEventListener('change',e=>{
  const index=e.target.selectedIndex;
  history.replaceState(null,'','#g'+pad(index+1));compare(index)
});
document.querySelectorAll('[data-pov]').forEach(b=>b.addEventListener('click',()=>{
  store.pov=Number(b.dataset.pov);context();seek(store.time,true)
}));
$('#magnify').onclick=()=>{
  setMagnifier(!store.zoom);seek(store.time,true);
};
$('#guide').onclick=()=>{playing(false);$('#how').showModal()};
$('#play').onclick=()=>playing(!store.playing);
$('#rate').onchange=e=>store.speed=Number(e.target.value);
$('#seek').oninput=e=>seek(Number(e.target.value));
const strideSeconds=()=>group().stepSeconds||(group().precision ? .1 : 5);
$('#back').onclick=()=>seek(store.time-strideSeconds());
$('#forward').onclick=()=>seek(store.time+strideSeconds());
document.addEventListener('keydown',e=>{
  if($('#compare').hidden||$('#how').open||e.target.matches('button,select,input,a')||e.ctrlKey||e.altKey||e.metaKey)return;
  if(!['Space','ArrowLeft','ArrowRight'].includes(e.code))return;
  e.preventDefault();
  if(e.code==='Space')playing(!store.playing);
  else seek(store.time+(e.code==='ArrowLeft'?-strideSeconds():strideSeconds()))
});
window.addEventListener('resize',()=>seek(store.time,true));
window.addEventListener('hashchange',route);
document.addEventListener('visibilitychange',()=>{if(document.hidden)playing(false)});
route();
