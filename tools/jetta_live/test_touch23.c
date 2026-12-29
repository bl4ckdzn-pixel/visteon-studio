#include <assert.h>
#include <stdio.h>
#include "touch23.h"

static const int identity[7]={1,0,0,0,1,0,1};
static const int calibrated[7]={775,-66330,53052216,-67001,-250,31844040,65536};

struct trace {
    struct Touch23 touch;
    const int *cal;
    int x,y;
};

static int event(struct trace *s,int type,int code,int value) {
    struct sample32 e={.type=type,.code=code,.value=value};
    return tap23(&s->touch,e,s->cal,&s->x,&s->y);
}

// Nothing before the release frame's final SYN_REPORT may dispatch a tap.
#define SEND(type,code,value) assert(event(&s,type,code,value)==0)
#define ABS(code,value) SEND(EV_ABS,code,value)
#define SYNC(code) SEND(EV_SYN,code,0)
#define REPORT() SYNC(SYN_REPORT)
#define TAP(px,py) do { \
    assert(event(&s,EV_SYN,SYN_REPORT,0)==1); \
    assert(s.x==(px) && s.y==(py)); \
} while(0)

static void protocol_a(void) {
    struct trace s={.cal=calibrated};
    // The raw Y coordinate is beyond 479. Bounds apply after calibration.
    ABS(ABS_MT_POSITION_X,100);
    ABS(ABS_MT_POSITION_Y,600);
    SYNC(SYN_MT_REPORT); REPORT();
    SYNC(SYN_MT_REPORT); TAP(203,381);
    // On the same spot the controller may omit both unchanged axes.
    SYNC(SYN_MT_REPORT); REPORT();
    SYNC(SYN_MT_REPORT); TAP(203,381);
    REPORT();
}

static void protocol_b(void) {
    struct trace s={.cal=identity};
    ABS(ABS_MT_SLOT,0);
    ABS(ABS_MT_TRACKING_ID,0);
    ABS(ABS_MT_POSITION_X,799);
    ABS(ABS_MT_POSITION_Y,479);
    REPORT();
    REPORT(); // No tracking ID release yet.
    ABS(ABS_MT_TRACKING_ID,-1);
    TAP(799,479);
    REPORT();
}

static void single_touch(void) {
    struct trace s={.cal=identity};
    SEND(EV_KEY,BTN_TOUCH,1);
    ABS(ABS_X,0); ABS(ABS_Y,0); REPORT();
    SEND(EV_KEY,BTN_TOUCH,0); TAP(0,0);
    REPORT();
}

static void drag(void) {
    struct trace s={.cal=identity};
    SEND(EV_KEY,BTN_TOUCH,1);
    ABS(ABS_X,100); ABS(ABS_Y,80); REPORT();
    ABS(ABS_X,112); REPORT();
    ABS(ABS_X,113); REPORT();
    ABS(ABS_X,100); REPORT(); // Returning to the start does not undo a drag.
    SEND(EV_KEY,BTN_TOUCH,0); REPORT();
    SEND(EV_KEY,BTN_TOUCH,1);
    ABS(ABS_X,40); ABS(ABS_Y,50); REPORT();
    ABS(ABS_Y,62); REPORT();
    ABS(ABS_Y,50); REPORT();
    SEND(EV_KEY,BTN_TOUCH,0); TAP(40,50);
    SEND(EV_KEY,BTN_TOUCH,1); ABS(ABS_X,40); ABS(ABS_Y,50); REPORT();
    ABS(ABS_X,110); SEND(EV_KEY,BTN_TOUCH,0); REPORT();
}

static void multiple_contacts(void) {
    struct trace s={.cal=identity};
    ABS(ABS_MT_POSITION_X,150); ABS(ABS_MT_POSITION_Y,100);
    SYNC(SYN_MT_REPORT);
    ABS(ABS_MT_POSITION_X,155); ABS(ABS_MT_POSITION_Y,105);
    SYNC(SYN_MT_REPORT); REPORT();
    SYNC(SYN_MT_REPORT); REPORT();

    s=(struct trace){.cal=identity};
    ABS(ABS_MT_SLOT,0); ABS(ABS_MT_TRACKING_ID,8);
    ABS(ABS_MT_POSITION_X,150); ABS(ABS_MT_POSITION_Y,100); REPORT();
    ABS(ABS_MT_SLOT,1); ABS(ABS_MT_TRACKING_ID,9);
    ABS(ABS_MT_POSITION_X,155); ABS(ABS_MT_POSITION_Y,105); REPORT();
    ABS(ABS_MT_TRACKING_ID,-1); REPORT();
    ABS(ABS_MT_SLOT,0); ABS(ABS_MT_TRACKING_ID,-1); REPORT();
}

static void invalid(int x,int y,const int cal[7]) {
    struct trace s={.cal=cal};
    SEND(EV_KEY,BTN_TOUCH,1);
    ABS(ABS_X,x); ABS(ABS_Y,y); REPORT();
    SEND(EV_KEY,BTN_TOUCH,0); REPORT();
}

static void incomplete(void) {
    struct trace s={.cal=identity};
    ABS(ABS_MT_POSITION_X,10); SYNC(SYN_MT_REPORT); REPORT();
    SYNC(SYN_MT_REPORT); REPORT();
    s=(struct trace){.cal=identity};
    SEND(EV_KEY,BTN_TOUCH,1);
    ABS(ABS_X,120); ABS(ABS_Y,100); REPORT();
    SYNC(SYN_DROPPED); REPORT();
    SEND(EV_KEY,BTN_TOUCH,0); REPORT();
    SEND(EV_KEY,BTN_TOUCH,1);
    ABS(ABS_X,300); ABS(ABS_Y,120); REPORT();
    SEND(EV_KEY,BTN_TOUCH,0); TAP(300,120);
}

int main(void) {
    protocol_a();
    protocol_b();
    single_touch();
    drag();
    multiple_contacts();
    invalid(-1,0,identity);
    invalid(0,-1,identity);
    invalid(800,200,identity);
    invalid(200,480,identity);
    invalid(100,120,(const int[7]){1,0,0,0,1,0,0});
    incomplete();
    puts("PASS touch: type A/B, BTN_TOUCH, calibration, drag, multi-touch, bounds, dropped events");
}
