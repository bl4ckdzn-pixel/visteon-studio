def webbuild():
    import os,subprocess,sys,struct,gzip,hashlib,base64,shutil
    from pathlib import Path
    root=Path('/content/visteon-br10');os.chdir(root)
    assert shutil.which('clang-14')
    code=r'''
#include "tools/b8/preview.c"
#define API(name) __attribute__((export_name(name)))
static uint8_t tiles_data[B8_BYTES];
static char savedVisual[8];
API("atlas") uint8_t* getArt(void){return tiles_data;}
API("font") uint8_t* getFont(void){return font;}
API("frame") uint8_t* frame(void){return fb;}
API("setUnits") void setUnits(unsigned flags){unitMask=flags&7;bDraw();}
API("setMenuTone") void setMenuTone(int n){menuTone=n>=0&&n<24?n:-1;bDraw();}
API("personalStart") void personalStart(void){splash=6;bShow(14);}
API("menuTone") int getMenuTone(void){return menuTone;}
API("toneRGB") int toneRGB(void){return menuTone<0?0:tones[menuTone];}
API("choosingTone") int getChoosingTone(void){return choosingTone;}
API("page") int page(void){return bpage;}
API("preferences") char* pref(void){
 snprintf(savedVisual,sizeof savedVisual,"%d%d%d%d%d%d",manualHue,automatic,brightness,splash,carColor,tiles);
 return savedVisual;
}
API("init") void begin(int style){
 art=tiles_data;profile=2;active=1;firstLaunch=0;last=.001;dist=2.8;fuel=.22;
 if(style<0||style>999999)style=8600;
 snprintf(savedVisual,sizeof savedVisual,"%06d",style);
 if(!visualRead(savedVisual))visualRead("008600");
 bpage=0;bDraw();
}
API("change") void change(int p){if(p>=0&&p<=17&&p!=7){active=1;bShow(p);}}
API("press") int press(int x,int y){
 if(x<0||x>=800||y<0||y>=480)return 0;
 int old=bpage;
 bTouch(x,y);
 if(!active){active=1;radio=0;bShow(old);return 1+x/200+4*(y>=227)+8*(old==9);}
 return 0;
}
// Match the starting 2.8 km and the trip reset in bTouch.
static double drivingSeconds=168;
API("tripSeconds") double tripSeconds(void){return dist>0?drivingSeconds:0;}
API("update") void update(double seconds){
 if(seconds>0&&seconds<60){last+=seconds;if(!paused){if(dist==0 && fuel==0)drivingSeconds=0;drivingSeconds+=seconds;dist+=speed*seconds/3600;fuel+=fuel_rate()*seconds/3600;}}
 if(bpage==2||bpage==3||bpage==15||bpage==16)bDraw();
}
API("language") int language(int lang){if(lang>=0&&lang<=2){jLang=lang;bDraw();}return jLang;}
API("tripDistance") double tripDistance(void){return dist;}
API("tripFuel") double tripFuel(void){return fuel;}
API("flow") double flow(void){return fuel_rate();}
API("factor") double factor(void){return response_factor();}
API("stat") int statValue(int n){
 switch(n){case 0:return speed;case 1:return load;case 2:return profile;case 3:return bstyle;case 4:return paused;case 5:return splash;case 6:return lapActive;case 7:return carColor;case 8:return 0;default:return 0;}
}
'''
    Path('Web.c').write_text(code)
    cmd=['clang-14','--target=wasm32-wasi','--sysroot=/usr','-mexec-model=reactor','-O3','-ffp-contract=off','-DNDEBUG','-I.','-Wl,-z,stack-size=524288','-Wl,--strip-all','-o','MIB2.wasm','Web.c','-lm']
    p=subprocess.run(cmd,capture_output=True,text=True,timeout=65)
    if p.returncode:raise RuntimeError(p.stderr[-1200:])
    chunks=[Path(f).read_bytes() for f in ['MIB2.wasm','b8.raw','font.raw']]
    body=struct.pack('<III',*[len(c) for c in chunks])+b''.join(chunks)
    data=gzip.compress(body,compresslevel=7,mtime=0)
    Path('/content/MIB2.bin.gz').write_bytes(data)
    print([len(c) for c in chunks],len(data),hashlib.sha256(data).hexdigest())
webbuild()

from pathlib import Path
import gzip,hashlib
w=Path("MIB2.wasm").read_bytes()
Path("/content/br10.wasm.gz").write_bytes(gzip.compress(w,mtime=0))
print(len(w),hashlib.sha256(w).hexdigest())
