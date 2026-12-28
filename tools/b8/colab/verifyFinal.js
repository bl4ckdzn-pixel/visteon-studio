async function verify(){
 function test(x,v){if(!x)throw new Error(v)}
 function page(p){test(engine.page()===p&&view==='', 'page '+p+' actual '+engine.page()+' '+view)}
 function tap(x,y){let r=screenBox.getBoundingClientRect();press({clientX:r.left+(x+.5)*r.width/800,clientY:r.top+(y+.5)*r.height/480})}
 function click(k){const b=glass.querySelector('[data-do="'+k+'"]')||(k==='menu'&&fixed20.querySelector('button'));test(b,'missing '+k+' in '+view);if(b instanceof SVGElement)b.dispatchEvent(new MouseEvent('click',{bubbles:true}));else b.click()}
 function layout(label){let bar=glass.querySelector('.bar')?.getBoundingClientRect();
 for(const n of glass.querySelectorAll('input,button')){
   if(bar&&!n.closest('.bar,.stack')&&n.getBoundingClientRect().bottom>bar.top+1)bad.push(label+' overlap '+n.dataset.do);
 }
 for(const n of glass.querySelectorAll('button'))if(n.scrollHeight>n.clientHeight+4||n.scrollWidth>n.clientWidth+4)bad.push(label+' '+n.dataset.do+' '+n.scrollWidth+'/'+n.clientWidth)}
 const bad=[];go(0);page(0);
 test(!developer31,'developer defaults to off');
 go(8);test(view==='setup'&&!glass.querySelector('[data-do="go:8"]'),'no simulator shortcut');
 click('about');for(let i=0;i<6;i++)click('version31');
 test(!developer31,'hidden until seventh tap');click('version31');
 test(developer31&&view==='developer','developer session');go(0);
 const pause=ms=>new Promise(r=>setTimeout(r,ms));
 async function untilBar(el,h) {
    const end=performance.now()+idleDelay+2800;
    while(heightOf(el)!==h&&performance.now()<end)await pause(50);
    await pause(340)
 }
 const heightOf=e=>Math.round(e.getBoundingClientRect().height*480/screenBox.getBoundingClientRect().height);
 test(canvas.width===2400 && canvas.height===1440 && overlay.width===canvas.width && overlay.height===canvas.height,'density');
 for(const p of [0,1,2,3,4,5,6,8,9,10,11,12,13,14,15,16,17]){
   go(p);const bounds=canvas.getBoundingClientRect();
   test(Math.abs(bounds.width*3/5-bounds.height)<1 && Math.abs((view?glass:overlay).getBoundingClientRect().width-bounds.width)<1,'native scale '+p)
 }
 go(2);const rail=$('#rail');
 test(heightOf(rail)===87,'full bar');
 await pause(idleDelay);await untilBar(rail,52);
 test(Math.abs(canvas.getBoundingClientRect().height-screenBox.getBoundingClientRect().height)<1,'no stretch');test(heightOf(rail)===52,'auto compact '+heightOf(rail));
 canvas.dispatchEvent(new MouseEvent('pointermove',{bubbles:true}));
 await untilBar(rail,87);test(heightOf(rail)===87,'mouse wake');
 restRail();await untilBar(rail,52);
 const r=screenBox.getBoundingClientRect();
 canvas.dispatchEvent(new MouseEvent('click',{bubbles:true,clientX:r.left+r.width*.7,clientY:r.top+r.height*.94}));
 test(view==="gli","gli footer");test(!document.body.classList.contains('at-rest'),'one click from compact');
 go(0);restRail();await untilBar(rail,44);
 test(heightOf(rail)===44,'home compact');
 for(const v of ['fm','ac','setup','media','phone','map','gli','app','sound','overview','health','service']){
    show(v);const g=glass.getBoundingClientRect(),box=screenBox.getBoundingClientRect();
    test(Math.abs(g.width-box.width)<.9&&Math.abs(g.height-box.height)<.9,'HTML scale '+v);
    const line=glass.querySelector('.bar');test(line&&heightOf(line)===87,'expanded '+v);
    restRail();await untilBar(line,52);test(heightOf(line)===52,'compact '+v);
    if(v==='gli'){test($('.step12:last-child').getBoundingClientRect().bottom<=line.getBoundingClientRect().top+1,'lower arrows');test($('.gface').clientWidth===$('.gface').clientHeight,'circle')}test(Math.abs($('.face12').getBoundingClientRect().bottom-line.getBoundingClientRect().top)<1.3,'fill '+v);click('menu');page(0)
 }
 go(0);wakeRail();await pause(290);

 test(prefs8.lang===0,'boot language');
 test(engine.inkLength()>=16&&overlay.width===2400&&!overlay.hidden,'HD menu');
 test(document.fonts.check('26px VWStudio'),'font');
 test(cutout.complete&&cutout.naturalWidth>=900,'car');
 test(new Set(glyphs).size===20,'glyphs');
 tap(481,146);test(view==='online','net');
 click('poi:2');test(view==='map'&&route10.stop===2,'dest');
 click('navGo');move10(19);test(route10.km>0,'nav time');
 click('zoomIn');test(route10.zoom===1.5,'zoom');
 click('roads');click('reroute');test(route10.detour,'detour');click('toggleBlock');test(!route10.block&&!route10.detour,'traffic');
 click('places');click('poi:1');click('navGo');move10(5000);test(!route10.run&&route10.km===distance10(),'arrival');click('plan');click('resetTrip');click('menu');
 tap(546,302);test(view==='map','mapMenu');click('menu');tap(683,325);test(view==='roads','trafficMenu');click('menu');
 
 tap(295,310);test(view==='stateVW'&&$('.frontVW'),'vehicle');
 click('carMenu');test($('.selectorVW').children.length===6,'selection');
 click('journeyVW');
 const profile=$('.sideVW').getBoundingClientRect();
 test(profile.width/screenBox.getBoundingClientRect().width>.47,'large trip profile');
 test(profile.top>$('.metricsVW').getBoundingClientRect().bottom-8&&profile.right<$('[data-reading="5"]').getBoundingClientRect().left,'profile clearance');
 test(glass.querySelectorAll('.tripRows>div').length===5,'trip rows');click('journeyNext');click('journeyNext');test(journeyPage===2&&$('.sideVW'),'school');
 click('journeyNext');test(journeyPage===0,'trip wrap');
 click('carMenu');click('parkVW');click('sector:0');test(sensors[0]===1&&$('.roofVW'),'parking');
 for(let j=0;j<6;j++)click('sector:0');test(sensors[0]===0,'reset sector');
 click('carMenu');click('offroadVW');click('nextVW:1');test(instruments[1]===2,'instrument');click('prevVW:1');
 click('carMenu');click('eco');test($('.ecoRing'),'think blue');
 click('menu');tap(546,302);click('compassVW');test($('.rearVW')&&$('.roseVW'),'compass');click('compassVW');
 go(1);click('openHealth');test(view==='health','vehicle detail');click('part:0');
 test($('.axles12')&&$('.zone12')&&$('.read12').textContent.includes('EA888'),'chassis and engine');
 click('closeUp');test(closeUp12&&$('.ghost12').style.transform.includes('scale'),'zoom engine');
 click('demo');test(closeUp12&&$('.ghost12').dataset.state==='attention','change zoomed');click('demo');
 click('closeUp');test(!closeUp12&&$('.ghost12').style.transform==='none','full car');
 click('closeUp');click('part:1');test(!closeUp12,'reset zoom');
 
 for(let k=0;k<6;k++){click('part:'+k);test(selected12===k&&$('.zone12')&&$('.zone12').querySelectorAll('canvas[data-cell]').length===(k===2||k===3?4:1),'component '+k);
 if(regions[k]){
   const [x,y,w,h]=regions[k],body=$('.car12').getBoundingClientRect(),layer=$('.zone12 canvas').getBoundingClientRect();
   test(Math.abs(layer.left-body.left-body.width*x/1815)<1&&Math.abs(layer.top-body.top-body.height*y/866)<1,'part registration '+k);
   test(Math.abs(layer.width-body.width*w/1815)<1&&Math.abs(layer.height-body.height*h/866)<1,'part size '+k);
 }
 const stamp=$('.zone12').outerHTML;
 const material=()=>{const a=$('.zone12 canvas').getContext('2d').getImageData(0,0,512,512).data;
 let r=0,g=0,pixels=0;
 for(let p=0;p<a.length;p+=32)if(a[p+3]>192){r+=a[p];g+=a[p+1];pixels++}
 test(pixels>8000,'coverage '+k);return r>g?'attention':'ok'};
 test(material()===$('.ghost12').dataset.state,'material '+k);
 click('demo');test(material()===$('.ghost12').dataset.state,'status color '+k);test($('.zone12').outerHTML!==stamp&&$('.ghost12').dataset.state===(k===5?'ok':'attention'),'alert '+k);click('demo');test($('.zone12').outerHTML===stamp,'restore '+k)}
 click('demo');test(attention12===-1,'toggle');click('demo');
 click('part:1');click('demo');test(notices12.size===2&&notices12.has(1)&&notices12.has(5),'independent warnings');click('part:0');test($('.ghost12').dataset.state==='ok','green engine');click('part:1');click('demo');click('service');click('inspect:1');test(selected12===1,'gearbox');
 click('go:4');page(4);
 for(let i=0;i<5;i++){tap(94+147*i,158);test(engine.stat(2)===i,'mode '+i)}
 tap(614,321);page(5);tap(160,127);tap(67,421);page(0);
 tap(740,453);page(9);tap(101,320);page(13);
 test(engine.menuTone()===-1,'default theme');tap(440,32);test(engine.choosingTone(),'theme picker');
 for(let i=0;i<24;i++){tap(52+63*(i%12),280+61*Math.floor(i/12));test(engine.menuTone()===i&&restore(JSON.stringify(prefs8)).menuTone===i,'tone '+i)}
 tap(50,435);page(0);go(13);tap(440,32);tap(150,105);test(engine.menuTone()===-1,'reset theme');tap(50,435);go(13);
 for(const [i,k] of [4,1,3,8,2,5,9,0,6,7].entries()){tap(108+63*i,347);test(engine.stat(3)===k,'hue '+i)}
 tap(610,176);test(sticky[2]==='4','brightness');let a0=getComputedStyle(document.documentElement).getPropertyValue('--hue');
 tap(751,178);test(sticky[2]==='9'&&a0!==getComputedStyle(document.documentElement).getPropertyValue('--hue'),'display intensity');
 tap(603,24);test(sticky[1]==='1'&&!view,'display auto');
 tap(685,242);test(sticky[1]==='0','display manual');tap(482,244);
 go(4);for(const [i,k] of [0,9,4,1,7].entries()){tap(90+147*i,150);test(engine.stat(3)===k,'automatic '+i)}
 go(14);for(let i=0;i<14;i++){tap(723,215);const index=(i+7)%14;test((prefs8.edition25?6+prefs8.edition25:engine.stat(5))===index,'opening '+index);tap(615,312);page(17);tap(250,280);page(14)}
 go(14);tap(592,349);test(view==='profileName','profile editor');$('#profileInput').value='João';click('saveProfile');page(14);
 test(engine.stat(5)===6&&prefs8.profileName==='João','custom name');tap(615,304);page(17);tap(250,280);
 go(16);click('homeEdit');click('homePick:2');test(new Set(prefs8.homeSlots).size===3&&prefs8.homeSlots[2]==='journeyVW','home custom');
 prefs8.homeSlots=fresh().homeSlots;save8();
 go(16);test(view==='overview'&&glass.querySelectorAll('.slot12').length===3,'overview');
 const priorFreq=prefs8.freq;click('nextFM');test(view==='overview'&&prefs8.freq!==priorFreq,'home tuning');click('prevFM');prefs8.freq=priorFreq;save8();
 const prevLayout=sticky[5];click('arrange');test(sticky[5]!==prevLayout,'switch home');click('arrange');click('arrange');test(sticky[5]===prevLayout,'cycle home');click('menu');page(0);
 test(!$('#addPage')&&!$('#langs')&&!targets.includes('ac')&&!targets.includes(14),'home clean');
 show('app');click('guide:1');test(view==='guide'&&glass.textContent.includes('iPhone'),'carplay help');click('app');click('appSet');click('guide:2');test(view==='guide','guide');click('menu');
 for(const [x,y,v] of [[111,150,'fm'],[292,150,'media'],[707,140,'app'],[89,310,'phone']]){tap(x,y);test(view===v,'native '+v);go(0)}
 go(9);tap(701,321);click('sound');test(view==='sound','sound');click('raise:2');test(prefs8.eq[2]===1,'mid');click('lower:1');test(prefs8.eq[1]===-1,'bass');
 const fader=$('[data-channel="3"]');fader.value=7;fader.dispatchEvent(new Event('input',{bubbles:true}));test(prefs8.eq[3]===7,'treble');
 click('balance');adjustChannel(4,-4);adjustChannel(NaN,8);test(prefs8.eq[4]===-4&&prefs8.fader===8,'pan');click('center');test(prefs8.eq[4]===0&&prefs8.fader===0,'center');
 click('sound');click('defaultEQ');test(prefs8.eq[3]===0,'reset');click('menu');
 show('setup');click('new');test(view==='editor','editor');$('#pageName').value='Jetta TSI';$('#pageName').dispatchEvent(new Event('input',{bubbles:true}));
 for(const k of ['boost','oil','fm','ac'])click('pick:'+k);click('savePage');test(view==='custom'&&prefs8.pages[0].title==='Jetta TSI','save');
 click('new');click('pick:car');click('savePage');click('prior');click('edit');click('pick:fm');click('pick:power');click('savePage');click('next');click('edit');click('remove');click('delete');
 test(prefs8.pages.length===1&&prefs8.pages[0].items[3]==='power','edit-delete');click('page:0');click('widget:ac');click('heat:0');test(prefs8.temp[1]===21.5,'sync');click('cold:1');test(!prefs8.sync,'zones');
 test(glass.querySelectorAll('.streams g').length===4&&!glass.querySelector('.light'),'front vents');
 test(glass.querySelector('[data-zone="0"] stop').getAttribute('stop-color')!==glass.querySelector('[data-zone="1"] stop').getAttribute('stop-color'),'zones temperature');
 test(new Set(Array.from({length:21},(_,i)=>airColor(16.5+i/2))).size===21,'temperature colors');
 click('air');test(glass.querySelectorAll('.streams g').length===2,'feet');
 test($('.cabin').clientWidth>495&&$('.cabin').clientHeight>=255,'cabin size '+$('.cabin').clientWidth+' x '+$('.cabin').clientHeight);
 click('air');test(glass.querySelectorAll('.streams g').length===6,'glass');
 for(let i=0;i<24;i++){click('cold:0');click('heat:1')}
 test(prefs8.temp.join()==='16.5,26.5'&&$('.seat strong').textContent==='LOW'&&glass.querySelectorAll('.seat strong')[1].textContent==='HIGH','hvac limits');
 click('heat:0');click('cold:1');test(prefs8.temp.join()==='17,26'&&temperature(17)==='17,0°'&&temperature(26)==='26,0°','endpoint numbers');
 const restored=restore('{"sync":false,"temp":[16,30]}');test(restored.temp.join()==='16.5,26.5','migration');
 click('sync');click('cold:0');test(prefs8.temp[1]===16.5,'left sync');
 click('heat:1');test(!prefs8.sync&&prefs8.temp[1]===17,'dual');click('faster');click('rec');click('toggle');test(!prefs8.fan&&!glass.querySelector('.streams'),'off hvac');click('toggle');click('menu');
 tap(96,144);click('manual');click('nextFM');click('yesFM');click('bank:2');click('storeFM');click('station:14');test(prefs8.stations[14]===948,'preset');
 test(restore(JSON.stringify(prefs8)).pages[0].title==='Jetta TSI','reload');click('listFM');click('freq:921');test(prefs8.freq===921,'list');
 for(const lang of [2,1,0]){
   language(lang);test(engine.language(-1)===lang,'language');
   for(const v of ['stateVW','journeyVW','offroadVW','parkVW','health','service','overview','gli','appSet','guide','balance','volume','queue','map','roads','online','places','plan','about','ac','fm','prefs','setup','extra','pages','custom','sound','comfort','media','phone','app','eco','lang','new']){show(v);layout(v+lang)}
 }
 show('fm');click('manual');layout('tuner');click('yesFM');click('listFM');layout('stations');show('custom');click('edit');click('remove');layout('delete');click('cancelRemove');
 show('media');click('repeat');test(repeatOne&&!shuffle,'repeat');click('shuffle');test(!repeatOne&&shuffle,'shuffle');click('queue');test(view==='queue','queue');click('media');
 show('phone');click('call');test(callActive&&$('#callTime'),'call');click('call');test(!callActive,'endcall');
 const wav=new Uint8Array(8044),dv=new DataView(wav.buffer);
 for(const [i,w] of [[0,'RIFF'],[8,'WAVEfmt '],[36,'data']])for(let j=0;j<w.length;j++)wav[i+j]=w.charCodeAt(j);
 for(const [i,z] of [[4,8036],[16,16],[24,8000],[28,8000],[40,8000]])dv.setUint32(i,z,true);
 for(const [i,z] of [[20,1],[22,1],[32,1],[34,8]])dv.setUint16(i,z,true);wav.fill(128,44);
 const file=new File([wav],'Jetta Test.wav',{type:'audio/wav'});
 const done=new Promise((resolve,reject)=>{audio.addEventListener('loadedmetadata',resolve,{once:true});audio.addEventListener('error',()=>reject(Error('WAV decode')),{once:true});setTimeout(()=>reject(Error('WAV timeout')),8000)});
 tracks=[file,file];audio.muted=true;show('media');await loadTrack(0);await done;test(track==='Jetta Test.wav'&&audio.duration>.9,'metadata');audio.pause();playing=false;
 click('future');test(song===1,'next song');audio.pause();loadSerial++;tracks=[];audio.removeAttribute('src');audio.load();URL.revokeObjectURL(audioURL);audioURL='';track='';playing=false;audio.muted=false;
 go(8);tap(709,145);tap(710,223);test(engine.stat(0)===75&&engine.stat(1)===45,'data');
 tap(557,439);test(view==='gli','performance');test([...glass.querySelectorAll('.dialRead strong')].every(e=>!/^0[0-9]/.test(e.textContent)),'leading zero');test(glass.querySelectorAll('.gauge').length===3&&$('.dialRead strong').textContent!=='—','readings');
 for(let i=0;i<3;i++){const k=prefs8.dials[i];click('upDial:'+i);test(prefs8.dials[i]!==k,'next gauge');click('downDial:'+i);test(prefs8.dials[i]===k,'previous gauge')}
 click('go:15');page(15);tap(409,126);test(engine.stat(6)===1,'chrono');engine.update(3.5);tap(510,210);tap(409,126);test(engine.stat(6)===0,'pause');
 go(2);await new Promise(r=>setTimeout(r,450));resetMeter();const start=performance.now(),frames=renderCount;
 await new Promise(r=>setTimeout(r,3200));const speed=(renderCount-frames)*1000/(performance.now()-start);
 test(!bad.length&&!window.studioErrors.length,JSON.stringify([bad,window.studioErrors]));return 'PASS '+JSON.stringify({visible:document.visibilityState,fps:speed.toFixed(2),rendered:renderCount-frames,meter:rate.textContent,bad:bad.slice(0,16),errors:window.studioErrors})
}
