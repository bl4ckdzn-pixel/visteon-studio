const dict=__DICT__;
const languageNames=['Português (Brasil)','English','Español'];
function t(label){
 const lang=prefs8.lang;
 if(!lang)return label;
 const phrase=dict[label];
 if(phrase)return phrase[lang-1];
 return label.replace(/^Meta de /,lang===1?'Target ':'Objetivo ').replace(/^Painel /,lang===1?'Panel ':'Panel ').replace(/ itens$/,' '+(lang===1?'items':'elementos')).replace(/^Excluir “/,lang===1?'Delete “':'Eliminar “').replace(/^(Auto|Manual|\d+ · )(.+)$/,(s,p,k)=>p+(dict[k]?.[lang-1]||k))
}
function translate(el){
 if(!prefs8.lang)return;
 const w=document.createTreeWalker(el,NodeFilter.SHOW_TEXT);
 let n;while(n=w.nextNode()){
   if(n.parentElement.closest('[data-user]'))continue;
   let v=n.nodeValue,txt=v.trim();
   if(txt)n.nodeValue=v.replace(txt,t(txt))
 }
 for(const elem of el.querySelectorAll('[placeholder],[aria-label]'))for(const a of ['placeholder','aria-label'])if(elem.hasAttribute(a))elem.setAttribute(a,t(elem.getAttribute(a)));
}
function language(which){
 prefs8.lang=which;engine.language(which);document.documentElement.lang=['pt-BR','en','es'][which];
 $('#langs').value=String(which);$('#addPage').textContent=t('＋ Adicionar página');$('#customize').textContent=t('Personalizar');$('#exit').textContent=t('Sair');$('#mode').textContent=t('Simulação local');
 document.querySelectorAll('nav button').forEach((b,i)=>b.lastChild.textContent=t(labels[i]));
 if(view)renderView();else draw(true);save8()
}
function languageMenu(){return topBar()+title('Idioma','prefs')+'<div class="stack">'+languageNames.map((n,i)=>btn('language:'+i,n,i===prefs8.lang?'check':'',i===prefs8.lang?'on':'')).join('')+'</div>'+bar([home,['prefs','Personalizar','edit']])}
const audio=new Audio();
let audioURL='',track='',context8,knobs=[],callActive=false,playing=false;
function activateAudio(){
 if(context8)return;
 context8=new AudioContext();const src=context8.createMediaElementSource(audio);let node=src;
 for(const freq of [95,950,8800]){
  const f=context8.createBiquadFilter();f.frequency.value=freq;f.type=freq===95?'lowshelf':freq===950?'peaking':'highshelf';f.Q.value=.86;node.connect(f);node=f;knobs.push(f)
 }
 const pan=context8.createStereoPanner();node.connect(pan);pan.connect(context8.destination);knobs.push(pan);setSound()
}
function setSound(){
 audio.volume=prefs8.eq[0]/100;
 if(knobs.length!==4)return;
 for(let i=0;i<3;i++)knobs[i].gain.value=prefs8.eq[i+1];knobs[3].pan.value=prefs8.eq[4]/10
}
$('#music').onchange=async event=>{
 const f=event.target.files[0];if(!f)return;
 if(audioURL)URL.revokeObjectURL(audioURL);
 audioURL=URL.createObjectURL(f);audio.src=audioURL;track=f.name;event.target.value='';await playTrack()
};
async function playTrack(){
 if(!audioURL){$('#music').click();return}
 try{activateAudio();await context8.resume();if(audio.paused)await audio.play();else audio.pause();playing=!audio.paused}
 catch{notice(t('Formato de áudio indisponível.'))}
 if(view==='media')renderView()
}
audio.addEventListener('ended',()=>{playing=false;if(view==='media')renderView()});
audio.addEventListener('timeupdate',()=>{if($('#seek')&&isFinite(audio.duration))$('#seek').value=1000*audio.currentTime/audio.duration});
const setupMenu=[['lang','Idioma','list'],['go:13','Luz ambiente','tint'],['go:14','Inicialização','power'],['sound','Som','sim'],['go:6','Ajustes do veículo','car'],['prefs','Personalizar','edit'],['media','Mídia','radio'],['extra','Mais funções','plus'],['about','Sistema','home']];
const extraMenu=[['eco','Think Blue.','fuel'],['comfort','Conforto','clima'],['go:15','Cronômetro','flag'],['go:16','Tela Home','home'],['go:2','Viagem','fuel'],['go:3','Sport','sport'],['ac','Clima','clima'],['pages','Páginas','list'],['setup','Ajustes','sim']];
function optionsGrid(list){return '<div class="grid">'+list.map(a=>btn(...a,'metal')).join('')+'</div>'}
function panel(msg,details='',action=''){return '<div style="text-align:center;margin:54px 15px 24px;font-size:29px">'+msg+'</div><div class="sub">'+details+'</div><div class="line">'+action+'</div>'}
function layers(){
 const p=prefs8;let s=topBar();
 if(view==='lang')return languageMenu();
 if(view==='setup'||view==='extra')return s+title(view==='setup'?'Configuração':'Mais funções')+optionsGrid(view==='setup'?setupMenu:extraMenu)+bar([home,toFM,toClima,['prefs','Personalizar','edit']]);
 if(view==='media')return s+title('Mídia')+panel(track?'<span data-user style="display:block;white-space:nowrap;overflow:hidden;text-overflow:ellipsis">'+esc(track)+'</span>':'Selecione um arquivo de áudio','Áudio local',btn('music','Abrir áudio','list','metal')+btn('play',playing?'Pausar':'Reproduzir','radio','metal'))+'<div class="line"><input type="range" style="width:680px;accent-color:var(--hue)" aria-label="Faixa" id="seek" max="1000" value="'+(audio.duration?audio.currentTime/audio.duration*1000:0)+'"></div>'+bar([home,toFM,['sound','Som','sim'],['setup','Ajustes','edit']]);
 if(view==='sound')return s+title('Equalizador')+'<div style="padding:8px 28px">'+['Volume','Graves','Médios','Agudos','Balanço'].map((n,i)=>'<label class="eq">'+t(n)+'<input type="range" aria-label="'+t(n)+'" data-channel="'+i+'" min="'+(i?-10:0)+'" max="'+(i?10:100)+'" value="'+p.eq[i]+'"><output>'+p.eq[i]+'</output></label>').join('')+'</div>'+bar([home,['media','Mídia','radio'],['defaultEQ','Reiniciar','reset'],['setup','Ajustes','edit']]);
 if(view==='phone')return s+title('Telefone')+panel(callActive?'Chamada simulada':'Nenhum telefone conectado','Simulação',btn('call',callActive?'Encerrar':'Simular chamada','power','metal'))+bar([home,['media','Mídia','radio'],['app','App-Connect','list']]);
 if(view==='app')return s+title('App-Connect')+panel('Nenhum aparelho conectado','A projeção do telefone exige uma conexão real.')+bar([home,toFM,['media','Mídia','radio']]);
 if(view==='about')return s+title('Sistema','setup')+panel('Visteon 6RF035187C · HW 557','MIB2 Studio · 800 × 480 · BR10',btn('lang','Idioma','list','metal'))+bar([home,['setup','Ajustes','sim']]);
 if(view==='eco'){
    const v=engine.stat(0),l=engine.stat(1),score=Math.max(0,Math.round(100-l*.68-Math.max(0,v-90)*.45));
    return s+title('Think Blue. Trainer.','extra')+'<div class="line" style="margin:31px auto;gap:68px"><div class="eco" style="--score:'+score+'%"><b>'+score+'<small>/100</small></b></div><div style="font-size:30px"><div>'+v+' km/h</div><div style="margin:12px 0 0">'+fmt(v/(.8+v*(.045+l*.0008*engine.factor())))+' km/l</div><div class="caption" style="margin-top:18px">Índice simulado</div></div></div>'+bar([home,['go:8','Simular','sim'],['go:2','Viagem','fuel'],['extra','Mais funções','list']])
 }
 if(view==='comfort')return s+title('Consumidores de conforto','extra')+'<div class="stack">'+[['ac','Climatronic',p.fan&&p.ac?'Ligado':'Desligado'],['ac','Ventilação',p.fan+' / 7'],['go:13','Iluminação ambiente',engine.stat(8)?'Desligada':(Number(sticky[2])+1)*10+'%']].map(a=>btn(a[0],t(a[1])+'<span>'+t(a[2])+' ›</span>')).join('')+'</div>'+bar([home,toClima,['go:13','Cores','tint'],['extra','Mais funções','list']]);
 return ''
}
function routeExtra(a,key){
 if(['setup','extra','lang','media','sound','phone','app','eco','comfort','about'].includes(a)){show(a);return true}
 if(a==='language'){language(+key);show('setup');return true}
 if(a==='music'){$('#music').click();return true}
 if(a==='play'){playTrack();return true}
 if(a==='call'){callActive=!callActive;renderView();return true}
 if(a==='defaultEQ'){prefs8.eq=fresh().eq;setSound();finish('sound');return true}
 return false
}
glass.addEventListener('input',e=>{
 const b=e.target;
 if(b.hasAttribute('data-channel')){prefs8.eq[Number(b.dataset.channel)]=Number(b.value);b.nextElementSibling.textContent=b.value;save8();setSound()}
 if(b.id==='seek'&&isFinite(audio.duration))audio.currentTime=+b.value/1000*audio.duration
});
function drawCabin(){
 const old=$('.cabin .light');if(old)old.remove();
 if(!$('.cabin')||engine.stat(8))return;
 $('.cabin').insertAdjacentHTML('beforeend','<svg viewBox="0 0 580 280" class="light" style="opacity:'+(Number(sticky[2])+1)/10+'"><path d="M4 177L46 164L98 161M338 151L459 151L529 154L579 173"/></svg>')
}
$('#langs').onchange=e=>language(+e.target.value);
