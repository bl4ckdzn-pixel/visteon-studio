// Vehicle menus for the local MIB2 preview. No hardware or GPS inputs.
const vehiclePages=[
 ['offroadVW','Offroad'],['journeyVW','Dados da viagem'],['eco','Treino Think Blue.'],
 ['stateVW','Estado do veículo'],['gli','Monitor de desempenho'],['parkVW','ParkPilot']
];
const vehicleViews=[...vehiclePages.map(x=>x[0]),'health','service'];
let selectionOpen=false, compassOpen=false, headingVW=147, journeyPage=0;
const sensors=Array(8).fill(0);
const instruments=[0,1,2];
glass.style.setProperty('--views','url(data:image/png;base64,__VIEWS__)');

Object.assign(dict,{
 'Estado do veículo':['Vehicle status','Estado del vehículo'],'Componentes':['Components','Componentes'],
 'Dados da viagem':['Driving data','Datos del viaje'],'Treino Think Blue.':['Think Blue. Trainer.','Entrenador Think Blue.'],
 'Desde a partida':['Since start','Desde la salida'],'Desde abastecimento':['Since refuelling','Desde repostaje'],
 'Modo autoescola':['Driving school','Autoescuela'],'Bússola':['Compass','Brújula'],
 'Informações Offroad':['Offroad information','Información Offroad'],'Sem alertas':['No warnings','Sin alertas'],
 'Detalhes':['Details','Detalles'],'Config.':['Setup','Ajustes'],'Percurso simulado':['Simulated path','Trayecto simulado'],
 'Toque em um setor para simular a distância':['Tap a sector to simulate distance','Toca un sector para simular la distancia'],
 'Frente':['Front','Frente'],'Traseira':['Rear','Trasera'],'Livre':['Clear','Libre'],'Próximo':['Near','Cerca'],
 'Muito perto':['Very close','Muy cerca'],'Mais dados':['More data','Más datos'],'Limpar':['Clear','Borrar']
});
function vehicleList(){
 return btn('carMenu','','','dismissVW','Fechar')+'<div class="selectorVW">'+
  vehiclePages.filter(([id])=>!feed32||supported32.includes(id)).map(([id,name])=>btn(id,name,'',view===id?'currentVW':'')).join('')+'</div>';
}
function carBar(extra=[]){
 return edge12([['carMenu','Seleção','selectVW',selectionOpen?'on':''],toFM,...extra,['go:6','Config.','gear']]);
}
function stateVW(){
 const alerts=[...notices12].map(i=>t(components12[i][0])).join(' · ');
 return topMenu12()+'<div class="gaugeTitle">Estado do veículo</div><div class="statusVW">'+
  '<div class="summaryVW"><div class="'+(alerts?'warn':'good')+'">'+icon(alerts?'service':'check')+t(alerts?'Atenção':'OK')+'</div>'+
  '<div>'+(alerts||t('Sem alertas'))+'</div>'+btn('openHealth','Detalhes','next','metal')+'</div>'+
  btn('openHealth','<span class="frontVW"></span>','','sedanVW','Componentes')+'</div>'+
  carBar([['service','Manutenção','service']]);
}
function journeyReadings(){
 if(feed32){
  const [km,min,avg,mean]=feed32.trips[journeyPage];
  const field=field34;
  return [field(km,'km'),min==null?'—':Math.floor(min/60)+':'+String(Math.floor(min%60)).padStart(2,'0')+' h',
   journeyPage===2?field(mean,'km/h',0):field(avg,'km/l'),journeyPage===2?field(avg,'km/l'):field(feed32.litersHour,'l/h'),
   field(feed32.speedKmh,'km/h',0),field(feed32.range,'km',0)]
 }
 const km=engine.tripDistance(),liters=engine.tripFuel(),speed=engine.stat(0);
 const average=liters>0?km/liters:0;
 const range=Math.max(0,Math.floor((18-liters)*average/5)*5);
 const minutes=Math.floor(engine.tripSeconds()/60);
 const duration=m=>Math.floor(m/60)+':'+String(m%60).padStart(2,'0')+' h';
 const mean=m=>field34(m*3600/Math.max(1,engine.tripSeconds()),'km/h',0);
 const fields=[
  [field34(km,'km'),duration(minutes),'Ø '+field34(average,'km/l'),fmt(engine.flow())+' l/h'],
  [field34(km+128,'km'),duration(minutes+145),'Ø '+field34((km+128)/(liters+10),'km/l'),fmt(engine.flow())+' l/h'],
  [field34(km,'km'),duration(minutes),'Ø '+mean(km),'Ø '+field34(average,'km/l')]
 ];
 return [...fields[journeyPage],field34(speed,'km/h',0),field34(range,'km',0)];
}
function updateJourney(){
 if(view!=='journeyVW')return;
 const data=journeyReadings();
 glass.querySelectorAll('[data-reading]').forEach(e=>e.textContent=data[+e.dataset.reading]);
}
function journeyVW(){
 const data=journeyReadings(),field=i=>'<span data-reading="'+i+'">'+data[i]+'</span>';
 const name=['Desde a partida','Desde abastecimento','Modo autoescola'][journeyPage];
 const rows=[['Distância',0,'mode'],['Tempo',1,'timer'],[journeyPage===2?'Velocidade média':'Consumo médio',2,journeyPage===2?'sport':'fuel'],[journeyPage===2?'Consumo médio':'Instantâneo',3,'fuel'],['Autonomia',5,'fuel']];
 const summary=rows.map(([label,id,ic])=>'<div>'+icon(ic)+'<span>'+t(label)+'</span>'+field(id)+'</div>').join('');
 return topMenu12()+title(name,'journeyPrev',btn('journeyNext','','next','','Avançar'))+
  '<div class="driveVW"><div class="tripScene"><div class="metricsVW">'+icon('sport')+'<span>'+t('Velocidade')+'</span>'+field(4)+'</div>'+
  '<div class="roadVW"><div class="tripCar"><span class="sideVW"></span></div></div></div>'+
  '<div class="tripRows">'+summary+'</div></div>'+carBar([['go:2','Mais dados','list']]);
}
function ecoVW(){
 const v=engine.stat(0),l=engine.stat(1),score=Math.max(0,Math.round(100-l*.68-Math.max(0,v-90)*.45));
 const ring=(value,unit)=>'<div class="ecoRing"><small>Desde a partida</small>'+value+'<small>'+unit+'</small></div>';
 return topMenu12()+'<div class="gaugeTitle">Treino Think Blue.</div><div class="ecoVW">'+
 ring(score+'<sub>/100</sub>','Blue Score')+'<div class="efficiencyVW" style="--score:'+score+'%"><i></i></div>'+
 ring(fmt(display34(v/engine.flow(),'km/l')),'Ø '+unit34('km/l'))+'</div>'+carBar();
}
function offroadVW(){
 const readings=[['wheel','0°'],['compassVW',Math.round(headingVW)+'°'],['oil',Math.round(measures12()[0])+' °C'],['thermo',Math.round(measures12()[3])+' °C'],['sport',field34(engine.stat(0),'km/h',0)]];
 return topMenu12()+'<div class="gaugeTitle">Informações Offroad</div><div class="offroadVW">'+instruments.map((k,i)=>{
  const [art,value]=readings[k];
  return '<div>'+btn('prevVW:'+i,'','back','arrowVW','Anterior')+btn('nextVW:'+i,'<span>'+value+icon(art)+'</span>','','instrumentVW','Avançar')+btn('nextVW:'+i,'','next','arrowVW','Avançar')+'</div>';
 }).join('')+'</div>'+carBar();
}
// Each sensor uses its own unmodified 5532 OVG export at native size.
// Positions below register the bounding boxes, not generated sector shapes.
const ops28=/* STOCK_OPS */{};
const zones28=['vra','vrm','vlm','vla','hra','hrm','hlm','hla'];
const placement28={
 vra:[0,30,[[97,32],[87,22],[77,12],[67,2],[65,0],[63,-1]]],
 vrm:[0,48,[[86,45],[74,39],[62,32],[50,26],[38,19],[26,13],[14,6],[2,0]]],
 vlm:[0,150,[[86,2],[74,2],[62,2],[50,2],[38,2],[26,2],[14,2],[2,2]]],
 vla:[0,152,[[97,36],[87,36],[77,36],[67,36],[65,28],[64,20]]],
 hra:[0,28,[[1,31],[25,22],[32,12],[39,2],[37,1],[35,-1]]],
 hrm:[0,31,[[16,61],[51,55],[61,49],[72,42],[82,36],[92,30],[103,24],[113,18],[123,11],[134,5],[144,-1]]],
 hlm:[0,150,[[16,2],[51,2],[61,2],[72,2],[82,2],[92,2],[103,2],[113,2],[123,2],[134,2],[144,2]]],
 hla:[0,153,[[1,37],[25,37],[32,37],[39,37],[37,29],[35,21]]]
};
function opsImg28(key,x=0,y=0){
 return '<img alt="" style="left:'+x+'px;top:'+y+'px" src="data:image/png;base64,'+ops28[key]+'">'
}
function parkVW(){
 if(feed32&&!feed32.park)return topMenu12()+title('ParkPilot','gli')+'<div class="help12">Sensores indisponíveis</div>'+carBar();
 const bank=offset=>'<div class="bankVW">'+zones28.slice(offset,offset+4).map((zone,i)=>{
  const index=offset+i,level=sensors[index],[x,y,frames]=placement28[zone],step=frames.length-level;
  const label=t(offset?'Traseira':'Frente')+' '+(i+1)+' · '+t(!level?'Livre':!step?'Muito perto':'Próximo');
  const segment=level?opsImg28(zone+step+(step&&zone.endsWith('a')?'soft':''),...frames[step]):'';
  return '<button type="button" data-do="sector:'+index+'" aria-label="'+label+'"><span style="left:'+x+'px;top:'+(y-[0,85,150,215][i])+'px">'+opsImg28(zone)+segment+'</span></button>'
 }).join('')+'</div>';
 return topMenu12()+'<div class="parkTitle">'+btn('carMenu','','selectVW','','Seleção')+'ParkPilot'+btn('go:1',opsImg28('close'),'','','Fechar')+'</div>'+
  '<div class="parkingVW">'+bank(0)+'<span class="roofVW"></span>'+bank(4)+'</div>'+
  '<div class="parkHint"><span>'+opsImg28('warning')+t('Observe o percurso!')+'</span>'+btn('clearVW','','reset','','Limpar')+'</div>'
}
Object.assign(dict,{'Observe o percurso!':['Look! Safe to move?','¡Observe el recorrido!']});
function compassPanel(){
 if(!compassOpen)return '';
 return '<div class="compassVW">'+btn('compassVW','<span>Bússola</span> ×','','','Fechar')+
 '<div class="dialVW"><div class="roseVW">'+(prefs8.lang===1?['N','E','S','W']:['N','E','S','O']).map((n,i)=>'<b style="transform:rotate('+90*i+'deg) translateY(-99px) rotate(calc(var(--bearing) - '+90*i+'deg))">'+n+'</b>').join('')+
 '</div></div><span class="rearVW"></span></div>';
}
Object.assign(render12,{stateVW,journeyVW,parkVW,offroadVW,eco:ecoVW});
Object.assign(sheetHints,{stateVW:'Simulação local',journeyVW:'Consumo e distância simulados',parkVW:'Toque em um setor para simular a distância',offroadVW:'Simulação local',eco:'Simulação local'});
function vehicleAction(a,key){
 if(a==='setupNext'){
   const list=glass.querySelector('.setup20');
   list.scrollTo({top:list.scrollTop+list.clientHeight>=list.scrollHeight-1?0:list.scrollTop+list.clientHeight,behavior:reduce20()?'instant':'smooth'});return true
 }
 if(a==='pair20'){
   paired20=!paired20;
   if(!paired20&&callActive)mediaAction('call');
   renderView();return true
 }
 if(a==='carMenu'){selectionOpen=!selectionOpen;renderView();return true}
 if(vehicleViews.includes(a)){show(a);return true}
 if(a==='compassVW'){compassOpen=!compassOpen}
 else if(a==='journeyPrev'||a==='journeyNext')journeyPage=(journeyPage+(a==='journeyPrev'?2:1))%3;
 else if(a==='sector'){
  const size=placement28[zones28[key]][2].length;
  sensors[key]=(sensors[key]+1)%(size+1);
  renderView();glass.querySelector('[data-do="sector:'+key+'"]').focus({preventScroll:true});return true
 }
 else if(a==='clearVW')sensors.fill(0);
 else if(a==='prevVW'||a==='nextVW')instruments[key]=(instruments[key]+(a==='prevVW'?4:1))%5;
 else return false;
 renderView();return true;
}

