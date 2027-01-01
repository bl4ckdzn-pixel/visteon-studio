#ifndef JETTA_MOTION23_H
#define JETTA_MOTION23_H
// Movimento da interface: arrastar com o dedo, rolar listas, painel lateral e
// barra inferior. Abrir e fechar páginas troca a tela direto, sem movimento. A página é desenhada uma vez. Cada
// passo da animação só copia linhas prontas, barato o bastante para a central.
enum { SLIDE_MS23=240, PANEL_MS23=180, SCROLL_MS23=320, DRAG_SLOP23=18 };
static uint8_t from23[480][800][3], out23[480][800][3];
static const uint8_t *shown23;       // último quadro entregue: pixels, out23 ou from23
static int grow_on23,grow_from23,grow_to23;   // mostradores mudando de tamanho
static int clean23;                  // pixels guarda a página atual inteira
static uint64_t full_at23;           // último desenho completo

static struct {
    int on, finger, ready, commit;
    int side;                        // +1: a outra página entra pela direita
    int y0,y1, footer;
    int dx,drawn, start,target;
    unsigned ms;
    uint64_t begin;                  // 0: começa quando a página nova ficar pronta
} slide23;
static struct { int on,finger,base,from,to,drawn; uint64_t begin; } scroll23;
static struct { int on,ready,top,height; uint64_t begin; } panel_move23;
// Gesto atual. Velocidade em 1/256 px por ms, filtrada.
static struct { int kind,x,y,far,vx,vy,ax,ay; uint64_t at; } gesture23;
enum { NO_DRAG23, DRAG_PAGE23, DRAG_LIST23, DRAG_FLICK23, DRAG_STRIP23 };

static int ease23(int p) {           // desacelera até parar, 0..1024
    int q=1024-p;
    return 1024-(int)(((int64_t)q*q*q)>>20);
}
static int progress23(uint64_t now,uint64_t begin,unsigned ms) {
    if(now<=begin)return 0;
    return now-begin>=ms?1024:(int)((now-begin)*1024/ms);
}
static void motion_stop23(void) {
    memset(&slide23,0,sizeof slide23);
    memset(&scroll23,0,sizeof scroll23);
    memset(&panel_move23,0,sizeof panel_move23);
    memset(&gesture23,0,sizeof gesture23);
    clean23=grow_on23=0;
}
static int motion_on23(void) {
    return slide23.on || scroll23.on || panel_move23.on || fold_moving23();
}

// ---- páginas vizinhas, trocadas por seta ou arrastando para o lado ----
struct neighbor23 { int page,slot; };
static int neighbor23(int dir,struct neighbor23 *n) {
    *n=(struct neighbor23){page,-1};
    switch(page) {
    case MENU23:if(dir<0)return 0;n->page=MORE23;return 1;
    case MORE23:if(dir>0)return 0;n->page=MENU23;return 1;
    case SPORT23:n->page=LAPTIMER23;return 1;
    case LAPTIMER23:n->page=SPORT23;return 1;
    case VEHICLE23:n->page=TIREPRESS23;return 1;
    case TIREPRESS23:n->page=VEHICLE23;return 1;
    case ECO23:n->page=dir<0?TRIP_START23:VEHICLE23;return 1;
    case TRIP_START23:case TRIP_FUEL23:case TRIP_LONG23:
        n->page=TRIP_START23+(page-TRIP_START23+dir+3)%3;return 1;
    case TUNER23:n->slot=bank23+dir;return n->slot>=0 && n->slot<3;
    case PHOTOS23:                   // só a foto na posição normal desliza
        if(dpRotation || dpShrink)return 0;
        n->slot=(dpImage+dir+DP_SHOTS)%DP_SHOTS;return 1;
    case MYPAGE23:if(nPages<2)return 0;n->slot=(current+dir+nPages)%nPages;return 1;
    }
    return 0;
}
static void take_slot23(int slot) {
    if(slot<0)return;
    if(page==TUNER23)bank23=slot;
    else if(page==MYPAGE23)current=slot;
    else if(page==PHOTOS23)dpChangeImage(slot);
}
static int slot_now23(void) {return page==TUNER23?bank23:page==MYPAGE23?current:page==PHOTOS23?dpImage:-1;}
static void slide_area23(int a,int b) {
    slide23.y0=status_bar_page23(a) && status_bar_page23(b)?42:0;
    slide23.y1=480;
    slide23.footer=0;
    if(a==TUNER23 && b==TUNER23){slide23.y0=148;slide23.y1=336;slide23.footer=1;}
    else if(a==PHOTOS23 && b==PHOTOS23){slide23.y0=0;slide23.y1=FOOTER_TOP23;slide23.footer=1;}
    else if((a==MENU23 || a==MORE23) && (b==MENU23 || b==MORE23))slide23.y1=440;
    else if(vehicle_family23(a) && vehicle_family23(b)){slide23.y1=FOOTER_TOP23;slide23.footer=1;}
}
static int slides23(int p) {return p!=PROJECTION23 && p!=MIRROR23;}
// Chamado antes da troca, com a imagem da página que sai ainda disponível.
static void slide_page23(int from,int to,int side) {
    int offset=0;
    if(slide23.on && slide23.finger)offset=slide23.dx;
    else if(shown23 && shown23!=&from23[0][0][0])memcpy(from23,shown23,sizeof from23);
    memset(&slide23,0,sizeof slide23);
    memset(&scroll23,0,sizeof scroll23);
    memset(&panel_move23,0,sizeof panel_move23);
    if(!shown23 || !slides23(from) || !slides23(to))return;
    slide_area23(from,to);
    slide23.on=slide23.commit=1;
    slide23.side=side;
    slide23.dx=slide23.start=offset;
    slide23.target=-side*800;
    slide23.ms=SLIDE_MS23*(800-abs(offset))/800;
    if(slide23.ms<100)slide23.ms=100;
}
static const uint8_t *compose_slide23(uint64_t now) {
    int dx=slide23.dx,edge=dx+slide23.side*800;
    if(slide23.footer && footer_ready23){fold_step23(now);footer_compose23();}
    for(int y=0;y<480;y++) {
        uint8_t *out=out23[y][0];
        if(y<slide23.y0 || y>=slide23.y1) {
            int fresh=slide23.commit || (slide23.footer && y>=FOOTER_TOP23);
            memcpy(out,fresh?pixels[y][0]:from23[y][0],2400);
        }else if(dx<=0) {            // vizinha à direita
            memcpy(out,from23[y][-dx],(800+dx)*3);
            if(dx)memcpy(out+edge*3,pixels[y][0],(800-edge)*3);
        }else {                      // vizinha à esquerda
            memcpy(out,pixels[y][-edge],dx*3);
            memcpy(out+dx*3,from23[y][0],(800-dx)*3);
        }
    }
    slide23.drawn=dx;
    return &out23[0][0][0];
}

