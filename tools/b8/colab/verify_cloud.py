"""Run as a Python script in Colab with Playwright and /content/preview.html."""
from pathlib import Path
from playwright.async_api import async_playwright
import asyncio,zipfile
async def check():
 async with async_playwright() as api:
  browser=await api.chromium.launch(args=['--no-sandbox','--disable-dev-shm-usage'])
  page=await browser.new_page(viewport={'width':1050,'height':840})
  errors=[]
  page.on('pageerror',lambda e:(print(str(e)[:200]),errors.append(str(e))))
  await page.goto('file:///content/preview.html')
  await page.wait_for_function("typeof engine !== 'undefined' && !!engine && !booting && $('#cover').hidden",timeout=18000)
  ev=page.evaluate
  with zipfile.ZipFile('/content/sc20.zip','w') as out:
   async def shot(name):
    await asyncio.sleep(.5)
    out.writestr(name+'.jpg',await page.locator('section').screenshot(type='jpeg',quality=87))
   await ev("show('about');for(let i=0;i<7;i++)action('version31')")
   await ev("show('phone');action('pair20')")
   measured=await ev("""()=>{const slots=()=>[fixed20,...fixed20.querySelectorAll('button,svg,time,span')].map(x=>{let r=x.getBoundingClientRect();return [r.x,r.y,r.width,r.height].map(Math.round).join()}).join('|');
   let expected=slots(),bad=[],count=0;
   for(let p of ['journeyVW','stateVW','health','parkVW','gli','phone','app','sound','fm','media','setup','overview','offroadVW','eco','ac','map','service','lang',0,9,4,5,6,8,13,14,15]){
    go(p);count++;if([0,9,4,5,13,'ac'].includes(p)){if(!fixed20.hidden)bad.push(p);continue}if(slots()!=expected||fixed20.hidden)bad.push(p);
    restRail();if(slots()!=expected)bad.push('compact '+p)
   }return [count,bad]}""")
   print(measured)
   assert not measured[1]
   await ev("go(0)")
   box=await page.locator('section').bounding_box()
   async def drag(x,y,dx,dy):
    def pos(u,v):return [box['x']+u*box['width']/800,box['y']+v*box['height']/480]
    await page.mouse.move(*pos(x,y))
    await page.mouse.down()
    await page.mouse.move(*pos(x+dx,y+dy),steps=6)
    await page.mouse.up()
    await asyncio.sleep(.55)
   for dx,target in [(-45,0),(-290,9),(210,0)]:
    await drag(410,202,dx,0)
    state=await ev('[engine.page(),view,!!outgoing20]')
    print('slide',state)
    assert state==[target,'',False]
   await ev("go(3)")
   await asyncio.sleep(.4)
   for i in range(3):
    d=page.locator('.selectGauge').nth(i)
    before=await ev('[prefs8.dials.slice(),[...glass.querySelectorAll(".needle12")].map(n=>n.getAttribute("transform"))]')
    await d.click(timeout=3000)
    await page.locator('[data-do="readings33"]').click(timeout=3000)
    k=(before[0][i]+1)%10
    while k in before[0]:k=(k+1)%10
    await page.locator(f'[data-do="pickDial:{k}"]').click(timeout=3000)
    await asyncio.sleep(.45)
    after=await ev('[prefs8.dials.slice(),[...glass.querySelectorAll(".needle12")].map(n=>n.getAttribute("transform"))]')
    assert before[0][i]!=after[0][i] and before[1][i]!=after[1][i] and len(set(after[0]))==3
    await drag(139+261*i,237,0,52)
    assert (await ev('prefs8.dials'))==before[0]
   print('DIALS OK')
   await ev("show('parkVW')")
   await asyncio.sleep(.4)
   for i,n in enumerate([6,8,8,6,6,11,11,6]):
    await page.locator('.bankVW button').nth(i).click(timeout=3000)
    assert (await ev('sensors'))[i]==1
    assert await ev("""async ([i,n])=>{
     for(let level=2;level<=n;level++){
      action('sector:'+i);
      const imgs=document.querySelectorAll('.bankVW button')[i].querySelectorAll('img');
      await imgs[1].decode();
      if(imgs.length!==2||!imgs[1].naturalWidth||sensors[i]!==level)return false
     }
     action('sector:'+i);return sensors[i]===0
    }""",[i,n])
   await ev("action('sector:1');action('clearVW')")
   assert await ev("sensors.every(x=>x===0)")
   print('PARK OK')
   await ev("show('about');for(let i=0;i<7;i++)action('version31')")
   await ev("show('phone');action('call')")
   assert await ev("callActive&&getComputedStyle(fixed20.querySelector('[data-indicator=receiver]')).visibility==='visible'")
   await ev("action('pair20')")
   assert await ev("!callActive&&!paired20&&getComputedStyle(fixed20.querySelector('[data-indicator=bluetooth17]')).visibility==='hidden'")
   print('PHONE OK')
   await ev("action('pair20')")
   await page.mouse.move(1,1)
   for v in ['health','journeyVW','setup','parkVW','gli','overview',0,13]:
    await ev('go('+repr(v)+')')
    if v=='parkVW':await ev("sensors.splice(0,8,3,0,4,0,0,11,0,0);renderView()")
    await shot(str(v))
   for lang in [0,1,2]:
    await ev("language("+str(lang)+");prefs8.profileName='WWWWWWWWWWWWWWWWWW';show('setup')")
    for cmd in ["wakeRail()","restRail()"]:
     await ev(cmd)
     await asyncio.sleep(.35)
     problems=await ev("""[...glass.querySelectorAll('.setup20 b,.setup20 [data-user]')].filter(e=>e.scrollWidth>e.clientWidth+1||e.scrollHeight>e.clientHeight+1).map(e=>e.textContent)""")
     assert not problems,problems
   print('SETUP OK')
   await ev("language(0);go(14);engine.personalStart();prefs8.edition25=0;choose25(1);choose25(1)")
   assert await ev('prefs8.edition25===2')
   await page.reload()
   await page.wait_for_function("!!engine&&booting")
   assert await ev('prefs8.edition25===2&&fixed20.hidden')
   print('STARTUP OK')
   await ev("go(14);engine.personalStart();prefs8.edition25=0")
   for i in range(1,8):
    await ev('choose25(1)')
    if i in (1,2,5):await shot('choice'+str(i))
    await ev('go(17)')
    assert await ev("""()=>{const test=document.createElement('canvas');test.width=800;test.height=480;let c=test.getContext('2d');c.drawImage(overlay,0,0,800,480);let a=c.getImageData(0,0,800,480).data;c.drawImage(editions25[prefs8.edition25-1][1],0,0);let b=c.getImageData(0,0,800,480).data;return a.reduce((sum,value,i)=>sum+Math.abs(value-b[i]),0)/a.length<2}""")
    if i in (1,2,5):await shot('boot'+str(i))
    await ev('go(14)')
   print('PNG OK')
   print(errors)
   assert not errors
  await browser.close()

if __name__ == '__main__':
 asyncio.run(check())