// The compact and full maps share the same path, heading and remaining distance.
function city15(){
 const r=route10, line=coords10().map(v=>v.join(',')).join(' ');
 const avenues='M-10 287H226V170H830M378 -10V390M-20 73Q176 163 226 170T495 283L692 388M-10 382L274 -20M-20 219Q65 201 165 118L321 -12M380 352Q440 180 576 122L823 12';
 const streets='M0 118H226M165 0V287M226 0V170M226 234H378M304 -10V390M557 0V390M706 0V269H810M378 70H800M378 225H706M0 331H395M32 0V375M80 118V370M118 151V390M454 0V280M646 0V380M757 0V400M0 30H820M0 54H226M232 108H378M0 255H226M450 310H800M0 203H226M226 266H378M378 134H521M557 114H800M694 170V351M490 225V310M0 7L238 119M195 370L0 280M595 351L800 214M410 0L589 80M92 0L0 141';
 const roads=(d,w,c)=>'<path d="'+d+'" stroke="#101216" stroke-width="'+(w+3)+'"/><path d="'+d+'" stroke="'+c+'" stroke-width="'+w+'"/>';
 const labels=[[64,101,24,'R. das Flores'],[281,306,0,'Jardins'],[463,61,0,'Rua Paraná'],[610,161,0,'Av. Paulista'],[438,214,-39,'Av. Central'],[367,207,-90,'Rua Augusta'],[581,270,0,'Bela Vista'],[114,279,0,'Rua Brasil']];
 return '<svg class="city15" viewBox="0 0 800 351" preserveAspectRatio="xMidYMid slice"><g id="gMap">'+
 '<rect width="800" height="351" fill="#282932"/><path fill="#304a3d" d="M33 55H160V115H33ZM459 75H552L459 132ZM312 237H373V328H312ZM565 230H641V302H565Z"/><path stroke="#274969" stroke-width="29" d="M210 -18Q349 54 468 87T600 188Q640 293 825 322"/>'+
 roads(streets,4,'#50515a')+roads(avenues,9,'#8e8c89')+
 labels.map(([x,y,angle,name])=>'<text transform="translate('+x+' '+y+') rotate('+angle+')" text-anchor="middle" font-size="15" fill="#e4e3df" stroke="#202128" stroke-width="3" paint-order="stroke">'+name+'</text>').join('')+
 (r.block?'<path d="M226 170H378" stroke="#ec8427" stroke-width="13" stroke-dasharray="5 8"/>':'')+
 '<polyline points="'+line+'" stroke="#111931" stroke-width="14"/><polyline id="road10" points="'+line+'" stroke="#48adfa" stroke-width="8"/>'+
 points10.map(([x,y],i)=>i===r.stop?'<g transform="translate('+x+' '+y+')"><image href="'+png33('icon_flag')+'" x="-19" y="-38" width="38" height="38"/></g>':'<circle cx="'+x+'" cy="'+y+'" r="4" stroke="#fff" fill="#3984c3"/>').join('')+
 '<g id="self10"><circle r="21" fill="#3094fc33" stroke="#90c7ff" stroke-width="1"/><image href="'+png33('icon_navigation')+'" transform="rotate(90)" x="-30" y="-30" width="60" height="60"/></g></g></svg>';
}
const homeOptions={map:'Navegação',fm:'Rádio',phone:'Telefone',journeyVW:'Dados da viagem',media:'Mídias',stateVW:'Veículo',gli:'Monitor de desempenho'};
function homeEdit(){
 const rows=prefs8.homeSlots.map((k,i)=>btn('homePick:'+i,'<span>'+['Principal','Superior','Inferior'][(i-Number(sticky[5])+3)%3]+'</span><span>'+t(homeOptions[k])+'   ›</span>')).join('');
 return topBar()+title('Tela Home','go:16')+'<div class="stack">'+rows+'</div>'+bar([home,['go:16','Concluído','check']])
}
function homeHeader17(key){
 const item={map:'compassVW',fm:'radio',phone:'receiver',media:'note',stateVW:'car',journeyVW:'mode',gli:'sport'}[key];
 return '<span class="tileTop">'+icon(item)+t(homeOptions[key])+icon('next')+'</span>'
}
function tile15(key){
 if(key==='map')return '<span class="mapTile">'+city15()+'</span><span class="north17">N</span><span class="tileBottom">'+icon('mode')+'<span>'+t(stops10[route10.stop])+'</span><span id="remaining10"></span><i class="progress17"></i></span>';
 if(key==='fm'){
   const preset=prefs8.stations.indexOf(prefs8.freq);
   return '<span class="homeData radio17"><span><small>FM</small> '+mhz(prefs8.freq)+' <small>MHz</small></span><i class="scale17" style="--station:'+((prefs8.freq-875)/2.05)+'%"></i><span class="radioInfo17"><small>87,5</small><small>'+(preset<0?t('Manual'):t('Memória')+' '+(preset+1))+'</small><small>108</small></span></span>'
 }
 if(key==='phone')return '<span class="homeData phone17"><i>'+icon(callActive?'receiver':'phoneUSB')+'</i><span><span>'+t(callActive?'Chamada em curso':paired20?'Telefone conectado':'Conectar telefone')+'</span><small>'+icon('bluetooth17')+' Bluetooth · '+t(paired20?'Conectado':'Desconectado')+'</small></span></span>';
 if(key==='stateVW'){
   const state=attention12<0?'OK':t('Atenção')+' · '+notices12.size;
   return '<span class="vehicle17"><i class="frontVW"></i><span>'+t(attention12<0?'Nenhum registro.':components12[attention12][0])+'<small>'+state+'</small></span></span>'
 }
 const readings=journeyReadings(),m=measures12();
 const data={
   media:['note',track||t('Selecionar fonte'),track?mmss(audio.currentTime)+' / '+mmss(audio.duration):t('Áudio local'),track&&audio.duration?audio.currentTime/audio.duration:null],
   stateVW:['car',t(attention12<0?'Nenhum registro.':components12[attention12][0]),attention12<0?'OK':t('Atenção')+' · '+notices12.size,null],
   journeyVW:['mode',readings[0],readings[1]+'  ·  '+readings[5],null],
   gli:['oil',fmt(m[0],0)+' °C',t('Óleo')+'  ·  '+fmt(m[1],2)+' bar',m[0]/160]
 };
 const [ic,name,detail,level]=data[key];
 return '<span class="homeData">'+icon(ic)+'<span><span data-user>'+esc(name)+'</span><small>'+esc(detail)+'</small>'+(level==null?'':'<i class="meter17" style="--level:'+Math.min(100,level*100)+'%"></i>')+'</span></span>'
}

