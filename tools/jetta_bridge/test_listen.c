// Synthetic frames for the listener. No hardware, no recorded data.
#include "main/car_listen.h"
#include <assert.h>
#include <stdio.h>
static struct jl_listener l;
static uint32_t now;
static int frame(unsigned id,uint8_t a,uint8_t b,uint8_t c,uint8_t d,uint8_t e,uint8_t f,uint8_t g){
    const uint8_t p[8]={a,b,c,d,e,f,g,0};return jl_frame(&l,now,id,p,8);
}
static void engine(uint8_t inner,uint8_t loss,unsigned rpm){frame(0x280,0,inner,(uint8_t)(rpm*4),(uint8_t)(rpm*4>>8),0,0,loss);}
int main(void){
    struct car_engine e,u;struct car_module m,v;uint8_t p[CAR_PACKET];int learnt=0;
    now=0xfffff000u;                                             // across the wrap of the clock
    assert(!jl_engine(&l,now,&e) && !jl_module(&l,now,CAR_BRAKES,&m) && !jl_module(&l,now,CAR_GEARBOX,&m));
    engine(200,20,3000);frame(0x588,0,0,0,0,180,0,0);
    assert(jl_engine(&l,now,&e) && !e.has && e.rpm==3000);       // no maximum, no atmosphere yet
    for(int i=0;i<=60;i++,now+=100){engine(0,0,0);learnt+=frame(0x588,0,0,0,0,(uint8_t)(i<10?160:93),0,0);}
    assert(learnt==1 && l.baro==93);
    frame(0x480,40|0x40,0,0,0,0,0,0);assert(!(l.seen&JL_MAX));   // another page of the same frame
    engine(200,20,3000);frame(0x480,40,0,0,0,0,0,0);frame(0x588,0,0,0,0,180,0,0);
    assert(jl_engine(&l,now,&e) && e.has==(CAR_HAS_MAP|CAR_HAS_TORQUE) && e.map_kpa==180 && e.baro_kpa==93 && e.torque==280);
    car_pack_engine(p,&e,3);assert(car_unpack_engine(p,&u) && !memcmp(&e,&u,sizeof e));
    engine(10,30,2000);assert(jl_engine(&l,now,&e) && e.torque==-31);   // overrun
    car_pack_engine(p,&e,4);assert(car_unpack_engine(p,&u) && u.torque==-31);
    engine(255,20,2000);assert(jl_engine(&l,now,&e) && !(e.has&CAR_HAS_TORQUE));
    frame(0x280,0x80,200,0,0x2E,0,0,20);assert(jl_engine(&l,now,&e) && !(e.has&CAR_HAS_TORQUE));
    frame(0x588,0,0,0,0,255,0,0);assert(jl_engine(&l,now,&e) && !(e.has&CAR_HAS_MAP));
    now+=JL_FRESH;assert(!jl_engine(&l,now,&e));
    frame(0x440,0,0,0,0,0,0,0);assert(jl_module(&l,now,CAR_GEARBOX,&m) && !m.faults && m.result==CAR_LAMPS);
    frame(0x440,0,0,0,0,0,0,0x80);assert(jl_module(&l,now,CAR_GEARBOX,&m) && m.faults==1);
    car_pack_module(p,&m,5);assert(car_unpack_module(p,&v) && !memcmp(&m,&v,sizeof m));
    frame(0x1A0,0,1,0,0,0,0,0);assert(!jl_module(&l,now,CAR_BRAKES,&m));                  // bulb check
    for(int i=0;i<=50;i++,now+=100)frame(0x1A0,0,5,0,0,0,0,0);
    assert(jl_module(&l,now,CAR_BRAKES,&m) && m.faults==3);
    frame(0x1A0,0,2,0,0,0,0,0);assert(jl_module(&l,now,CAR_BRAKES,&m) && !m.faults);      // ESP lamp is no fault
    now+=JL_FRESH;assert(!jl_module(&l,now,CAR_BRAKES,&m) && !jl_module(&l,now,CAR_GATEWAY,&m));
    struct car_climate c,d;
    assert(!jl_climate(&l,now,&c));
    frame(0x5E0,0,0,0,0,125,0,2);                                                        // A/C button, half blower
    assert(jl_climate(&l,now,&c) && c.has==(CAR_AIR_AC|CAR_AIR_REAR|CAR_AIR_FAN) && c.on==(CAR_AIR_AC|CAR_AIR_FAN) && c.fan==50);
    car_pack_climate(p,&c,6);assert(car_unpack_climate(p,&d) && !memcmp(&c,&d,sizeof c) && !car_unpack_engine(p,&u));
    p[8]=101;car_seal(p,CAR_CLIMATE,7);assert(!car_unpack_climate(p,&d));
    frame(0x3E1,4,0,0,0,255,0,0);                                                        // rear window, no blower value
    assert(jl_climate(&l,now,&c) && c.has==(CAR_AIR_AC|CAR_AIR_REAR) && c.on==CAR_AIR_REAR);
    const uint8_t flap[7]={1};jl_frame(&l,now,0x5E1,flap,7);
    assert(jl_climate(&l,now,&c) && c.has==15 && c.on==(CAR_AIR_REAR|CAR_AIR_RECIRC));
    now+=JL_AIR;assert(!jl_climate(&l,now,&c));
    uint8_t s[7]={0};struct jl_listener before=l;jl_frame(&l,now,0x280,s,7);assert(!memcmp(&before,&l,sizeof l));
    puts("OK: passive torque, boost, gearbox and brake warnings (synthetic frames)");
}
