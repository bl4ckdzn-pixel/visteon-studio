async function verify(){
 const test=(expr,label)=>{if(!expr)throw Error(label)}
 const checkPage=n=>test(engine.page()===n,'expected '+n+' actual '+engine.page());
 function tap(x,y){const r=canvas.getBoundingClientRect();press({clientX:r.left+x/800*r.width,clientY:r.top+y/480*r.height})}
 checkPage(17);tap(400,240);checkPage(0);
 tap(298,295);checkPage(1);tap(134,324);checkPage(4);
 for(let i=0;i<5;i++){tap(99+147*i,160);test(engine.stat(2)==i,'profile '+i)}
 tap(610,320);checkPage(5);tap(220,152);tap(61,430);checkPage(0);
 tap(743,450);checkPage(9);tap(110,325);checkPage(13);
 for(let i=0;i<10;i++){tap(50+77*i,336);test(engine.stat(3)==i,'hue '+i)}
 tap(48,62);checkPage(9);tap(303,314);checkPage(14);
 for(let i=0;i<7;i++){tap(723,215);test(engine.stat(5)==i,'opening '+i);tap(615,312);checkPage(17);tap(250,280);checkPage(14)}
 go(16);tap(410,370);tap(63,420);checkPage(0);
 for(const [x,y,id] of [[111,150,24],[292,150,25],[707,140,27],[89,310,26]]){tap(x,y);test(native===id,'native '+id);go(0)}
 go(9);tap(695,307);test(native===29,'setup');tap(342,89);test(native===28,'sound');tap(333,242);test(native===32,'eq');go(0);
 go(8);tap(709,153);test(engine.stat(0)==75,'speed');tap(700,220);test(engine.stat(1)==45,'load');
 tap(557,439);checkPage(3);tap(138,163);tap(752,82);checkPage(15);tap(409,126);test(engine.stat(6)==1,'laptimer');engine.update(3.5);tap(461,210);tap(409,126);test(!engine.stat(6),'pause');
 go(3);return 'MIB2_OK'
}
