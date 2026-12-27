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
 return topMenu12()+title(name,'journeyPrev',btn('journeyNext','','next','','Avançar'))+
 '<div class="driveVW"><div class="metricsVW"><div>'+field(0)+field(1)+'</div><div>'+(journeyPage===2?'⇦　'+field(4)+'　⇨':field(4))+'</div><div>'+field(2)+field(3)+'</div></div>'+
 '<div class="roadVW"><span class="sideVW"></span>'+field(5)+icon('fuel')+'</div></div>'+carBar([['go:2','Mais dados','list']]);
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
