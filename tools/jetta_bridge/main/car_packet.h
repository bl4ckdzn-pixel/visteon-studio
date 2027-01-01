// What the bridge tells the radio. 32 bytes, one direction only: the
// bridge has no way to receive an order. Shared by both ends.
#ifndef JETTA_CAR_PACKET_H
#define JETTA_CAR_PACKET_H
#include <stdint.h>
#include <string.h>
enum { CAR_PACKET=32, CAR_PACKET_CRC=30, CAR_FAULTS=4,
       CAR_USB_VENDOR=0x1209, CAR_USB_PRODUCT=0x0001 };   // pid.codes test id, private use only
enum { CAR_ENGINE=1, CAR_MODULE=2, CAR_CLIMATE=3 };
// Each bit of car_climate.has says that the car reported it, the same bit of on its value.
enum { CAR_AIR_AC=1, CAR_AIR_REAR=2, CAR_AIR_RECIRC=4, CAR_AIR_DEFROST=8, CAR_AIR_FAN=16 };
enum { CAR_HAS_MAP=1, CAR_HAS_COOLANT=2, CAR_HAS_LOAD=4, CAR_HAS_TORQUE=8 };
enum { CAR_GEARBOX, CAR_BRAKES, CAR_GATEWAY, CAR_MODULES };
enum { CAR_UNREAD, CAR_ANSWERED, CAR_SILENT, CAR_REFUSED,
       CAR_LAMPS };   // only warnings heard: faults = 1 ABS lamp or gearbox fault, 2 brake lamp
struct car_engine { uint8_t has,map_kpa,baro_kpa; int coolant; unsigned load10,rpm; int torque; };
struct car_module { uint8_t module,result,faults,stored; uint16_t code[CAR_FAULTS]; uint8_t status[CAR_FAULTS]; };

struct car_climate { uint8_t has,on,fan; };            // fan in % of full blower load

static inline uint16_t car_crc(const uint8_t *p,unsigned n) {
    uint16_t c=0xffff;
    while(n--){c^=(uint16_t)(*p++<<8);for(int i=0;i<8;i++)c=(uint16_t)(c&0x8000?c<<1^0x1021:c<<1);}
    return c;
}
static inline void car_seal(uint8_t *p,uint8_t type,uint16_t serial) {
    p[0]='J';p[1]='C';p[2]=1;p[3]=type;p[4]=(uint8_t)serial;p[5]=(uint8_t)(serial>>8);
    uint16_t c=car_crc(p,CAR_PACKET_CRC);
    p[30]=(uint8_t)c;p[31]=(uint8_t)(c>>8);
}
static inline int car_check(const uint8_t *p) {
    uint16_t c=car_crc(p,CAR_PACKET_CRC);
    return p[0]=='J' && p[1]=='C' && p[2]==1 && p[30]==(uint8_t)c && p[31]==(uint8_t)(c>>8)?p[3]:0;
}
static inline void car_pack_engine(uint8_t *p,const struct car_engine *e,uint16_t serial) {
    memset(p,0,CAR_PACKET);
    p[6]=e->has;p[7]=e->map_kpa;p[8]=e->baro_kpa;p[9]=(uint8_t)(e->coolant+40);
    p[10]=(uint8_t)e->load10;p[11]=(uint8_t)(e->load10>>8);p[12]=(uint8_t)e->rpm;p[13]=(uint8_t)(e->rpm>>8);
    p[14]=(uint8_t)e->torque;p[15]=(uint8_t)((unsigned)e->torque>>8);
    car_seal(p,CAR_ENGINE,serial);
}
static inline int car_unpack_engine(const uint8_t *p,struct car_engine *e) {
    if(car_check(p)!=CAR_ENGINE)return 0;
    memset(e,0,sizeof *e);
    e->has=p[6];e->map_kpa=p[7];e->baro_kpa=p[8];e->coolant=p[9]-40;
    e->load10=p[10]+256u*p[11];e->rpm=p[12]+256u*p[13];
    e->torque=(int16_t)(p[14]|p[15]<<8);
    return 1;
}
static inline void car_pack_climate(uint8_t *p,const struct car_climate *c,uint16_t serial) {
    memset(p,0,CAR_PACKET);
    p[6]=c->has;p[7]=c->on;p[8]=c->fan;
    car_seal(p,CAR_CLIMATE,serial);
}
static inline int car_unpack_climate(const uint8_t *p,struct car_climate *c) {
    if(car_check(p)!=CAR_CLIMATE || !p[6] || p[6]>31 || (p[7]&~p[6]) || p[8]>100)return 0;
    c->has=p[6];c->on=p[7];c->fan=p[8];
    return 1;
}
static inline void car_pack_module(uint8_t *p,const struct car_module *m,uint16_t serial) {
    memset(p,0,CAR_PACKET);
    p[6]=m->module;p[7]=m->result;p[8]=m->faults;p[9]=m->stored;
    for(int i=0;i<m->stored && i<CAR_FAULTS;i++){
        p[10+3*i]=(uint8_t)(m->code[i]>>8);p[11+3*i]=(uint8_t)m->code[i];p[12+3*i]=m->status[i];
    }
    car_seal(p,CAR_MODULE,serial);
}
static inline int car_unpack_module(const uint8_t *p,struct car_module *m) {
    if(car_check(p)!=CAR_MODULE || p[6]>=CAR_MODULES || p[7]<CAR_ANSWERED || p[7]>CAR_LAMPS ||
       p[9]>CAR_FAULTS || p[9]>p[8])return 0;
    memset(m,0,sizeof *m);
    m->module=p[6];m->result=p[7];m->faults=p[8];m->stored=p[9];
    for(int i=0;i<m->stored;i++){m->code[i]=(uint16_t)(p[10+3*i]<<8|p[11+3*i]);m->status[i]=p[12+3*i];}
    return 1;
}
#endif
