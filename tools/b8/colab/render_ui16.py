from pathlib import Path
import sys
preview,output=sys.argv[1:]
from playwright.async_api import async_playwright
import asyncio,zipfile
async def check():
 async with async_playwright() as api:
  browser=await api.chromium.launch(args=['--no-sandbox','--disable-dev-shm-usage'])
  page=await browser.new_page(viewport={'width':1050,'height':840})
  errors=[]
  page.on('pageerror',lambda e:(print(str(e)[:200]),errors.append(str(e))))
  await page.goto(Path(preview).resolve().as_uri())
  await page.wait_for_function("typeof engine !== 'undefined' && !!engine && !booting && $('#cover').hidden",timeout=18000)
  ev=page.evaluate
  with zipfile.ZipFile(output,'w') as out:
   await page.set_viewport_size({'width':800,'height':480})
   await ev("document.body.classList.add('full');window.dispatchEvent(new Event('resize'));go(0)")
   await page.add_style_tag(content='#exit{display:none!important}*,*::before,*::after{animation:none!important;transition:none!important;scroll-behavior:auto!important}')
   await page.add_style_tag(content='#glass .setup20 button:has(>b:first-child) b{grid-column:2} #glass .needle12{transition:none!important}')
   from PIL import Image
   import io
   async def capture(name,box=None):
    await page.evaluate('()=>new Promise(r=>requestAnimationFrame(()=>r(true)))')
    args={'clip':dict(zip(['x','y','width','height'],box))} if box else {}
    data=await page.screenshot()
    if box:
     x,y,w,h=box
     buf=io.BytesIO()
     Image.open(io.BytesIO(data)).crop((x,y,x+w,y+h)).save(buf,format='PNG')
     data=buf.getvalue()
    out.writestr(name+'.png',data)
   # Rasterize controls at their final location, so glyph antialiasing and gradients match.
   await ev("show('stateVW')")
   await capture('stateVW')
   await ev("action('carMenu')")
   await capture('vehicleList')
   await ev("notices12.clear();attention12=-1;show('stateVW')")
   await capture('stateClear')
   await ev("notices12.add(5);attention12=5;show('gli')")
   for i in range(3):
    await ev("action('chooseDial:"+str(i)+"')")
    await capture('faceTitle'+str(i))
    await ev("action('readings33')")
    await capture('readTitle'+str(i))
    await ev("action('cancelDial')")
   for i in range(3):
    await ev("prefs8.dialFace[0]="+str(i)+";action('chooseDial:0')")
    await capture('skin'+str(i))
    await ev("action('cancelDial')")
   await ev("action('chooseDial:0');action('readings33')")
   for i in range(10):
    await ev("prefs8.dials[0]="+str(i)+";renderView()")
    await capture('metric'+str(i))
   await ev("prefs8.dials[0]=0;prefs8.unitMask=7;renderView()")
   await capture('metricAlt')
   await ev("prefs8.unitMask=0;action('cancelDial');show('setup')")
   for k in range(6):
    await ev("""j=>{
      for(const el of document.querySelectorAll('.clockSample'))el.remove();
      for(let i=0;i<10;i++){
        const row=fixed20.cloneNode(true);
        row.classList.add('clockSample');row.style.cssText='position:fixed;left:0;top:'+42*i+'px;z-index:99999;transform:none';
        let n=String(j*10+i).padStart(2,'0');
        row.querySelector('time').textContent=n+':'+n;
        row.querySelector('button').lastChild.textContent=names[i%5];
        document.body.appendChild(row);
      }
    }""",k)
    await capture('clock'+str(k))
   await ev("document.querySelectorAll('.clockSample').forEach(e=>e.remove())")
   for name in ['setup','media','sound','balance','volume','queue','phone','extra','prefs','units34','about','lang','app','appSet','pages','guide']:
    await ev("show('"+name+"')")
    await page.wait_for_timeout(90)
    await capture(name)
    if name=='setup':
     for i in [1,2]:
      await ev("document.querySelector('.setup20').scrollTop="+str(i*289))
      await capture('setup'+str(i))
    if name=='media':
     for key in ['repeat','shuffle']:
      await ev("action('"+key+"')")
      await capture(key,[20,320,130,56])
    if name=='guide':
     for i in range(4):
      await ev("guide="+str(i)+";show('guide')")
      await capture('guide'+str(i),[0,42,800,351])
    if name=='units34':
     await ev("prefs8.unitMask=7;renderView()")
     await capture('imperial',[400,110,390,275])
     await ev("prefs8.unitMask=0")
   for name in ['sound','balance','volume']:
    print(name,flush=True)
    await ev("show('"+name+"')")
    for i in range(101 if name=='volume' else 21):
     v=i if name=='volume' else i-10
     await ev("prefs8.eq=["+','.join([str(v) if name=='volume' else '65']+[str(v)]*4)+"];prefs8.fader="+str(v)+";renderView()")
     await capture(name+str(i),{'sound':[12,114,776,269],'balance':[404,165,305,165],'volume':[100,224,600,108]}[name])
   await ev("prefs8.eq=[65,0,0,0,0];prefs8.fader=0;show('balance');document.querySelector('.cursor12').style.visibility='hidden'")
   await capture('pad',[104,114,248,261])
   await ev("document.querySelector('.cursor12').style.visibility='visible';document.querySelector('.pad12').style.cssText='--x:50%;--y:50%;background:transparent;border-color:transparent';document.querySelector('.chair12').style.visibility='hidden'")
   await page.add_style_tag(content='body,section,#glass,.face12,.balance12,.pad12{background:transparent!important}.pad12:after{display:none!important}')
   out.writestr('cursor.png',await page.screenshot(omit_background=True,clip=dict(x=190,y=206,width=76,height=76)))
   print(errors)
   assert not errors
  await browser.close()
asyncio.run(check())
