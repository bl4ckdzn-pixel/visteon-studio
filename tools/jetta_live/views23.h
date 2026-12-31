#ifndef JETTA_VIEWS23_H
#define JETTA_VIEWS23_H
#include <errno.h>
#include <sys/mman.h>

#include "routes23.h"

#if defined(VST_ARM23_DISPLAY) || defined(VST_IN_PROCESS23)
#include "trip23.h"

// Camadas da referência UI23 gravadas 1:1 na região antes ocupada por
// dpArtCarPlay/dpArtAndroid/dpArtMirror (tamanho exato, sem reescala).
// Célula do atlas com a camada da ref centrada: (x,y) é o canto da camada
// na Tela.png, então ela cai na posição exata sem reescala.
static void layer23(B8Sprite s,int lw,int lh,int x,int y){
    if(art)sprite(s,x-(s.w-lw)/2,y-(s.h-lh)/2,-1);
}

static void paging_title23(const char *title) {
    vc(400,53,title,1,0xffffff);
    for(int i=0;i<2;i++){
        int cx=i?752:48;
        bBorder(cx-26,48,52,49,0xc1c1c1);
        smallIcon(dpArtArrowUp,cx,72,27,i?1:3,0xffffff);
    }
}

// A barra inferior é desenhada sempre inteira e guardada em duas camadas: o
// fundo sem ela e a barra pronta. fold23 (0 inteira, 256 baixa) mistura as duas:
// a barra desce, os rótulos somem e os ícones se centram na altura que sobra.
enum { FOOT_H23=480-FOOTER_TOP23, FOLD_MS23=240 };
static unsigned char footer_under23[FOOT_H23][800][3], footer_full23[FOOT_H23][800][3];
static short footer_rule23[8];               // divisórias verticais
static int footer_rules23, footer_ready23;
static int fold23, fold_from23, fold_to23;
static uint64_t fold_at23;
static int footer_page_now23(void);          // a página atual tem barra que diminui
static int fold_eased23(void);               // só o menu principal anima
static int fold_moving23(void) { return fold23!=fold_to23; }
static void fold_step23(uint64_t now) {
    int want=footer_page_now23() && !footer_visible23(now)?256:0;
    if(want!=fold_to23){fold_from23=fold23;fold_to23=want;fold_at23=now;}
    if(fold23==fold_to23)return;
    int p=!fold_eased23() || now-fold_at23>=FOLD_MS23?1024:(int)((now-fold_at23)*1024/FOLD_MS23);
    p=p*p/1024*(3072-2*p)/1024;              // acelera e desacelera
    fold23=fold_from23+(fold_to23-fold_from23)*p/1024;
}
static int footer_taken23;
static void footer_begin23(void) {
    memcpy(footer_under23,pixels[FOOTER_TOP23],sizeof footer_under23);
    footer_taken23=1;
}
// Clareia: a barra é preta, então cada camada só acrescenta o próprio traço.
static void footer_add23(int from,int to,int alpha) {
    if(to<FOOTER_TOP23 || to>=480)return;
    const uint8_t *s=footer_full23[from-FOOTER_TOP23][0];
    uint8_t *d=pixels[to][0];
    for(int i=0;i<2400;i++){int v=s[i]*alpha>>8;if(v>d[i])d[i]=v;}
}
static void footer_compose23(void) {
    if(!fold23){memcpy(pixels[FOOTER_TOP23],footer_full23,sizeof footer_full23);return;}
    int top=FOOTER_TOP23+(FOOTER_FOLD23-FOOTER_TOP23)*fold23/256,drop=3*fold23/256;
    memcpy(pixels[FOOTER_TOP23],footer_under23,(top-FOOTER_TOP23)*2400);
    memset(pixels[top],0,(480-top)*2400);
    memcpy(pixels[470],footer_full23[470-FOOTER_TOP23],10*2400);   // feixe de luz da base
    int alpha=256-2*fold23;
    if(alpha>0)for(int y=FOOTER_TOP23+4;y<430;y++)if(y>top+1)footer_add23(y,y,alpha);
    for(int y=430;y<470;y++)if(y+drop>top+1)footer_add23(y,y+drop,256);
    memcpy(pixels[top],footer_full23,2*2400);                      // linha do topo
    for(int i=0;i<footer_rules23;i++){
        int x=footer_rule23[i];
        const uint8_t *c=footer_full23[440-FOOTER_TOP23][x];
        box(x,top+2,1,468-top,0);
        for(int y=470;y<474;y++)memcpy(pixels[y][x],footer_full23[y-FOOTER_TOP23][x],3);
        box(x,405+33*fold23/256,1,64-30*fold23/256,c[0]<<16|c[1]<<8|c[2]);
    }
}
static void footer_fold23(int keep) {
    memcpy(footer_full23,pixels[FOOTER_TOP23],sizeof footer_full23);
    if(!keep && !footer_taken23)memset(footer_under23,0,sizeof footer_under23);
    footer_taken23=0;
    footer_rules23=0;
    for(int x=1;x<799 && footer_rules23<8;x++){
        const uint8_t *c=footer_full23[440-FOOTER_TOP23][x];
        int rule=c[0]>32;
        for(int y=409;rule && y<466;y+=4)
            rule=!memcmp(footer_full23[y-FOOTER_TOP23][x],c,3) &&
                 footer_full23[y-FOOTER_TOP23][x-1][0]<24 && footer_full23[y-FOOTER_TOP23][x+1][0]<24;
        if(rule)footer_rule23[footer_rules23++]=x;
    }
    footer_ready23=1;
    footer_compose23();
}
static void footer23(const char *l,const char *r) {
    box(0,398,800,82,0);
    box(0,398,800,2,dpAccent());
    if(l)vc(200,425,l,0,0xffffff);
    if(r)vc(600,425,r,0,0xffffff);
    if(l && r)box(399,410,1,57,0x48484a);
}