Object.assign(dict,{'Unidades':['Units','Unidades'],'Memória':['Preset','Memoria'],'Desconectado':['Disconnected','Desconectado']});
Object.assign(dict,{'Velocidade média':['Average speed','Velocidad media'],'Instantâneo':['Instantaneous','Instantáneo'],'Consumo médio':['Average consumption','Consumo medio'],'Autonomia':['Range','Autonomía'],'Distância':['Distance','Distancia'],'Tempo':['Time','Tiempo']});

// Status indicators reflect only the simulated phone session.
let paired20=false;

const fixed20=$('#fixedVW');
fixed20.addEventListener('click',e=>{if(e.target.closest('button'))go(0)});
function updateBar20(){
 fixed20.hidden=!!native||(view?!glass.querySelector('.barSpace'):![1,2,3,6,8,14,15,16].includes(engine.page()));
 if(fixed20.hidden)return;
 const key=[feed32?.outside,!!feed32,engine.stat(2),prefs8.lang,playing,callActive,paired20].join('/');
 if(fixed20.dataset.key!==key){
  fixed20.dataset.key=key;
  const slot=(name,visible)=>'<i data-indicator="'+name+'" style="visibility:'+(visible?'visible':'hidden')+'">'+icon(name)+'</i>';
  fixed20.innerHTML='<button aria-label="Menu" data-do="menu">'+icon('car')+(feed32?'Jetta':t(names[engine.stat(2)]))+'</button><time></time>'+
   '<div class="signals20">'+slot('note',playing)+slot('receiver',callActive)+slot('bluetooth17',paired20)+slot('signal20',paired20)+slot('cell20',paired20)+'</div><span>'+(feed32?(feed32.outside==null?'—':fmt(feed32.outside)+' °C'):'21,0 °C')+'</span>';
 }
 const stamp=fixed20.querySelector('time'),value=time();
 if(stamp.textContent!==value)stamp.textContent=value
}
function setup20(){
 const rows=[setupMenu[1],['units34','Unidades','speed'],setupMenu[4],['phone','Bluetooth','bluetooth17'],setupMenu[0],setupMenu[2],
  setupMenu[5],setupMenu[3],setupMenu[8],setupMenu[7],create,['standby32','Desligar tela','power'],['about','Informações do sistema','gear']];
 if(developer31)rows.push(['developer','Desenvolvedor','gear']);
 const values={lang:languageNames[prefs8.lang],phone:t(paired20?'Conectado':'Desconectado'),'go:14':prefs8.profileName};
 return topMenu12()+title('Ajustes do sistema','menu',btn('setupNext','','next','','Mais funções'))+'<div class="stack setup20">'+rows.map(([id,label,art])=>
  btn(id,'<b>'+t(label)+'</b><span data-user>'+esc(values[id]||'')+'</span>'+icon('next'),art)).join('')+
  '</div>'+bar([home,['extra','Mais funções','plus'],['about','Sistema','gear']])
}
Object.assign(dict,{
 'Ajustes do sistema':['System settings','Ajustes del sistema'],'Informações do sistema':['System information','Información del sistema'],
 'Conectar':['Connect','Conectar'],'Desconectar':['Disconnect','Desconectar'],'Conectado':['Connected','Conectado'],
 'Telefone conectado':['Phone connected','Teléfono conectado'],'Pare!':['Stop!','¡Pare!'],
 'Ativar som':['Unmute','Activar sonido'],'Silenciar':['Mute','Silenciar'],'Obstáculo próximo':['Obstacle nearby','Obstáculo cercano']
});

