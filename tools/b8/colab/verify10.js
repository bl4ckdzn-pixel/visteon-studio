async function verify(){
 function test(x,v){if(!x)throw new Error(v)}
 function page(p){test(engine.page()===p&&view==='', 'page '+p+' actual '+engine.page()+' '+view)}
 function tap(x,y){let r=canvas.getBoundingClientRect();press({clientX:r.left+(x+.5)*r.width/800,clientY:r.top+(y+.5)*r.height/480})}
 function click(k){const b=glass.querySelector('[data-do="'+k+'"]');test(b,'missing '+k+' in '+view);b.click()}
 function layout(label){for(const n of glass.querySelectorAll('button'))if(n.scrollHeight>n.clientHeight+4||n.scrollWidth>n.clientWidth+4)bad.push(label+' '+n.dataset.do+' '+n.scrollWidth+'/'+n.clientWidth)}
 const bad=[];go(0);page(0);
 tap(295,310);page(1);tap(137,326);page(4);
 for(let i=0;i<5;i++){tap(94+147*i,158);test(engine.stat(2)===i,'mode '+i)}
 tap(614,321);page(5);tap(160,127);tap(67,421);page(0);
 tap(740,453);page(9);tap(101,320);page(13);
 for(const [i,k] of [4,1,3,8,2,5,9,0,6,7].entries()){tap(108+63*i,347);test(engine.stat(3)===k,'hue '+i)}
 tap(610,176);test(sticky[2]==='4','brightness');tap(603,24);click('setLight:2');test(engine.stat(8)===1,'off');
 tap(610,25);click('setLight:1');test(engine.stat(8)===0,'back on');
 go(4);for(const [i,k] of [0,9,4,1,7].entries()){tap(90+147*i,150);test(engine.stat(3)===k,'automatic '+i)}
 go(14);for(let i=0;i<7;i++){tap(723,215);test(engine.stat(5)===i,'opening '+i);tap(615,312);page(17);tap(250,280);page(14)}
 go(16);for(let i=0;i<3;i++)tap(380,372);tap(60,415);page(0);
 for(const [x,y,v] of [[111,150,'fm'],[292,150,'media'],[707,140,'app'],[89,310,'phone']]){tap(x,y);test(view===v,'native '+v);go(0)}
 go(9);tap(701,321);click('sound');test(view==='sound','sound');click('defaultEQ');click('menu');
 $('#addPage').click();test(view==='editor','editor');$('#pageName').value='Jetta TSI';$('#pageName').dispatchEvent(new Event('input',{bubbles:true}));
 for(const k of ['boost','oil','fm','ac'])click('pick:'+k);click('savePage');test(view==='custom'&&prefs8.pages[0].title==='Jetta TSI','save '+view+' '+JSON.stringify(prefs8.pages)+' '+JSON.stringify(studioErrors));
 click('new');click('pick:car');click('savePage');click('prior');click('edit');click('pick:fm');click('pick:power');click('savePage');click('next');click('edit');click('remove');click('delete');
 test(prefs8.pages.length===1&&prefs8.pages[0].items[3]==='power','edit-delete');click('page:0');click('widget:ac');click('heat:0');test(prefs8.temp[1]===21.5,'sync');click('cold:1');test(!prefs8.sync,'zones');
 click('air');click('faster');click('rec');click('toggle');test(!prefs8.fan,'off hvac');click('toggle');click('menu');
 tap(96,144);click('manual');click('nextFM');click('yesFM');click('bank:2');click('storeFM');click('station:14');test(prefs8.stations[14]===948,'preset');
 test(restore(JSON.stringify(prefs8)).pages[0].title==='Jetta TSI','reload');click('listFM');click('freq:921');test(prefs8.freq===921,'list');
 for(const lang of [2,1,0]){
   language(lang);test(engine.language(-1)===lang,'language');
   for(const v of ['ac','fm','prefs','setup','extra','pages','custom','sound','comfort','media','phone','app','eco','lang','new']){show(v);layout(v+lang)}
 }
 go(8);tap(709,145);tap(710,223);test(engine.stat(0)===75&&engine.stat(1)===45,'data');
 tap(557,439);page(3);tap(138,163);tap(752,82);page(15);tap(409,126);test(engine.stat(6)===1,'chrono');engine.update(3.5);tap(510,210);tap(409,126);test(engine.stat(6)===0,'pause');
 go(3);await new Promise(r=>setTimeout(r,450));resetMeter();const start=performance.now(),frames=renderCount;
 await new Promise(r=>setTimeout(r,3200));const speed=(renderCount-frames)*1000/(performance.now()-start);
 return 'PASS '+JSON.stringify({fps:speed.toFixed(2),rendered:renderCount-frames,meter:rate.textContent,bad:bad.slice(0,16),errors:window.studioErrors})
}
