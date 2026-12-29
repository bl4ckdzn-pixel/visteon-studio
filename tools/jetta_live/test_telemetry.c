#define JETTA_OBD_REPLAY
#include "telemetry.h"
#include <assert.h>
#include <stdio.h>

static void expect_missing(void){
    double v;
    int seconds;
    for (int i=0;i<10;i++) assert(!car_read_dial(i,&v));
    assert(!car_clock(&seconds) && !car_outside(&v));
}
int main(void){
    double v;
    int sec;
    expect_missing();
    struct live s={0};
    car_use_vmf(&s,1,0);assert(!car_sampled);
    uint8_t oil[37]={2,[20]=198,[24]=11,[26]=1,[27]=2,[28]=0xdb,[32]=141};
    assert(consume_vmf(&s,oil,sizeof oil,0));
    car_use_vmf(&s,1,0);expect_missing();
    oil[28]=0xdd;oil[32]=0;
    assert(consume_vmf(&s,oil,sizeof oil,0));
    car_use_vmf(&s,1,0);assert(car_read_dial(CAR_OIL,&v) && v==81);
    car_use_vmf(&s,1,3000);expect_missing();
    oil[32]=1;
    assert(consume_vmf(&s,oil,sizeof oil,1));
    car_use_vmf(&s,1,1);expect_missing();
    oil[32]=0;
    assert(consume_vmf(&s,oil,sizeof oil,2));
    oil[28]=0xdb;oil[32]=255;
    assert(consume_vmf(&s,oil,sizeof oil,2));
    car_use_vmf(&s,1,2);expect_missing();
    s=(struct live){0};
    accept(&s,VOLTS100,1420,500,2000,0,10);
    car_use_vmf(&s,1,0);assert(car_sampled);
    car_use_vmf(&s,1,10);assert(!car_sampled);
    uint8_t msg[30]={2};
    msg[20]=162;msg[24]=4;msg[28]=0x0c;msg[29]=0x80;
    assert(consume_vmf(&s,msg,sizeof msg,0));
    msg[21]=5;msg[27]=78;msg[28]=0;msg[29]=0;
    assert(consume_vmf(&s,msg,sizeof msg,0));
    accept(&s,CLOCK_SECONDS,0,0,86399,0,10000);
    car_use_vmf(&s,1,0);
    assert(car_read_dial(7,&v) && v==0);
    assert(car_read_dial(3,&v) && v==800);
    assert(car_outside(&v) && v==-11);
    assert(car_clock(&sec) && sec==0);
    assert(!car_read_dial(5,&v) && !car_read_dial(0,&v));
    car_use_vmf(&s,1,2500);
    assert(!car_read_dial(7,&v) && !car_read_dial(3,&v) && car_outside(&v));
    car_use_vmf(&s,1,30000);expect_missing();assert(!car_sampled);
    car_use_vmf(&s,0,100);expect_missing();
    accept(&s,POWER_MODE,2,0,9,0,1000);
    car_use_vmf(&s,1,200);expect_missing();
    accept(&s,POWER_MODE,6,0,9,0,1000);
    car_use_vmf(&s,1,200);assert(car_read_dial(CAR_RPM,&v)&&v==800);
    car_use_obd(0,790,36,91,11,29,95);
    assert(car_read_dial(0,&v) && fabs(v+.66)<.00001);
    assert(car_read_dial(8,&v) && v==11);
    assert(car_read_dial(4,&v) && v==91);
    assert(!car_clock(&sec));
    car_use_obd(-1,INFINITY,999,NAN,101,48,NAN);
    expect_missing();
    car_use_vmf(NULL,1,0);expect_missing();
    assert(!car_read_dial(-1,&v) && !car_read_dial(10,&v));
    puts("PASS VMF snapshot, standby, disconnect, expiry, zero, negative pressure, missing inputs");
    // Optional offline trace from replay.py. Never subscribe to hardware.
    double speed,rpm,temp,coolant,load,map,baro,relative;
    unsigned count=0;
    int n;
    while((n=scanf("%lf %lf %lf %lf %lf %lf %lf %lf",&speed,&rpm,&temp,&coolant,
                   &load,&map,&baro,&relative))!=EOF){
        assert(n==8);
        car_use_obd(speed,rpm,temp,coolant,load,map,baro);
        double expected[]={relative,NAN,NAN,rpm,coolant,NAN,NAN,speed,load,NAN};
        for(int i=0;i<10;i++){
            int ok=car_read_dial(i,&v);
            assert(ok==isfinite(expected[i]));
            if(ok) assert(fabs(v-expected[i])<.0001);
        }
        assert(car_outside(&v)==isfinite(temp));
        if(isfinite(temp)) assert(v==temp);
        count++;
    }
    printf("Replay snapshots checked: %u\n",count);
}
