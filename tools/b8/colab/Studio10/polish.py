from pathlib import Path
exec(Path('build-template.py').read_text())
def rep(a,b):
 global s
 assert s.count(a)==1,a
 s=s.replace(a,b)
rep('<div id="glass"','<time id="clock" hidden></time><div id="glass"')
rep("ctx.putImageData(frame,0,0);if(force)", """ctx.putImageData(frame,0,0);
  if(force){$('#clock').hidden=![1,2,3,6,8,14,15,16].includes(p);$('#clock').textContent=time()}
  if(force)""")
rep("const clock=glass.querySelector('time');if(clock)clock.textContent=time();","const clock=glass.querySelector('time')||$('#clock');clock.textContent=time();")
rep(" if(prev===0&&x<200", """ if(prev===0&&x>=400&&x<600&&y>=32&&y<227)return show('online');
 if(prev===0&&x>=400&&y>=227&&y<420)return show(x>=600?'roads':'map');
 if(prev===0&&x<200""")
rep(' if(view===\'lang\')return languageMenu();',""" if(via10.includes(view))return tripView10();
 if(view==='lang')return languageMenu();""")
rep("function routeExtra(a,key){","function routeExtra(a,key){\n if(tripAction10(a,key))return true;")
rep("if(view==='ac')drawCabin();","if(view==='ac')drawCabin();if(view==='map')sync10();")
rep("engine.update(dt);","engine.update(dt);move10(dt);")
rep("start().catch",Path("map10.js").read_text()+"\nstart().catch")
rep("if(view==='ac'){markup", """if(via10.includes(view))hint='Mapa de demonstração';
 if(view==='ac'){markup""")
rep("p===5&&i===3||p===15&&i===2||p===17&&i===5", "p===5&&targets[i]===4||p===15&&targets[i]===3||p===17&&targets[i]===14")
rep("if(view)renderView();else draw(true);save8()", """$('#rate').title=t('Taxa de ciclos da interface');
 $('nav').ariaLabel=t('Atalhos do simulador');canvas.ariaLabel=t('Tela de toque MIB2');$('#langs').ariaLabel=t('Idioma');
 if(view)renderView();else draw(true);save8()""")
rep("const phrase=dict[label];","""if(label.startsWith('Frequência salva na posição '))return t('Frequência salva na posição')+' '+label.split(' ').pop();
 if(label.startsWith('Grupo '))return (lang===1?'Bank ':'Grupo ')+label.split(' ').pop();
 const phrase=dict[label];""")
rep("esc(q.title)+'<span>'","'<span data-user>'+esc(q.title)+'</span><span>'")
rep("if(!view)prev=engine.page();", """$('#clock').hidden=true;
 if(!view)prev=engine.page();""")
rep("if(view==='custom'){markup=custom();", "if(view==='custom'){markup=custom();")
rep("translate(glass);","if(view==='custom')glass.querySelector('.nameSlot').dataset.user='';translate(glass);")
rep("if(!engine)return;\n if(typeof p==='string')", """if(!engine)return;
 if(typeof p==='string')""")
rep("if(!active&&now-last<500)return", "if(!active&&now-last<(route10.run&&view==='map'?60:500))return")
rep("const interval=1000/prefs8.hz;", "const interval=1000/prefs8.hz;")
rep("if (false){", "if (false){") if "if (false){" in s else None
Path('web10.html').write_text(s)
Path('check10.js').write_text(s.split('<script>')[1].split('</script>')[0])
rep('id="music" accept="audio/*"', 'id="music" multiple accept="audio/*"')
s=s[:s.index("$('#music').onchange=")]+Path("entertainment.js").read_text()+s[s.index("const setupMenu="):]
s=s[:s.index(" if(view==='media')return s+title")]+" if(view==='media')return mediaLayout();\n if(view==='queue')return mediaQueue();\n"+s[s.index(" if(view==='sound')return s+title"):]
s=s[:s.index(" if(view==='phone')return s+title")]+" if(view==='phone')return phoneLayout();\n"+s[s.index(" if(view==='app')return s+title"):]
rep(" if(a==='call'){callActive=!callActive;renderView();return true}",'')
rep('if(tripAction10(a,key))return true;','if(tripAction10(a,key)||mediaAction(a,key))return true;')
rep('clock.textContent=time();','clock.textContent=time();microphoneTime();')
rep("document.addEventListener('visibilitychange',resetMeter);", """document.addEventListener('visibilitychange',resetMeter);""")
rep("if(!engine)return;\n if(v==='new'", "if(!engine)return;\n if(v==='new'")
rep("p.freq=+e.target.value", "p.freq=+e.target.value") if "p.freq=+e.target.value" in s else None
Path('web10.html').write_text(s)
Path('check10.js').write_text(s.split('<script>')[1].split('</script>')[0])
