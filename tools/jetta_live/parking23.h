/* ParkPilot drawn by UI23 while the factory page stays in charge.
 * The factory page keeps its touch areas, sound, commands and its own rules
 * for opening and closing. Only its picture is replaced, from the same
 * readings. The caller falls back to the factory picture on any doubt. */
#ifndef JETTA_PARKING23_H
#define JETTA_PARKING23_H

enum { PARK_CAR_W=450, PARK_CAR_H=281, PARK_ICON=66*48*4, PARK_CAR=PARK_CAR_W*PARK_CAR_H*4,
       PARK_MUTE=PARK_CAR, PARK_BYTES=PARK_MUTE+PARK_ICON };
static uint8_t parkArt[PARK_BYTES];

// kOpsSensorStatusMap of the factory page, plus its four outcomes.
enum park_state { PARK_IN_PATH, PARK_FAULT, PARK_BESIDE, PARK_BLOCKED, PARK_INACTIVE };
static enum park_state park_state23(uint8_t raw) {
    return raw==1?PARK_BESIDE:raw==13?PARK_BLOCKED:raw==14?PARK_INACTIVE:raw==15?PARK_FAULT:PARK_IN_PATH;
}
// Same steps as the factory page: 0 is the closest. -1 draws no obstacle.
static int park_step23(uint8_t distance,int steps) {
    int step=distance<16?0:1+(distance-16)/15;
    return step<steps?step:-1;
}
// Colors of the factory segments, the same in every theme.
static unsigned park_color23(enum park_state state,int step) {
    return state==PARK_BESIDE?0x808080:step<2?0x980000:0xd09018;
}
static void park_blend23(const uint8_t *src,int w,int h,int x,int y,int dim) {
    for(int j=0;j<h;j++)for(int i=0;i<w;i++,src+=4)
        if(src[3])alpha_px(x+i,y+j,(src[0]*dim>>8)<<16|(src[1]*dim>>8)<<8|src[2]*dim>>8,src[3]);
}
static void park_icon23(const uint8_t *src,int x,int y,unsigned color) {
    for(int j=0;j<48;j++)for(int i=0;i<66;i++,src+=4)if(src[3])alpha_px(x+i,y+j,color,src[3]);
}
// One sensor: rings between two rays from a point inside the bumper. Side is
// -1 in front (left of the picture) and 1 behind. The slopes are dy/dx.
static void park_sector23(int cx,int side,double low,double high,int steps,uint8_t distance,uint8_t raw) {
    enum { CY=240, FIRST=128, PITCH=7 };
    enum park_state state=park_state23(raw);
    int step=state==PARK_IN_PATH || state==PARK_BESIDE?park_step23(distance,steps):-1;
    int reach=FIRST+steps*PITCH;
    double lower=1/sqrt(1+low*low),upper=1/sqrt(1+high*high);
    for(int y=CY-reach;y<=CY+reach;y++)for(int dx=1;dx<=reach;dx++) {
        double dy=y-CY,a=(dy-low*dx)*lower,b=(high*dx-dy)*upper,edge=a<b?a:b;
        if(edge<=1)continue;
        double r=sqrt(dx*dx+dy*dy)-FIRST;
        if(r<0 || r>=steps*PITCH)continue;
        int ring=(int)(r/PITCH);
        double in=r-ring*PITCH,cover=in<PITCH-2?1:0;
        if(edge<2)cover*=edge-1;
        if(cover<=0)continue;
        unsigned color=0x2c2e32;
        if(state==PARK_FAULT || state==PARK_BLOCKED)color=(ring+(y>>2))&1?0x6a5a20:0x2c2e32;
        else if(ring==step)color=park_color23(state,step);
        else if(step>=0 && ring>step)color=fade(0x2c2e32,park_color23(state,step),60);
        alpha_px(cx+side*dx,y,color,(int)(cover*255));
    }
}
static void park_button23(int y,const uint8_t *icon,int state,int on) {
    if(state==UI23_PARK_HIDDEN)return;
    unsigned color=state==UI23_PARK_OFF?0x5d6066:on?dpAccent():0xffffff;
    grad(16,y,84,52,0x1a1c20,0x0b0c0e);
    bBorder(16,y,84,52,on && state==UI23_PARK_ON?dpAccent():0x3b3d42);
    park_icon23(icon,25,y+2,color);
}
static void draw_parking23(const struct ui23_parking *p) {
    bpage=U_PARK;
    dpTitle("ParkPilot");
    box(700,0,100,61,0);
    mediaIcon(OEM_CLOSE,726,11,39,39,-1);
    park_blend23(parkArt,PARK_CAR_W,PARK_CAR_H,175,100,256);
    // This car has four sensors in front and four behind, always drawn.
    park_sector23(310,-1,.42,1.9,4,p->dist[3],p->stat[3]);      // front left
    park_sector23(310,-1,0,.42,8,p->dist[2],p->stat[2]);
    park_sector23(310,-1,-.42,0,8,p->dist[1],p->stat[1]);
    park_sector23(310,-1,-1.9,-.42,4,p->dist[0],p->stat[0]);    // front right
    if(p->trailer)vc(700,228,"Reboque",1,0xb4b6bd);
    else {
        park_sector23(490,1,.42,1.9,4,p->dist[7],p->stat[7]);   // rear left
        park_sector23(490,1,0,.42,11,p->dist[6],p->stat[6]);
        park_sector23(490,1,-.42,0,11,p->dist[5],p->stat[5]);
        park_sector23(490,1,-1.9,-.42,4,p->dist[4],p->stat[4]); // rear right
    }
    // Same place as the factory button, which still receives the touch. The
    // page ignores its camera and braking buttons while this picture shows.
    park_button23(364,parkArt+PARK_MUTE,p->mute,p->muted);
    int fault=0,blocked=0;
    for(int i=0;i<8;i++) {
        fault|=park_state23(p->stat[i])==PARK_FAULT;
        blocked|=park_state23(p->stat[i])==PARK_BLOCKED;
    }
    box(0,420,800,60,0x0b0c0e);
    box(0,420,800,2,dpAccent());
    vc(400,436,fault?"Falha no sensor de estacionamento":blocked?"Sensor de estacionamento obstruído":
       "Observe a área ao redor do veículo",1,fault || blocked?0xffbf37:0xffffff);
}
#endif
