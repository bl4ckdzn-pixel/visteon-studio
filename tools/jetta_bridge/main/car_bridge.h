// Read-only diagnosis of the Jetta: OBD mode 01 with the engine and VW TP 2.0
// with KWP2000 for gearbox, brakes and gateway. Portable C, no hardware here.
// Frame format: https://jazdw.net/tp20 and the TP 2.0 client of jetta-diag.
//
// Every frame passes through jb_allowed(). It knows a closed list: there is
// no coding, login, reset, actuator test, clearing of faults or session change.
#ifndef JETTA_CAR_BRIDGE_H
#define JETTA_CAR_BRIDGE_H
#include "car_packet.h"

struct jb_port {
    void *ctx;
    int (*send)(void *ctx,unsigned id,const uint8_t *data,unsigned size);      // 1 = accepted by the controller
    int (*receive)(void *ctx,unsigned *id,uint8_t data[8],unsigned timeout_ms); // size, or -1 when time is over
    uint32_t (*clock)(void *ctx);                                               // milliseconds
};
struct jb_link { unsigned tx,rx; uint8_t tx_serial,rx_serial; int open; };
struct jb_bridge { struct jb_port port; int foreign; struct jb_link link; };

static const uint8_t jb_parameters[5]={0x0F,0x8A,0xFF,0x32,0xFF};
static const uint8_t jb_modules[CAR_MODULES]={0x02,0x03,0x1F};     // gearbox, brakes, gateway
static const uint8_t jb_faults[4]={0x18,0x02,0xFF,0x00};           // readDTCByStatus, all groups
static const uint8_t jb_pids[]={0x0B,0x33,0x0C,0x43,0x05,0x0D};

static int jb_allowed(const struct jb_bridge *b,unsigned id,const uint8_t *d,unsigned n) {
    if(id==0x7E0) {
        if(n!=8 || d[0]!=2 || d[1]!=1)return 0;
        for(unsigned i=0;i<sizeof jb_pids;i++)if(d[2]==jb_pids[i])return 1;
        return 0;
    }
    if(id==0x200) {
        static const uint8_t setup[6]={0xC0,0x00,0x10,0x00,0x03,0x01};
        return n==7 && (d[0]==jb_modules[0] || d[0]==jb_modules[1] || d[0]==jb_modules[2]) && !memcmp(d+1,setup,6);
    }
    if(!b->link.open || id!=b->link.tx || id<0x740 || id>0x75F || !n)return 0;
    if(d[0]==0xA0 || d[0]==0xA1)return n==6 && !memcmp(d+1,jb_parameters,5);
    if(d[0]==0xA3 || d[0]==0xA8 || (d[0]&0xF0)==0xB0)return n==1;
    return (d[0]&0xF0)==0x10 && n==7 && d[1]==0 && d[2]==4 && !memcmp(d+3,jb_faults,4);
}
static int jb_send(struct jb_bridge *b,unsigned id,const uint8_t *d,unsigned n) {
    return !b->foreign && jb_allowed(b,id,d,n) && b->port.send(b->port.ctx,id,d,n);
}
// Another tester has priority: from its first frame on, the bridge is mute.
static int jb_receive(struct jb_bridge *b,unsigned *id,uint8_t d[8],unsigned timeout) {
    int n=b->port.receive(b->port.ctx,id,d,timeout);
    if(n>=0 && (*id==0x200 || *id==0x700 || *id==0x7DF || (*id>=0x7E0 && *id<=0x7E7) ||
                (*id>=0x740 && *id<=0x75F && b->link.open && *id==b->link.tx)))b->foreign=1;
    return n;
}
static int jb_wait(struct jb_bridge *b,unsigned want,uint8_t d[8],unsigned timeout) {
    uint32_t start=b->port.clock(b->port.ctx);
    for(;;) {
        uint32_t used=b->port.clock(b->port.ctx)-start;
        unsigned id=0;
        if(used>=timeout || b->foreign)return -1;
        int n=jb_receive(b,&id,d,timeout-used);
        if(n>=0 && id==want)return n;
    }
}

// One value of mode 01. Returns the number of data bytes, 0 = no answer.
static int jb_pid(struct jb_bridge *b,uint8_t pid,uint8_t out[4]) {
    const uint8_t ask[8]={2,1,pid,0x55,0x55,0x55,0x55,0x55};
    uint8_t d[8];
    if(!jb_send(b,0x7E0,ask,8))return 0;
    int n=jb_wait(b,0x7E8,d,150);
    if(n<4 || d[0]<3 || d[0]>6 || d[0]>=n || d[1]!=0x41 || d[2]!=pid)return 0;
    memcpy(out,d+3,(size_t)d[0]-2);
    return d[0]-2;
}
static void jb_engine(struct jb_bridge *b,struct car_engine *e) {
    uint8_t v[4];
    int baro=e->baro_kpa,coolant=e->coolant,cool=e->has&CAR_HAS_COOLANT;
    static uint8_t turn;
    memset(e,0,sizeof *e);
    int map=jb_pid(b,0x0B,v)==1?v[0]:0;
    if(jb_pid(b,0x0C,v)==2)e->rpm=(v[0]*256u+v[1])/4;
    if(jb_pid(b,0x43,v)==2 && e->rpm){e->load10=(v[0]*256u+v[1])*1000/255;e->has|=CAR_HAS_LOAD;}
    if(!baro || turn%32==0)baro=jb_pid(b,0x33,v)==1?v[0]:0;
    if(turn++%8==0){cool=jb_pid(b,0x05,v)==1;coolant=cool?v[0]-40:0;}
    // 255 is the end of the scale, not a pressure.
    if(map && map<255 && baro>=60 && baro<=110){e->map_kpa=(uint8_t)map;e->has|=CAR_HAS_MAP;}
    e->baro_kpa=(uint8_t)baro;
    if(cool){e->coolant=coolant;e->has|=CAR_HAS_COOLANT;}
}
// Modules are asked only while the car stands still.
static int jb_standing(struct jb_bridge *b) {
    uint8_t v[4];
    return jb_pid(b,0x0D,v)==1 && v[0]==0;
}