let gaugeStart20;
glass.addEventListener('pointerdown',e=>{
 const face=e.target.closest('.selectGauge');
 gaugeStart20=null;
 if(!face||!e.isPrimary)return;
 face.setPointerCapture(e.pointerId);
 gaugeStart20={face,y:e.clientY,x:e.clientX,id:e.pointerId}
});
glass.addEventListener('pointercancel',()=>gaugeStart20=null);
glass.addEventListener('pointerup',e=>{
 const start=gaugeStart20;gaugeStart20=null;
 if(!start||e.pointerId!==start.id)return;
 const dy=e.clientY-start.y;
 if(Math.abs(dy)<22||Math.abs(dy)<Math.abs(e.clientX-start.x))return;
 action((dy<0?'upDial:':'downDial:')+start.face.dataset.do.split(':')[1])
});

// Keep the rail fixed. Only the two pages move, with no per-frame rasterization.
const reduce20=()=>matchMedia('(prefers-reduced-motion: reduce)').matches;
let outgoing20=null,swipe20=0,progress20=0;
function clearSlide20(){
 if(outgoing20){if(outgoing20.dataset.restore)draw(true);outgoing20.remove()}
 outgoing20=null;swipe20=progress20=0;
 for(const el of [canvas,overlay]){
  el.getAnimations().filter(a=>a.id==='paging20').forEach(a=>a.cancel());
  el.style.translate=''
 }
}
function capture20(){
 clearSlide20();
 if(reduce20())return;
 const snap=outgoing20=document.createElement('canvas');
 snap.width=canvas.width;snap.height=canvas.height;
 snap.style.cssText='position:absolute;inset:0;pointer-events:none';
 const pen=snap.getContext('2d');
 pen.drawImage(canvas,0,0);pen.drawImage(overlay,0,0);
 screenBox.insertBefore(snap,$('#rail'))
}
function move20(dir,fraction){
 progress20=fraction;
 outgoing20.style.translate=(-dir*fraction*100)+'% 0';
 canvas.style.translate=overlay.style.translate=(dir*(1-fraction)*100)+'% 0'
}
function settle20(dir,start=0,commit=true){
 const snap=outgoing20;
 swipe20=0;
 move20(dir,start);
 const duration=commit?Math.max(170,445*(1-start)):220;
 const end=commit?1:0;
 const steps=[snap,canvas,overlay].map(el=>el.animate([{translate:el.style.translate},
  {translate:(dir*((el===snap?0:1)-end)*100)+'% 0'}],
  {id:'paging20',duration,easing:'cubic-bezier(.23,.66,.29,1)',fill:'forwards'}));
 if(!commit){engine.change(dir===1?0:9);snap.dataset.restore='1'}
 steps[0].onfinish=()=>{
  if(outgoing20!==snap)return;
  clearSlide20()
 }
}

