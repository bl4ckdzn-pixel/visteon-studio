#pragma once
#include <linux/input.h>
#include <stdint.h>

// ARM 3.0 kernel layout, independent of the libc time_t size.
struct sample32 { int32_t sec,usec; uint16_t type,code; int32_t value; };
struct JettaTouch { int x, y, known, changed, packet, pressed; };

// This QEMU bridge sends exactly one press and one release per tap, no
// motion events. The Atmel driver omits unchanged axes, including BOTH
// coordinates for a second tap in the same spot. Keep the previous values.
static int jettaPress(struct JettaTouch *t, struct sample32 e){
 if(e.type==EV_ABS){
  if(e.code==ABS_MT_POSITION_X){t->x=e.value;t->changed|=1;}
  if(e.code==ABS_MT_POSITION_Y){t->y=e.value;t->changed|=2;}
 }
 if(e.type!=EV_SYN)return 0;
 if(e.code==SYN_DROPPED){*t=(struct JettaTouch){0};return 0;}
 if(e.code==SYN_MT_REPORT)t->packet=1;
 if(e.code!=SYN_REPORT||!t->packet)return 0;
 t->packet=0;
 t->known|=t->changed;
 t->pressed=t->changed||!t->pressed;
 t->changed=0;
 return t->pressed&&t->known==3;
}