// Cabeçalho b8 (ref zip): título à esquerda + botão voltar ↩ no canto sup. dir.
static void header23(const char *title) {   // idêntico ao dpTitle b8
    box(0,0,800,480,0);
    vt(26,10,title,2,0xffffff);               // título grande (size 2)
    box(0,61,800,1,dpAccent());               // linha na cor do tema
    bBorder(719,6,52,49,0xc2c3c5);            // moldura do botão voltar
    mediaIcon(OEM_BACK,726,11,39,39,-1);      // ícone voltar OEM (igual UI23)
}
static int header_back_tap23(int x,int y) { return x>=716 && y<61; }

static void dpFooterAuto23(void);
static void show_trip_text23(int period,const struct trip_text23 *text) {
    dpBase();
    dpVehicleTitle(dpJourneys[period]);
    dpRight(310,128,text->distance,1,0xffffff);
    dpRight(310,174,text->duration,1,0xffffff);
    for(int i=0;i<2;i++) {
        vt(456,128+46*i,"Média",1,0xffffff);
        vt(456+measure("Média",1)+11,128+46*i,i?text->rate:text->mean,1,0xffffff);
    }
    // Consumo instantâneo só com leitura confirmada (sem leitura: layout da ref).
    if(text->instant[0])vt(456,220,text->instant,0,0xd2d2d3);
    sprite(dpArtRoad,0,294,-1);
    dpCar(dpProfile,267,340,DP_TRIP_WIDTH);
    dpRight(707,295,text->range,1,0xffffff);
    sprite(dpArtFuel,716,287,0xffffff);
    dpFooterAuto23();                    // rodapé b8 Seleção/Rádio/Ajustes (09-veiculo)
}

#ifndef VST_IN_PROCESS23
static void render_trip23(const struct live *s,int connected,uint64_t now,int selected) {
    int period=selected==TRIP_LONG23?2:0;
    struct trip_text23 text=trip_from_vmf23(connected?s:NULL,period,now);
    show_trip_text23(period,&text);
}
#endif
#endif