function fitSetup25(){
 for(const el of glass.querySelectorAll('.setup20 b,.setup20 [data-user]')){
  let size=parseFloat(getComputedStyle(el).fontSize);
  while(el.scrollWidth>el.clientWidth+1&&size>14)el.style.fontSize=--size+'px'
 }
}

// PNGs from the 5532 export. The first seven selections stay in the native renderer.
const editions25=[
 ['GTD','@@START_GTD@@'],['e-Golf','@@START_E_Golf@@'],['BlueMotion','@@START_Blue_Motion@@'],
 ['Dynaudio','@@START_Dynaudio@@'],['BeatsAudio','@@START_Beats_Audio@@'],
 ['Family','@@START_Family@@'],['TwinDrive','@@START_Twin_Drive@@']
].map(([name,png])=>{
 const im=new Image();
 im.src='data:image/png;base64,'+png;
 return [name,im]
});
function choose25(step){
 const count=7+editions25.length;
 const pos=prefs8.edition25?6+prefs8.edition25:engine.stat(5);
 const target=(pos+count+step)%count;
 prefs8.edition25=target>=7?target-6:0;
 if(target<7)for(let i=0;i<7&&engine.stat(5)!==target;i++)engine.press(723,215);
 draw(true);save8()
}
function paintStart25(page){
 const c=inkCtx,n=prefs8.edition25,edition=editions25[n-1];
 c.save();c.setTransform(3,0,0,3,0,0);
 if(page===17&&edition)c.drawImage(edition[1],0,0,800,480);
 if(page===14){
  const label=(str,x,y,w,size)=>{
   c.fillStyle='#0e0f13';c.fillRect(x,y,w,57);c.font=size+'px VWStudio';c.fillStyle='#fafafa';
   c.textAlign='center';c.textBaseline='middle';c.fillText(str,x+w/2,y+29,w-6)
  };
  label((n?7+n:1+engine.stat(5))+' / '+(7+editions25.length),547,188,130,27);
  if(edition){
   label(edition[0],436,115,348,27);
   c.drawImage(edition[1],23,122,408,244)
  }
 }
 c.restore()
}

