// Vehicle menus for the local MIB2 preview. No hardware or GPS inputs.
const vehiclePages=[
 ['offroadVW','Offroad'],['journeyVW','Dados da viagem'],['eco','Treino Think Blue.'],
 ['stateVW','Estado do veículo'],['gli','Monitor de desempenho'],['parkVW','ParkPilot']
];
const vehicleViews=[...vehiclePages.map(x=>x[0]),'health','service'];
let selectionOpen=false, compassOpen=false, headingVW=147, journeyPage=0;
const sensors=[0,0,1,1,2,1];
const instruments=[0,1,2];
glass.style.setProperty('--views','url(data:image/png;base64,__VIEWS__)');
Object.assign(pict,{
 selectVW:'M2 8H18V19H2ZM6 5H22V16M5 14H15M6 14L8 11H12L14 14M6 15V16M14 15V16',
 compassVW:'M22 12A10 10 0 1 1 2 12A10 10 0 1 1 22 12ZM16 6L10 10L8 18L14 14Z',
 parkingVW:'M4 20V4H9A5 5 0 0 1 9 14H4M16 8Q20 12 16 16M19 5Q25 12 19 19',
 windVW:'M5 18L2 7Q12 2 22 7L19 18Q12 16 5 18ZM9 14V8M7 10L9 8L11 10M15 14V8M13 10L15 8L17 10',
 feetVW:'M19 4L15 12H9L5 21M2 6L9 13M3 13H9V7',
 frontVW:'M17 3A3 3 0 1 1 16.9 3M17 10L14 16H9L6 22M2 9H12M8 5L12 9L8 13'
});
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
  vehiclePages.map(([id,name])=>btn(id,name,'',view===id?'currentVW':'')).join('')+'</div>';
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
 const km=engine.tripDistance(),liters=engine.tripFuel(),speed=engine.stat(0);
 const average=liters>0?km/liters:0;
 const range=Math.max(0,Math.floor((18-liters)*average/5)*5);
 const minutes=Math.floor(engine.tripSeconds()/60);
 const duration=m=>Math.floor(m/60)+':'+String(m%60).padStart(2,'0')+' h';
 const mean=m=>Math.round(m*3600/Math.max(1,engine.tripSeconds()))+' km/h';
 const fields=[
  [fmt(km,1)+' km',duration(minutes),'Ø '+fmt(average)+' km/l',fmt(engine.flow())+' l/h'],
  [fmt(km+128,1)+' km',duration(minutes+145),'Ø '+fmt((km+128)/(liters+10))+' km/l',fmt(engine.flow())+' l/h'],
  [fmt(km,1)+' km',duration(minutes),'Ø '+mean(km),'Ø '+fmt(average)+' km/l']
 ];
 return [...fields[journeyPage],speed+' km/h',range+' km'];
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
  '<div class="roadVW">'+(jettaFrames16.length?btn('replayCar','<span class="sideVW"></span>','','tripCar','Jetta 3D'):'<div class="tripCar"><span class="sideVW"></span></div>')+'</div></div>'+
  '<div class="tripRows">'+summary+'</div></div>'+carBar([['go:2','Mais dados','list']]);
}
function ecoVW(){
 const v=engine.stat(0),l=engine.stat(1),score=Math.max(0,Math.round(100-l*.68-Math.max(0,v-90)*.45));
 const ring=(value,unit)=>'<div class="ecoRing"><small>Desde a partida</small>'+value+'<small>'+unit+'</small></div>';
 return topMenu12()+'<div class="gaugeTitle">Treino Think Blue.</div><div class="ecoVW">'+
 ring(score+'<sub>/100</sub>','Blue Score')+'<div class="efficiencyVW" style="--score:'+score+'%"><i></i></div>'+
 ring(fmt(v/engine.flow()),'Ø km/l')+'</div>'+carBar([['go:8','Simular dados','sim']]);
}
function offroadVW(){
 const readings=[['wheel','0°'],['compassVW',Math.round(headingVW)+'°'],['oil',Math.round(measures12()[0])+' °C'],['thermo',Math.round(measures12()[3])+' °C'],['sport',engine.stat(0)+' km/h']];
 return topMenu12()+'<div class="gaugeTitle">Informações Offroad</div><div class="offroadVW">'+instruments.map((k,i)=>{
  const [art,value]=readings[k];
  return '<div>'+btn('prevVW:'+i,'','back','arrowVW','Anterior')+btn('nextVW:'+i,'<span>'+value+icon(art)+'</span>','','instrumentVW','Avançar')+btn('nextVW:'+i,'','next','arrowVW','Avançar')+'</div>';
 }).join('')+'</div>'+carBar();
}
function parkVW(){
 // Positions follow the outline of the bumpers. Each path is a separate hit target.
 const minutes=Math.floor(engine.tripSeconds()/60);
 const duration=m=>Math.floor(m/60)+':'+String(m%60).padStart(2,'0')+' h';
 const mean=m=>Math.round(m*3600/Math.max(1,engine.tripSeconds()))+' km/h';
 const fields=[
  ['M5 40L71 4L158 45Q143 64 139 96L15 67Z','M153 46Q139 67 134 93'],
  ['M15 67L139 96Q135 125 139 154L15 183Q-5 125 15 67Z','M133 98Q129 125 133 152'],
  ['M15 183L139 154Q143 186 158 205L71 246L5 210Z','M134 157Q139 183 153 204']
 ];
 const bank=offset=>'<svg class="bankVW" viewBox="0 0 168 250">'+fields.map(([area,arc],i)=>{
  const index=offset+i,level=sensors[index];
  const label=t(offset?'Traseira':'Frente')+' '+(i+1)+' · '+t(['Livre','Próximo','Muito perto'][level]);
  return '<g role="button" tabindex="0" aria-label="'+label+'" data-do="sector:'+index+'"><path d="'+area+'"/><path class="segment level'+level+'" d="'+arc+'"/></g>';
 }).join('')+'</svg>';
 return topMenu12()+'<div class="gaugeTitle">ParkPilot</div><div class="parkingVW">'+bank(0)+
  '<span class="roofVW"></span>'+bank(3)+'</div><div class="parkHint">Toque em um setor para simular a distância</div>'+
  carBar([['clearVW','Limpar','reset']]);
}
glass.addEventListener('keydown',e=>{
 const sector=e.target.closest('.bankVW g');
 if(!sector||!['Enter',' '].includes(e.key))return;
 e.preventDefault();
 action(sector.dataset.do);
 glass.querySelector('[data-do="'+sector.dataset.do+'"]').focus();
});
function compassPanel(){
 if(!compassOpen)return '';
 return '<div class="compassVW">'+btn('compassVW','<span>Bússola</span> ×','','','Fechar')+
 '<div class="dialVW"><div class="roseVW">'+(prefs8.lang===1?['N','E','S','W']:['N','E','S','O']).map((n,i)=>'<b style="transform:rotate('+90*i+'deg) translateY(-99px) rotate(calc(var(--bearing) - '+90*i+'deg))">'+n+'</b>').join('')+
 '</div></div><span class="rearVW"></span></div>';
}
Object.assign(render12,{stateVW,journeyVW,parkVW,offroadVW,eco:ecoVW});
Object.assign(sheetHints,{stateVW:'Simulação local',journeyVW:'Consumo e distância simulados',parkVW:'Percurso simulado',offroadVW:'Simulação local',eco:'Simulação local'});
function vehicleAction(a,key){
 if(a==='carMenu'){selectionOpen=!selectionOpen;renderView();return true}
 if(vehicleViews.includes(a)){show(a);return true}
 if(a==='compassVW'){compassOpen=!compassOpen}
 else if(a==='journeyPrev'||a==='journeyNext')journeyPage=(journeyPage+(a==='journeyPrev'?2:1))%3;
 else if(a==='sector')sensors[key]=(sensors[key]+1)%3;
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
 points10.map(([x,y],i)=>i===r.stop?'<g transform="translate('+x+' '+y+')"><path d="M0 0V-34" stroke="#fff" stroke-width="3"/><path d="M1 -34H24V-17H1Z" fill="#fff" stroke="#111"/><path d="M1 -34h11v8H1ZM12 -26h12v9H12Z" fill="#141414"/></g>':'<circle cx="'+x+'" cy="'+y+'" r="4" stroke="#fff" fill="#3984c3"/>').join('')+
 '<g id="self10"><circle r="21" fill="#3094fc33" stroke="#90c7ff" stroke-width="1"/><path d="M-16 -14L22 0L-16 14L-9 0Z" fill="#fcfcff" stroke="#12151d" stroke-width="3"/></g></g></svg>';
}
const homeOptions={map:'Navegação',fm:'Rádio',phone:'Telefone',journeyVW:'Dados da viagem',media:'Mídias',stateVW:'Veículo',gli:'Monitor de desempenho'};
function homeEdit(){
 const rows=prefs8.homeSlots.map((k,i)=>btn('homePick:'+i,'<span>'+['Principal','Superior','Inferior'][(i-Number(sticky[5])+3)%3]+'</span><span>'+t(homeOptions[k])+'   ›</span>')).join('');
 return topBar()+title('Tela Home','go:16')+'<div class="stack">'+rows+'</div>'+bar([home,['go:16','Concluído','check']])
}
function tile15(key){
 const values={
  fm:['radio',mhz(prefs8.freq)+' MHz','FM'],
  phone:['receiver',callActive?'Chamada em curso':'Conectar telefone',callActive?'Simulação':'Bluetooth'],
  media:['note',track||'Selecionar fonte','Mídias'],
  stateVW:['car',attention12<0?'Nenhum registro.':components12[attention12][0],attention12<0?'OK':'Atenção'],
  journeyVW:['journey',fmt(engine.tripDistance())+' km',engine.stat(0)+' km/h'],
  gli:['oil',fmt(measures12()[0],0)+' °C','Óleo']
 };
 if(key==='map')return '<span class="mapTile">'+city15()+'</span><span class="tileBottom"><span>'+t(stops10[route10.stop])+'</span><span id="remaining10"></span></span>';
 const [ic,name,detail]=values[key];
 return '<span class="homeData">'+icon(ic==='journey'?'car':ic)+'<span><span data-user>'+esc(key==='media'&&track?name:t(name))+'</span><small>'+t(detail)+'</small></span></span>';
}

