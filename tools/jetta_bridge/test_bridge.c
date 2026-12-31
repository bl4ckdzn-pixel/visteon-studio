// A synthetic car on the other side of the bridge. No hardware, no real data.
#include "main/car_bridge.h"
#include <assert.h>
#include <stdio.h>
struct frame {unsigned id;int n;uint8_t d[8];};
static struct {uint32_t now;struct frame q[128];unsigned first,last;int sent,speed,mute,pending,drop,refuse,stranger;
               uint8_t faults[3*20];int count;uint8_t whole[80];int size,at,serial,waiting;} car;
static void put(unsigned id,int n,const uint8_t *d){struct frame *f=&car.q[car.last++%128];f->id=id;f->n=n;memcpy(f->d,d,(size_t)n);}
static void more(void){
    // Blocks of three frames: the last of each block asks for an ACK.
    for(int k=0;k<3 && car.at<car.size;k++){
        uint8_t d[8];int n=car.size-car.at>7?7:car.size-car.at,last=car.at+n==car.size;
        d[0]=(uint8_t)((last?0x10:k==2?0x00:0x20)|car.serial);memcpy(d+1,car.whole+car.at,(size_t)n);
        car.at+=n;car.serial=(car.serial+1)&15;
        if(car.drop && --car.drop==0)continue;
        put(0x300,n+1,d);
    }
}
static void answer(const uint8_t *d,int n){
    car.whole[0]=(uint8_t)(n>>8);car.whole[1]=(uint8_t)n;memcpy(car.whole+2,d,(size_t)n);car.size=n+2;car.at=0;more();
}
static int tx(void *c,unsigned id,const uint8_t *d,unsigned n){
    (void)c;car.sent++;
    if(id==0x7E0){
        uint8_t r[8]={3,0x41,d[2],0};
        if(d[2]==0x0B)r[3]=180;else if(d[2]==0x33)r[3]=93;else if(d[2]==0x05)r[3]=130;else if(d[2]==0x0D)r[3]=(uint8_t)car.speed;
        else {r[0]=4;unsigned v=d[2]==0x0C?3000*4:255;r[3]=(uint8_t)(v>>8);r[4]=(uint8_t)v;}
        if(!car.mute)put(0x7E8,8,r);
    }else if(id==0x200){
        const uint8_t ok[7]={0,0xD0,0x00,0x03,0x40,0x07,1},no[7]={0,0xD8,0,0,0,0,1};
        car.serial=0;if(!car.mute)put(0x200u+d[0],7,car.refuse?no:ok);
    }else{
        assert(id==0x740);
        if(d[0]==0xA0){const uint8_t p[6]={0xA1,0x0F,0x8A,0xFF,0x4A,0xFF};put(0x300,6,p);}
        else if((d[0]&0xF0)==0x10){
            const uint8_t ack=0xB1;put(0x300,1,&ack);
            assert(n==7 && !memcmp(d+3,"\x18\x02\xFF\x00",4));
            if(car.stranger){const uint8_t t[7]={1,0xC0,0,0x10,0,3,1};put(0x200,7,t);}
            uint8_t a[64]={0x58,(uint8_t)car.count};memcpy(a+2,car.faults,(size_t)car.count*3);
            if(car.pending){const uint8_t w[3]={0x7F,0x18,0x78};answer(w,3);car.waiting=1;}
            else answer(a,2+3*car.count);
        }else if((d[0]&0xF0)==0xB0){
            if(car.at<car.size)more();
            else if(car.waiting){car.waiting=0;uint8_t a[64]={0x58,(uint8_t)car.count};memcpy(a+2,car.faults,(size_t)car.count*3);answer(a,2+3*car.count);}
        }
    }
    return 1;
}
static int rx(void *c,unsigned *id,uint8_t d[8],unsigned ms){
    (void)c;
    if(car.first==car.last){car.now+=ms;return -1;}
    struct frame *f=&car.q[car.first++%128];car.now++;*id=f->id;memcpy(d,f->d,(size_t)f->n);return f->n;
}
static uint32_t ms(void *c){(void)c;return car.now;}
static struct jb_bridge fresh(int faults){
    memset(&car,0,sizeof car);car.count=faults;
    for(int i=0;i<faults;i++){car.faults[3*i]=2;car.faults[3*i+1]=(uint8_t)(20+i);car.faults[3*i+2]=0x63;}
    return (struct jb_bridge){.port={0,tx,rx,ms}};
}
int main(void){
    struct car_module m,u;struct car_engine e={0},f;uint8_t p[CAR_PACKET];
    struct jb_bridge b=fresh(0);
    jb_engine(&b,&e);
    assert(e.has==7 && e.map_kpa==180 && e.baro_kpa==93 && e.rpm==3000 && e.load10==1000 && e.coolant==90);
    car_pack_engine(p,&e,7);assert(car_unpack_engine(p,&f) && !memcmp(&e,&f,sizeof e));
    for(int i=0;i<CAR_PACKET;i++){p[i]^=1;assert(!car_unpack_engine(p,&f));p[i]^=1;}
    assert(jb_standing(&b));car.speed=1;assert(!jb_standing(&b));car.mute=1;assert(!jb_standing(&b));
    for(int faults=0;faults<=18;faults++)for(int w=0;w<CAR_MODULES;w++){
        b=fresh(faults);car.pending=faults&1;jb_module(&b,w,&m);
        assert(m.result==CAR_ANSWERED && m.faults==faults && m.stored==(faults<4?faults:4) && !b.link.open);
        if(faults)assert(m.code[0]==532 && m.status[0]==0x63);
        car_pack_module(p,&m,1);assert(car_unpack_module(p,&u) && !memcmp(&m,&u,sizeof m));
    }
    b=fresh(2);car.mute=1;jb_module(&b,0,&m);assert(m.result==CAR_SILENT);
    b=fresh(2);car.refuse=1;jb_module(&b,0,&m);assert(m.result==CAR_REFUSED);
    b=fresh(9);car.drop=2;jb_module(&b,0,&m);assert(m.result==CAR_SILENT && !m.faults);   // lost frame is not "no faults"
    b=fresh(2);car.stranger=1;jb_module(&b,1,&m);assert(b.foreign && m.result!=CAR_ANSWERED);
    int before=car.sent;jb_module(&b,1,&m);jb_engine(&b,&e);assert(car.sent==before && !(e.has&CAR_HAS_MAP));
    // The gate: every service and every PID, and only the list passes.
    b=fresh(0);b.link.open=1;b.link.tx=0x740;
    int passed=0;
    for(int s=0;s<256;s++)for(int o=0;o<256;o++){
        uint8_t r[7]={0x10,0,4,(uint8_t)s,(uint8_t)o,0xFF,0},q[8]={2,(uint8_t)s,(uint8_t)o},t[5]={0x10,0,2,(uint8_t)s,(uint8_t)o};
        passed+=jb_allowed(&b,0x740,r,7)+jb_allowed(&b,0x7E0,q,8)+jb_allowed(&b,0x740,t,5);
    }
    assert(passed==1+(int)sizeof jb_pids);
    const uint8_t login[7]={0x15,0xC0,0,0x10,0,3,1};assert(!jb_allowed(&b,0x200,login,7));   // airbag, never
    puts("OK: bridge gate, engine, TP 2.0 faults, lost frames, second tester and packets (synthetic car)");
}
