Object.assign(pict,{
 note:'M9 18V6l12-3v12M9 18a3 2 0 1 1-6 0 3 2 0 1 1 6 0M21 15a3 2 0 1 1-6 0 3 2 0 1 1 6 0M9 9l12-3',
 play:'M7 4l12 8-12 8z',pause:'M8 5v14M16 5v14',skip:'M5 5l11 7-11 7zM19 5v14',prior:'M19 5L8 12l11 7zM5 5v14',
 receiver:'M4 2h4l2 6-3 2q1 4 7 7l2-3 6 2v4c-1 4-9 1-14-4S0 3 4 2z', repeat:'M3 12V9a3 3 0 0 1 3-3h14l-3-3M20 6l-3 3M21 12v3a3 3 0 0 1-3 3H4l3 3M4 18l3-3', shuffle:'M2 6h4C11 6 13 18 18 18h4l-3-3M22 18l-3 3M2 18h4q2 0 4-3M14 9q2-3 4-3h4l-3-3M22 6l-3 3'
});
let tracks=[],song=0,repeatOne=false,shuffle=false,phoneTime=0,wasPlaying=false,loadSerial=0;
const mmss=v=>Number.isFinite(v)&&v>=0?Math.floor(v/60)+':'+String(Math.floor(v%60)).padStart(2,'0'):'–:––';
function durationUpdate(){
 const cur=$('#spent'),end=$('#duration');
 if(cur)cur.textContent=mmss(audio.currentTime);
 if(end)end.textContent=mmss(audio.duration);
 if($('#seek')&&audio.duration)$('#seek').value=1000*audio.currentTime/audio.duration;
}
function microphoneTime(){
 const now=$('#callTime');
 if(now)now.textContent=mmss(Math.floor((Date.now()-phoneTime)/1000))
}
function mediaLayout(){
 const name=track?'<span data-user>'+esc(track.replace(/\.[^.]+$/,''))+'</span>':t('Selecione um arquivo de áudio');
 const secondary=track?String(song+1)+' / '+tracks.length:t('Abrir áudio');
 const current=audio.duration?audio.currentTime/audio.duration*1000:0;
 return topBar()+'<div class="media10"><div><div class="source10">'+t('Áudio local')+'</div><div class="track10">'+name+'</div>'+btn(track?'queue':'music',secondary,'list','metal')+'</div>'+btn('play','',playing?'pause':'note','square10',playing?'Pausar':'Reproduzir')+'</div><div class="time10">'+btn('repeat','','repeat',repeatOne?'on':'metal','Repetir faixa')+btn('shuffle','','shuffle',shuffle?'on':'metal','Aleatório')+'<span id="spent">'+mmss(audio.currentTime)+'</span><input type="range" aria-label="Faixa" id="seek" max="1000" value="'+current+'"><span id="duration">'+mmss(audio.duration)+'</span></div>'+bar([home,['music','Fonte','radio'],['queue','Seleção','list'],['previous','Anterior','prior'],['play',playing?'Pausar':'Reproduzir',playing?'pause':'play'],['future','Próxima','skip'],['sound','Som','sim']])
}
function mediaQueue(){
 const rows=tracks.map((e,i)=>btn('selectTrack:'+i,'<span data-user>'+esc(e.name)+'</span>',i===song?'check':'')).join('');
 return topBar()+title('Seleção','media',btn('music','Abrir áudio','plus'))+'<div class="stack">'+(rows||btn('music','Selecione um arquivo de áudio','list'))+'</div>'+bar([home,['media','Mídia','note'],['sound','Som','sim']])
}
function phoneLayout(){
 return topBar()+'<div class="media10 phone10"><div><div class="source10">'+t('Telefone')+' · '+t('Simulação')+'</div><div class="track10">'+(callActive?t('Chamada simulada')+' <span id="callTime">'+mmss((Date.now()-phoneTime)/1000)+'</span>':t('Nenhum telefone conectado'))+'</div>'+btn('call',callActive?'Encerrar':'Simular chamada','receiver','metal')+'</div>'+btn('call','','receiver','square10 '+(callActive?'hang':''),callActive?'Encerrar':'Simular chamada')+'</div>'+bar([home,['media','Mídia','note'],['app','App-Connect','list'],['setup','Ajustes','edit']])
}
function nextTrack(delta,auto=false){
 if(!tracks.length){$('#music').click();return}
 const n=tracks.length;
 const step=shuffle&&n>1&&delta>0?1+Math.floor(Math.random()*(n-1)):delta;
 return loadTrack(auto&&repeatOne?song:(song+n+step)%n)
}
async function loadTrack(index){
 if(!tracks[index])return;
 const old=audioURL;
 audio.pause();song=index;audioURL=URL.createObjectURL(tracks[song]);track=tracks[song].name;
 audio.src=audioURL;playing=false;
 if(old)URL.revokeObjectURL(old);
 if(!callActive)await playTrack();
 else if(view==='media')renderView()
}
$('#music').onchange=event=>{
 const files=Array.from(event.target.files||[]);event.target.value='';
 if(!files.length)return;
 tracks=files;show('media');loadTrack(0)
};
async function playTrack(){
 if(!audioURL){$('#music').click();return}
 if(callActive){show('phone');return}
 const token=++loadSerial;
 try{
  if(audio.paused){activateAudio();await context8.resume();if(token!==loadSerial)return;await audio.play()}else audio.pause();
 }catch(err){
   if(token!==loadSerial)return;
   notice(err.name==='NotAllowedError'?'Toque em Reproduzir.':'Formato de áudio indisponível.')
 }
 if(token===loadSerial){playing=!audio.paused;if(view==='media')renderView()}
}
audio.addEventListener('ended',()=>{playing=false;nextTrack(1,true)});
audio.addEventListener('timeupdate',durationUpdate);
audio.addEventListener('loadedmetadata',durationUpdate);
audio.addEventListener('pause',()=>{if(audio.paused&&playing){playing=false;if(view==='media')renderView()}});
function mediaAction(a,k){
 if(a==='queue')show('queue');
 else if(a==='selectTrack'){show('media');loadTrack(Number(k))}
 else if(a==='previous'||a==='future')nextTrack(a==='future'?1:-1);
 else if(a==='repeat'){repeatOne=!repeatOne;if(repeatOne)shuffle=false;renderView()}
 else if(a==='shuffle'){shuffle=!shuffle;if(shuffle)repeatOne=false;renderView()}
 else if(a==='call'){
  callActive=!callActive;
  if(callActive){phoneTime=Date.now();wasPlaying=!audio.paused;loadSerial++;audio.pause();playing=false}
  else if(wasPlaying&&audioURL&&audio.paused){playTrack()}
  renderView()
 }
 else return false;
 return true
}