// ---- listas ----
static int list_scrolls23(void) {return list_count23>list_visible23;}
static int list_limit23(void) {
    int n=list_count23-list_visible23;
    return n>0?n*68:0;
}
static int list_px23(void) {return list_first23*68+list_shift23;}
static void list_move23(int px) {
    int end=list_limit23();
    if(px<0)px=0;
    if(px>end)px=end;
    list_first23=px/68;
    list_shift23=px%68;
}
static void list_glide23(int px,uint64_t now) {
    int end=list_limit23();
    px=(px+34)/68*68;
    if(px<0)px=0;
    if(px>end)px=end;
    scroll23.finger=0;
    scroll23.from=list_px23();
    scroll23.to=px;
    scroll23.begin=now;
    scroll23.on=scroll23.from!=px;
}
static void scroll_step23(uint64_t now) {
    if(!scroll23.on || scroll23.finger)return;
    int p=progress23(now,scroll23.begin,SCROLL_MS23);
    list_move23(scroll23.from+(scroll23.to-scroll23.from)*ease23(p)/1024);
    if(p==1024)scroll23.on=0;
}

// ---- gesto do dedo ----
static void gesture_begin23(int x,int y,uint64_t now) {
    int caught=scroll23.on;          // tocar numa lista em movimento só a detém
    if(slide23.on){                  // o toque vale para a página já escolhida
        slide23.on=0;
        clean23=0;
    }
    if(caught)list_glide23(list_px23(),now);
    memset(&gesture23,0,sizeof gesture23);
    gesture23.x=gesture23.ax=x;
    gesture23.y=gesture23.ay=y;
    gesture23.at=now;
    gesture23.far=caught?1000:0;
}
static void gesture_speed23(int x,int y,uint64_t now) {
    uint64_t dt=now-gesture23.at;
    if(dt<8)return;                  // amostras do mesmo quadro: acumula
    if(dt>120)gesture23.vx=gesture23.vy=0;
    gesture23.vx=(gesture23.vx+(x-gesture23.ax)*256/(int)(dt>500?500:dt))/2;
    gesture23.vy=(gesture23.vy+(y-gesture23.ay)*256/(int)(dt>500?500:dt))/2;
    gesture23.ax=x;gesture23.ay=y;gesture23.at=now;
}
static int aim_page23(int dir) {     // escolhe a vizinha que o dedo descobre
    struct neighbor23 n;
    if(!neighbor23(dir,&n))return 0;
    slide_area23(page,n.page);
    slide23.side=dir;
    slide23.ready=0;
    return 1;
}
// Devolve 1 quando o movimento já é um arraste e deixou de ser um toque.
static int gesture_move23(int x,int y,uint64_t now) {
    int dx=x-gesture23.x,dy=y-gesture23.y;
    int far=abs(dx)>abs(dy)?abs(dx):abs(dy);
    if(far>gesture23.far)gesture23.far=far;
    gesture_speed23(x,y,now);
    if(gesture23.kind==NO_DRAG23) {
        if(vehicle_menu23 || start_until23)return 0;
        if(abs(dx)>DRAG_SLOP23 && 2*abs(dx)>3*abs(dy) && gesture23.y>=42 && aim_page23(dx<0?1:-1)) {
            gesture23.kind=DRAG_PAGE23;
            slide23.on=slide23.finger=1;
            slide23.commit=0;
            slide23.drawn=INT32_MAX;
        }else if(abs(dy)>DRAG_SLOP23 && abs(dy)>abs(dx) && gesture23.y>=62 && list_scrolls23() && page!=COLORS23) {
            gesture23.kind=DRAG_LIST23;
            scroll23.on=scroll23.finger=1;
            scroll23.base=list_px23();
            scroll23.drawn=-1;
        }else if(page==COLORS23 && gesture23.y>=62 && gesture23.y<164 &&
                 abs(dx)>DRAG_SLOP23 && abs(dx)>abs(dy)) {
            gesture23.kind=DRAG_STRIP23;             // faixa de cores, para os lados
            scroll23.on=scroll23.finger=1;
            scroll23.base=list_px23();
            scroll23.drawn=-1;
        }else if(page==PLAYBACK23 && gesture23.y>=62 && gesture23.y<332 &&
                 abs(dx)>DRAG_SLOP23 && 2*abs(dx)>3*abs(dy)) {
            gesture23.kind=DRAG_FLICK23;             // sobre a capa: troca de faixa ao soltar
        }else return 0;
    }
    if(gesture23.kind==DRAG_PAGE23) {
        dx+=dx<0?DRAG_SLOP23:-DRAG_SLOP23;
        if(abs(x-gesture23.x)<=DRAG_SLOP23)dx=0;
        if(dx*slide23.side>0 && !aim_page23(dx<0?1:-1))dx=0;
        slide23.dx=dx<-799?-799:dx>799?799:dx;
    }else if(gesture23.kind==DRAG_LIST23) {
        dy+=dy<0?DRAG_SLOP23:-DRAG_SLOP23;
        if(abs(y-gesture23.y)<=DRAG_SLOP23)dy=0;
        list_move23(scroll23.base-dy);
    }else if(gesture23.kind==DRAG_STRIP23) {
        dx+=dx<0?DRAG_SLOP23:-DRAG_SLOP23;
        if(abs(x-gesture23.x)<=DRAG_SLOP23)dx=0;
        list_move23(scroll23.base-dx);
    }
    return 1;
}
static void select_page23(int target);
static void drag_settle23(uint64_t now,int tap) {
    if(now-gesture23.at>120)gesture23.vx=gesture23.vy=0;
    if(gesture23.kind==DRAG_LIST23 || gesture23.kind==DRAG_STRIP23) {
        int speed=gesture23.kind==DRAG_STRIP23?gesture23.vx:gesture23.vy;
        if(tap)list_move23(scroll23.base);
        list_glide23(tap?scroll23.base:list_px23()-speed*3/4,now);
    }else if(gesture23.kind==DRAG_FLICK23) {
        int dx=gesture23.ax-gesture23.x;
        if(!tap && abs(dx)>=60) {
            if(media_running23(now))ask23(dx<0?UI23_DO_NEXT:UI23_DO_PREVIOUS,0,0);
            else notify23("Nenhuma mídia em reprodução");
        }
    }else if(gesture23.kind==DRAG_PAGE23) {
        int dx=slide23.dx,along=-slide23.side*gesture23.vx;
        struct neighbor23 n;
        if(!tap && dx && slide23.ready && along>-40 && (abs(dx)>=240 || (abs(dx)>=20 && along>90)) &&
           neighbor23(slide23.side,&n)) {
            int side=slide23.side;
            if(n.page!=page) {
                slide_side23=side;
                select_page23(n.page);
            }else {
                slide_page23(page,page,side);
                take_slot23(n.slot);
            }
            slide23.begin=now;       // a página nova já foi pintada
            clean23=0;
        }else {                      // volta para a página de onde saiu
            slide23.finger=0;
            slide23.start=dx;
            slide23.target=0;
            slide23.begin=now;
            slide23.ms=80+abs(dx)/4;
            if(!dx){slide23.on=0;clean23=0;}
        }
    }
    gesture23.kind=NO_DRAG23;
}
#endif
