// Local demonstration. No live location, traffic service or navigation guidance.
const stops10=['Casa','Trabalho','Estacionamento','Posto de combustível','Centro'];
const points10=[[165,118],[706,70],[557,225],[378,51],[704,269]];
const route10={stop:1,km:0,run:false,zoom:1,block:true,detour:false};
const via10=['map','roads','places','online','plan'];
function coords10(){
 const r=route10,[x,y]=points10[r.stop];
 return [[79,287],[226,287],...(r.block&&r.detour?[[226,234],[378,234],[378,170]]:[[226,170]]),[x,170],[x,y]]
}
function distance10(){return [2.8,5.9,4.2,3.4,6.4][route10.stop]+(route10.block&&route10.detour?.6:0)}
function travel10(){
 const len=distance10(), km=Math.max(0,len-route10.km);
 const speed=engine.stat(0),delay=route10.block&&!route10.detour&&km?4:0;
 return [fmt(km)+' km',km?(speed?Math.ceil(60*km/speed)+delay+' min':'— min'):t('Percurso concluído')]
}
function routePanel10(){
 const r=route10,dst=stops10[r.stop];
 const [km,min]=travel10(),route=coords10(),line=route.map(v=>v.join(',')).join(' ');
 let streets='';for(const x of [36,79,165,226,304,378,464,557,625,706,776])streets+='M'+x+' 0V352';
 for(const y of [24,51,70,118,170,203,234,269,287,336])streets+='M0 '+y+'H800';
 const base='<path d="M-15 350L241 -20H307L51 350Z" fill="#394452"/><path d="M481 0H688L587 134H477Z" fill="#2e4c40"/><path d="M550 352L650 216L810 152" stroke="#274762" stroke-width="42"/><path d="'+streets+'" stroke="#171d25" stroke-width="9"/><path d="'+streets+'" stroke="#475363" stroke-width="5"/><path d="M-5 152L800 308M0 170H800M378 0V352" stroke="#77808b" stroke-width="9"/>';
 const points=points10.map(([x,y],i)=>'<circle cx="'+x+'" cy="'+y+'" r="'+(r.stop===i?10:5)+'" stroke="white" fill="'+(r.stop===i?'#de593d':'#46617c')+'" stroke-width="2"/>').join('');
 return topBar()+'<div class="tripMap"><svg viewBox="0 0 800 351"><g id="gMap">'+base+(r.block?'<path d="M226 170H378" stroke="#e87b34" stroke-width="15" stroke-dasharray="7 9"/>':'')+'<polyline points="'+line+'" stroke="#0f203e" stroke-width="15"/><polyline id="road10" points="'+line+'" stroke="#37a3f7" stroke-width="9"/>'+points+'<g id="self10"><circle r="16" stroke="#27426d" fill="white" stroke-width="3"/><path d="M-8 -8L12 0L-8 8L-4 0Z" fill="#1675d1"/></g></g></svg><div class="text"><b>'+t(dst)+'</b><br><span id="remaining10">'+km+' · '+min+'</span></div><div class="mapKey">'+btn('zoomIn','+','','metal','Ampliar mapa')+btn('zoomOut','−','','metal','Reduzir mapa')+'</div><div class="inset">Demonstração sem GPS</div></div>'+bar([home,['places','Destinos','list'],['navGo',r.run?'Pausar':r.km>=distance10()?'Recomeçar':r.km?'Continuar':'Iniciar rota','next',r.run?'on':''],['roads','Trânsito','car'],['plan','Rota','mode']])
}
function sync10(){
 const p=$('#road10');if(!p)return;
 const r=route10,l=p.getTotalLength(),d=l*Math.min(1,r.km/distance10()),pos=p.getPointAtLength(d);
 const a=p.getPointAtLength(Math.max(0,d-.4)),b=p.getPointAtLength(Math.min(l,d+.4));
 $('#self10').setAttribute('transform','translate('+pos.x+' '+pos.y+') rotate('+(Math.atan2(b.y-a.y,b.x-a.x)*180/Math.PI)+')');
 $('#gMap').setAttribute('transform','translate('+Math.max(800-800*r.zoom,Math.min(0,380-pos.x*r.zoom))+' '+Math.max(351-351*r.zoom,Math.min(0,194-pos.y*r.zoom))+') scale('+r.zoom+')');
 $('#remaining10').textContent=travel10().join(' · ')
}
function move10(seconds){
 const r=route10;if(!r.run||engine.stat(4))return;
 r.km=Math.min(distance10(),r.km+engine.stat(0)*seconds/3600);
 if(r.km>=distance10()){r.run=false;if(view==='map')renderView()}
 if(view==='map')sync10()
}
function tripView10(){
 const r=route10,s=topBar(),map=['map','Mapa','mode'],traffic=['roads','Trânsito','car'],stops=['places','Destinos','list'];
 const row=(k,n,v)=>btn(k,t(n)+'<span>'+t(v)+' ›</span>');
 if(view==='map')return routePanel10();
 if(view==='online')return s+title('Car-Net')+'<div class="sub" style="margin-top:15px">Serviços de demonstração</div><div class="stack">'+row('roads','Trânsito',r.block?'Obras na via':'Trajeto livre')+row('poi:2','Estacionamento','P')+row('poi:3','Posto de combustível','Combustível')+'</div>'+bar([home,map,stops,traffic]);
 if(view==='places')return s+title('Destinos','map')+'<div class="stack">'+stops10.map((n,i)=>row('poi:'+i,n,fmt([2.8,5.9,4.2,3.4,6.4][i])+' km')).join('')+'</div>'+bar([home,map,traffic]);
 if(view==='roads')return s+title('Trânsito simulado','map')+'<div class="stack">'+row('toggleBlock',r.block?'Obras na via':'Trajeto livre','Alterar cenário')+(r.block?row('reroute',r.detour?'Desvio ativo':'Atraso',r.detour?'Ignorar':'Desviar'):'')+row('map','Ver rota',travel10().join(' · '))+'</div>'+bar([home,map,stops,['plan','Rota','mode']]);
 if(view==='plan')return s+title('Ajustes da rota','map')+'<div class="stack">'+row('places',stops10[r.stop],travel10().join(' · '))+row('go:8','Velocidade simulada',engine.stat(0)+' km/h')+row('resetTrip','Recomeçar','0,0 km')+'</div>'+bar([home,map,stops,traffic])
}
function tripAction10(a,key){
 const r=route10;
 if(via10.includes(a)){show(a);return true}
 if(a==='poi'){r.stop=Number(key);r.km=0;r.run=false;show('map');return true}
 if(a==='resetTrip'){r.km=0;r.run=false;show('map');return true}
 if(a==='toggleBlock'){r.block=!r.block;r.detour=false}
 else if(a==='reroute')r.detour=!r.detour;
 else if(a==='navGo'){if(r.km>=distance10())r.km=0;r.run=!r.run;if(r.run&&engine.stat(4))notice('Pausa')}
 else if(a==='zoomIn'||a==='zoomOut'){r.zoom=Math.min(2.5,Math.max(1,r.zoom+(a==='zoomIn'?.5:-.5)));sync10();return true}
 else return false;
 r.km=Math.min(distance10(),r.km);renderView();return true
}