// Lab controls are intentionally session-only, separate from saved preferences.
let developer31=false,versionTaps31=0;
const homeResize31=new ResizeObserver(()=>{if(view==='overview'&&$('.mapTile'))sync10()});
function developerPanel31(){
 const entries=[['go:8','Velocidade e carga','sim'],['parkVW','ParkPilot','parkingVW'],['health','Componentes','car'],['phone','Telefone','receiver'],['roads','Trânsito','mode'],['hz','Meta de '+prefs8.hz+' fps','sport']];
 return topBar()+title('Desenvolvedor','setup')+optionsGrid(entries)+bar([home,['setup','Ajustes','gear'],['endLab31','Encerrar testes','power']])
}
function developerAction31(a){
 if(a==='version31'){
  if(view==='about'&&++versionTaps31>=7){
   developer31=true;$('#editBar').hidden=false;show('developer')
  }
  return true
 }
 if(!developer31&&['developer','sector','demo','pair20','call','hz','toggleBlock','clearVW'].includes(a))return true;
 if(a==='developer'){show('developer');return true}
 if(a==='endLab31'){
  if(callActive)mediaAction('call');
  paired20=false;sensors.fill(0);route10.block=route10.detour=false;
  notices12.clear();notices12.add(5);attention12=5;
  engine.change(8);engine.press(555,335);engine.change(0);
  developer31=false;$('#editBar').hidden=true;show('setup');return true
 }
 return false
}
Object.assign(dict,{'Desenvolvedor':['Developer','Desarrollador'],'Prévia offline':['Offline preview','Vista previa local'],'Encerrar testes':['End tests','Finalizar pruebas'],'Velocidade e carga':['Speed and load','Velocidad y carga']});