// Absolute UI23 offsets. The standalone VMF bench still uses the old compact
// file. In-process views also need the climate icons, photos and cabins.
#ifdef PREVIEW_LEN
// Pacote da referência UI23-Completo (pack_ref23.py): segmentos concatenados,
// cada um lido para o mesmo deslocamento absoluto do exportador da referência.
// Assim as rotinas b8 desenham igual às telas Tela.png do pacote.
static int load_discover_file23(const char *path, int optional) {
    static const struct { size_t at, len; } seg[]={
        {4096,PREVIEW_LEN},{20000000,468u*223u*4u},{24000000,2985524},
        {90948418,LEN_JETTA},{UI23_REF_EXTRA_OFFSET,UI23_REF_EXTRA_LEN},
        {UI23_REF_START_OFFSET,UI23_REF_START_LEN}};
    _Static_assert(B8_BYTES==107446686,"UI23.1 header required");
    FILE *f=fopen(path,"rb");
    if(!f)return optional && errno==ENOENT;
    size_t total=0;
    for(size_t i=0;i<sizeof seg/sizeof seg[0];i++)total+=seg[i].len;
    int ok=!fseek(f,0,SEEK_END) && ftell(f)==(long)total && !fseek(f,0,SEEK_SET);
    if(ok) {
        void *mapping=mmap(NULL,B8_BYTES,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        ok=mapping!=MAP_FAILED;
        if(ok) {
            uint8_t *raw=mapping;
            for(size_t i=0;ok && i<sizeof seg/sizeof seg[0];i++)
                ok=seg[i].at+seg[i].len<=B8_BYTES && fread(raw+seg[i].at,1,seg[i].len,f)==seg[i].len;
            if(ok)art=raw;
            else munmap(mapping,B8_BYTES);
        }
    }
    fclose(f);
    return ok;
}
#else
static int load_discover_file23(const char *path, int optional) {
    FILE *f=fopen(path,"rb");
    if(!f)return optional && errno==ENOENT;
    _Static_assert(B8_BYTES==107446686,"UI23.1 header required");
    size_t base=dpFront.offset,first=4u*dpFront.w*dpFront.h,last=dpMode0.offset;
#ifdef VST_IN_PROCESS23
    base=ui_clima.offset;
    first=0;
    last=base;
    int ok=base==90908238 &&
#else
#ifdef VST_ARM23_DISPLAY
    // Side view follows the front view in the existing compact atlas.
    if(dpProfile.offset!=base+first){fclose(f);return 0;}
    first+=4u*dpProfile.w*dpProfile.h;
#endif
    int ok=base==90948418 && last>=base+first && last<B8_BYTES &&
#endif
           !fseek(f,0,SEEK_END) && ftell(f)==(long)(B8_BYTES-base) && !fseek(f,0,SEEK_SET);
    if(ok) {
        void *mapping=mmap(NULL,B8_BYTES,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        ok=mapping!=MAP_FAILED;
        if(ok) {
            uint8_t *raw=mapping;
            ok=fread(raw+base,1,first,f)==first && !fseek(f,(long)(last-base),SEEK_SET)
               && fread(raw+last,1,B8_BYTES-last,f)==B8_BYTES-last;
            if(ok)art=raw;
            else munmap(mapping,B8_BYTES);
        }
    }
    fclose(f);
    return ok;
}
#endif
#ifndef VST_IN_PROCESS23
static int load_discover23(void) { return load_discover_file23("/opt/vstudio/discover.raw",1); }
#endif

// Ícones OEM (voltar, ▼, ✓, engrenagem, fontes) vivem em media5532.raw, ao lado
// do atlas. Sem isso mediaArt fica zerado e todo mediaIcon(OEM_*) desenha vazio.
// Setas < > de navegação da barra de topo b8. bArrow usa sprite ui_back/ui_next
// (ausente no atlas ui23); desenhamos o chevron vetorial, igual ao fallback b8.
#if defined(VST_ARM23_DISPLAY) || defined(VST_IN_PROCESS23)
static void varrow23(int cx,int cy,int dir){
    for(int i=-10;i<=10;i++)box(cx+dir*(5-abs(i))-1,cy+i,3,1,0xf4f4f4);
}
static void vnav23(void){
    for(int i=0;i<2;i++){ int cx=i?752:48; bBorder(cx-26,48,52,49,0xc1c1c1); varrow23(cx,72,i?1:-1); }
}
// Rodapé b8 que diminui para a barra só de ícones após FOOTER_IDLE_MS.
static void dpFooterAuto23(void){
    footer_begin23(); dpFooter();
    dpLight();   // feixe de luz accent na base (muda com a cor do tema)
    footer_fold23(1);
}
#endif
static int load_side_file23(const char *atlas_path,const char *name,uint8_t *dest,size_t size) {
    char path[1024];
    const char *slash = atlas_path ? strrchr(atlas_path, '/') : NULL;
    size_t n = slash ? (size_t)(slash - atlas_path + 1) : 0;
    if (n + strlen(name) >= sizeof path) return 0;
    if (n) memcpy(path, atlas_path, n);
    strcpy(path + n, name);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t got = fread(dest, 1, size, f);
    fclose(f);
    return got == size;
}
static int load_media_file23(const char *atlas_path) {
    return load_side_file23(atlas_path,"media5532.raw",mediaArt,sizeof mediaArt);
}
#ifdef VST_IN_PROCESS23
// Raio-x do Diagnóstico (Manutenção), carregado de diag.raw junto ao atlas.
// 10 slots jetta (parte*2+estado) 468x223 + painel de pneus 528x292.
static uint8_t diagArt[4791264];
static int load_diag_file23(const char *atlas_path){
    char path[1024];
    const char *slash=atlas_path?strrchr(atlas_path,'/'):NULL;
    size_t n=slash?(size_t)(slash-atlas_path+1):0;
    if(n+sizeof "diag.raw">sizeof path)return 0;
    if(n)memcpy(path,atlas_path,n);
    memcpy(path+n,"diag.raw",sizeof "diag.raw");
    FILE *f=fopen(path,"rb"); if(!f)return 0;
    size_t got=fread(diagArt,1,sizeof diagArt,f); fclose(f);
    return got==sizeof diagArt;
}
#endif

// Rodapé de ícones b8 do Estado do veículo (Seleção / Rádio / Ajustes).
// Igual estado.png. Sem toque, diminui e mostra só os ícones.
static void vehicle_footer23(void){
    footer_begin23();
    box(0,393,800,87,0); box(0,393,800,2,dpAccent());
    box(135,404,1,64,0x5a5a5e); box(270,404,1,64,0x5a5a5e);        // divisórias (ref 10-estado)
    vt(35,402,"Seleção",0,0xffffff);  layer23(dpArtSelection,40,30,48,439);
    vt(180,402,"Rádio",0,0xffffff);   layer23(dpArtRadioSmall,34,30,186,435);
    setupIcon22();
    dpLight();
    footer_fold23(1);
}

// Setas < > emolduradas da barra de título (igual estado.png).
static void vehicle_arrows23(void){
    bBorder(18,50,56,48,0xc1c1c1); varrow23(46,74,-1);
    bBorder(726,50,56,48,0xc1c1c1); varrow23(754,74,1);
}

// Estado do veículo (estado.png): carro à direita (com reflexo) + chip à esquerda.
// Nenhum item aberto => chip "Nenhum registro." (clicável -> Diagnóstico). Portas/
// capô abertos viram mensagem de alerta; só dados confirmados, nunca valor falso.
// Página b8 idêntica à ref (05-Codigo): dispatch dpDraw + rodapé com auto-ocultar.
static int ref_has_footer23(int p){
    switch(p){
    case 1:case 2:case 3:case 11:case 12:case 15:case 19:case 20:case 21:case 23:
    case U_MEDIA:case U_PHONE:case U_APP:case U_ECO:case U_OFFROAD:case DP_IMAGES:case DP_TV:
        return 1;
    }
    return 0;
}
static void refpage23(int p){
    if(bpage!=p){ enter22(p); dpEnter(p); }
    bpage=p;
    tick();
    updateHue();
    sportBackdrop=p==3;
    footer_taken23=0;
    dpUnderFooter=footer_begin23;
    dpDialGrow=p==3 || p==U_OFFROAD?fold23:0;
    if(!dpDraw()){ dpTitle("Discover Pro"); vc(400,206,"Função indisponível.",1,0xffffff); }
    sportBackdrop=0;
    dpDialGrow=0;
    if(p==3 && art)sportFrame(last,1);
    dpFinish();
    if(ref_has_footer23(p))footer_fold23(0);
}
static void render_vehicle23(const struct live *s,int connected,uint64_t now) {
    static const int ids[]={DOOR_DRIVER,DOOR_PASSENGER,DOOR_RL,DOOR_RR,HOOD,TRUNK};
    static const char *labels[]={"Porta do motorista","Porta do passageiro","Porta traseira esq.","Porta traseira dir.","Capô","Porta-malas"};
    int open=0,known=0;
    for(int i=0;i<6;i++)if(connected && available(s,ids[i],now)){known=1;open|=s->field[ids[i]].value;}
    if(!open){                                                  // igual 10-estado/01-estado
        dpTyres=0; alerts12=0;
        // O porta-malas chega sozinho com a ré. Só ele não prova as portas fechadas.
        stateUnknown=!known || !available(s,DOOR_DRIVER,now);
        refpage23(1);
        stateUnknown=0;
        return;
    }
    dpBase();
    vc(400,53,"Estado do veículo",1,0xffffff);
    vehicle_arrows23();
    if(art){ dpCar(dpFront,539,321,414); dpReflection(332,746,321,80); } // carro + reflexo (332,130,414)
    int n=0;
    for(int i=0;i<6;i++){
        if(connected && available(s,ids[i],now) && s->field[ids[i]].value){
            int y=120+n*46;
            bBorder(24,y-10,298,44,0x3a3a3e);
            if(art)dpSpriteAt(dpArtWarning,40,y-4,28,28,0);
            vt(84,y,labels[i],1,0xffc342); n++;
        }
    }
    if(!n){
        bBorder(24,110,298,45,0x3a3a3e);           // chip clicável -> Diagnóstico
        layer23(dpArtCheck,37,37,29,114);          // ref 10-estado layer 016
        vt(82,120,"Nenhum registro.",1,0xffffff);
    }
    vehicle_footer23();
}

// Diagnóstico do veículo (aba aberta ao tocar o registro): leitura dos sistemas.
// Só valores confirmados (available); "--" quando sem leitura, nunca valor falso.
// Volume (15-som/17-volume-geral) com o nível ativo lido da central. A escala
// de fábrica vai de 0 a 30. "Restaurar padrão" fica cinza sem a central.
static void render_audio23(const struct live *s,int connected,uint64_t now) {
    (void)now;
    int known=connected && s->level_known;   // vale até a central informar outro
    int raw=known?s->level:0,at=552*(raw>30?30:raw)/30;
    char value[12]="--";
    if(known)snprintf(value,sizeof value,"%d",raw);
    dpTitle("Volume");
    vc(400,141,value,3,known?0xffffff:0x999999);
    box(124,260,552,8,0x565656);
    if(known) {
        box(124,260,at,8,mediaColor());
        grad(111+at,246,26,36,0xffffff,0x686868);
    }
    dpGray(26,409,748);vc(400,421,"Restaurar padrão",1,car_live23()?0x151515:0x707070);
}

#endif