static void jb_close(struct jb_bridge *b) {
    const uint8_t bye=0xA8;
    if(b->link.open)jb_send(b,b->link.tx,&bye,1);
    b->link.open=0;
}
static int jb_open(struct jb_bridge *b,uint8_t module) {
    const uint8_t setup[7]={module,0xC0,0x00,0x10,0x00,0x03,0x01};
    uint8_t d[8],p[6]={0xA0};
    memcpy(p+1,jb_parameters,5);
    memset(&b->link,0,sizeof b->link);
    if(!jb_send(b,0x200,setup,7))return CAR_SILENT;
    int n=jb_wait(b,0x200u+module,d,400);
    if(n<7)return CAR_SILENT;
    if(d[1]!=0xD0)return CAR_REFUSED;
    b->link.rx=(d[3]&0x0Fu)<<8|d[2];
    b->link.tx=(d[5]&0x0Fu)<<8|d[4];
    if(b->link.tx<0x740 || b->link.tx>0x75F || b->link.rx!=0x300)return CAR_REFUSED;
    b->link.open=1;
    if(!jb_send(b,b->link.tx,p,6) || jb_wait(b,0x300,d,400)<1 || d[0]!=0xA1){jb_close(b);return CAR_SILENT;}
    return CAR_ANSWERED;
}
// Sends the only request there is and collects its answer. Size or -1.
static int jb_ask(struct jb_bridge *b,uint8_t *out,unsigned room) {
    uint8_t request[7]={0x10,0,4},d[8],ack;
    uint8_t whole[260];
    unsigned have=0;
    int acked=0,sent=0;
    uint32_t start=b->port.clock(b->port.ctx);
    memcpy(request+3,jb_faults,4);
    request[0]=(uint8_t)(0x10|b->link.tx_serial);
    if(!jb_send(b,b->link.tx,request,7))return -1;
    while(b->port.clock(b->port.ctx)-start<6000 && !b->foreign) {
        int n=jb_wait(b,b->link.rx,d,300);
        if(n<1) {
            if(acked){ack=0xA3;if(!jb_send(b,b->link.tx,&ack,1))return -1;}
            else if(++sent>2 || !jb_send(b,b->link.tx,request,7))return -1;
            continue;
        }
        const uint8_t op=d[0]>>4,serial=d[0]&15;
        if(op==0xB){if(serial==((b->link.tx_serial+1)&15)){acked=1;b->link.tx_serial=serial;}continue;}
        if(d[0]==0xA8){b->link.open=0;return -1;}
        if(d[0]==0xA3){uint8_t p[6]={0xA1};memcpy(p+1,jb_parameters,5);jb_send(b,b->link.tx,p,6);continue;}
        if(op>3)continue;
        if(serial!=b->link.rx_serial) {
            if(((b->link.rx_serial-serial)&15)>8)return -1;      // a frame is missing
            if(op<2){ack=(uint8_t)(0xB0|b->link.rx_serial);jb_send(b,b->link.tx,&ack,1);}
            continue;
        }
        if(!acked){acked=1;b->link.tx_serial=(uint8_t)((b->link.tx_serial+1)&15);}
        if(have+(unsigned)n-1>sizeof whole)return -1;
        memcpy(whole+have,d+1,(size_t)n-1);have+=(unsigned)n-1;
        b->link.rx_serial=(uint8_t)((serial+1)&15);
        if(op<2){ack=(uint8_t)(0xB0|b->link.rx_serial);if(!jb_send(b,b->link.tx,&ack,1))return -1;}
        if(!(op&1))continue;
        if(have<2)return -1;
        unsigned size=(whole[0]&0x7Fu)<<8|whole[1];
        if(!size || size>have-2 || size>room)return -1;
        have=0;
        if(size==3 && whole[2]==0x7F && whole[4]==0x78)continue; // answer pending
        memcpy(out,whole+2,size);
        return (int)size;
    }
    return -1;
}
static void jb_module(struct jb_bridge *b,int which,struct car_module *m) {
    uint8_t a[256];
    memset(m,0,sizeof *m);
    m->module=(uint8_t)which;
    m->result=(uint8_t)jb_open(b,jb_modules[which]);
    if(m->result!=CAR_ANSWERED)return;
    int n=jb_ask(b,a,sizeof a);
    jb_close(b);
    if(n<0){m->result=CAR_SILENT;return;}
    // 58 [count] then code high, code low, status. Anything else is no reading.
    if(n<2 || a[0]!=0x58 || n!=2+3*a[1]){m->result=CAR_REFUSED;return;}
    m->faults=a[1];
    for(int i=0;i<a[1] && i<CAR_FAULTS;i++){
        m->code[i]=(uint16_t)(a[2+3*i]<<8|a[3+3*i]);m->status[i]=a[4+3*i];m->stored++;
    }
}
#endif