// The host supplies a complete read-only sample, never raw vehicle frames.
let gaugeSlot32=null,sleeping32=false,clockTimer32,resume32=false,feed32=null;
const inputs32=['oilC','boostBar','powerKW','coolantC','rpm','g','speedKmh','loadPct','litersHour','torqueNm'];
function values32(){return inputs32.map(k=>feed32[k])}
function receive32(sample={}){
 const valid=(k,min,max)=>Number.isFinite(sample?.[k])&&sample[k]>=min&&sample[k]<=max?sample[k]:null;
 feed32={};
 const ranges=[[-50,250],[0,8],[0,1000],[-50,180],[0,15000],[0,10],[0,400],[0,100],[0,500],[0,5000]];
 inputs32.forEach((k,i)=>feed32[k]=valid(k,...ranges[i]));
 feed32.outside=valid('outsideC',-70,80);
 feed32.trips=[0,1,2].map(i=>['km','minutes','kmL','meanKmh'].map(k=>valid(k+i,0,1e7)));
 feed32.range=valid('rangeKm',0,5000);
 const zones=sample?.zones;
 feed32.park=Array.isArray(zones)&&zones.length===8&&zones28.every((z,i)=>Number.isInteger(zones[i])&&zones[i]>=0&&zones[i]<=placement28[z][2].length);
 sensors.fill(0);
 if(feed32.park)sensors.splice(0,8,...zones);
 if(!supported32.includes(view))show('gli');
 if(view==='parkVW')renderView();
 updateGauges();updateJourney();updateBar20();
}
let stale32;
window.visteonSample=sample=>{
 if(!engine||booting)return false;
 clearTimeout(stale32);receive32(sample);
 stale32=setTimeout(()=>receive32(),2500);return true
};
const oem33=/* OEM_INSTRUMENTS */{};
const png33=id=>'data:image/png;base64,'+oem33[id];
const faces33=[1751,1750,1709];
let reading33=false;
function clock32(){
 const now=new Date(),minutes=now.getMinutes(),seconds=now.getSeconds();
 const face=$('#standby32');
 const ticks={hour:(now.getHours()%12)*5+Math.floor(minutes/12),minute:minutes,second:seconds};
 for(const hand of Object.keys(ticks)){
  const img=face.querySelector('.'+hand);
  const frame=hand+'_'+String(ticks[hand]).padStart(2,'0');
  if(img.dataset.frame!==frame){img.src=png33(frame);img.dataset.frame=frame}
 }
 face.setAttribute('aria-label',time()+' · Ligar tela');
 clockTimer32=setTimeout(clock32,1000-now.getMilliseconds());
}
function power32(){
 if(!engine||booting)return;
 const face=$('#standby32');
 sleeping32=!sleeping32;face.hidden=!sleeping32;
 if(!sleeping32){
  clearTimeout(clockTimer32);last=performance.now();
  if(resume32)audio.play().catch(()=>{});
  return
 }
 resume32=!audio.paused;audio.pause();
 face.innerHTML='<img class="light33" alt="" src="'+png33('spotlight')+'"><img class="shade33" alt="" src="'+png33('shadow')+'"><span><img alt="" src="'+png33('face')+'"><img class="hour" alt=""><img class="minute" alt=""><img class="second" alt=""></span>';
 clock32();face.focus({preventScroll:true})
}
$('#power32').onclick=$('#standby32').onclick=power32;
document.addEventListener('keydown',e=>{
 if(e.target.tagName==='INPUT')return;
 const toggle=e.key.toLowerCase()==='p'&&!e.ctrlKey&&!e.metaKey&&!e.altKey;
 if(sleeping32||toggle){
  e.stopImmediatePropagation();e.preventDefault();
  if(!e.repeat&&(toggle||['Enter','Escape',' '].includes(e.key)))power32()
 }
},true);

const supported32=["gli","journeyVW","parkVW","units34"];