// Optional pre-rendered Blender sequence. The dashboard never starts a 3D renderer.
const jettaFrames16=/* COLAB_FRAMES */[];
let film16,playToken16=0;
async function playJetta16(replay=false){
 const button=glass.querySelector('.tripCar');
 if(!button||!jettaFrames16.length||(!replay&&matchMedia('(prefers-reduced-motion: reduce)').matches))return;
 const token=++playToken16;
 if(!film16)film16=Promise.all(jettaFrames16.map(async bytes=>{
   const im=new Image();im.src='data:image/webp;base64,'+bytes;im.alt='';await im.decode();return im;
 }));
 let frames;
 try{frames=await film16}catch{return}
 if(!button.isConnected||token!==playToken16)return;
 const start=performance.now();
 const step=now=>{
   if(token!==playToken16||!button.isConnected)return;
   const index=Math.floor((now-start)*.03);
   const old=button.querySelector('img');
   if(index>=frames.length){button.classList.remove('playing');old?.remove();return}
   const frame=frames[Math.max(0,index)];
   if(old!==frame){
     if(old)old.replaceWith(frame);else button.append(frame);
     button.classList.add('playing');
   }
   requestAnimationFrame(step)
 };
 requestAnimationFrame(step)
}
Object.assign(dict,{'Velocidade média':['Average speed','Velocidad media'],'Instantâneo':['Instantaneous','Instantáneo'],'Consumo médio':['Average consumption','Consumo medio'],'Autonomia':['Range','Autonomía'],'Distância':['Distance','Distancia'],'Tempo':['Time','Tiempo']});
