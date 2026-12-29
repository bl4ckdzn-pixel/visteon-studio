#include <assert.h>
#include <stdio.h>
#include "exlap23.h"

#define OBJ(u,t,n,v) "<Dat url='" u "'><" t " name='" n "' val='" v "'/></Dat>"
#define ENGINE(u,v) OBJ(u,"Abs",u,v)
#define FUEL(v,state,unit) "<Dat url='cycleConsumptionPrimary'><Abs name='value' val='" v "'/>" \
    "<Enm name='state' val='" state "'/><Enm name='unit' val='" unit "'/></Dat>"

static void check(const char *src,int id,int valid,double expected) {
    struct ex_parse23 p;
    double v=0;
    int ok=ex_read23(&p,src,strlen(src));
    assert(ok==(id>=0));
    if(!ok)return;
    assert(p.id==id && ex_value23(&p,&v)==valid);
    if(valid)assert(v>=expected-1e-6 && v<=expected+1e-6);
}

int main(void) {
    check(ENGINE("currentOutputPower","125.75"),EX_KW,1,125.75);
    check(ENGINE("currentTorque","-30"),EX_NM,1,-30);
    check(ENGINE("currentOutputPower","NaN"),EX_KW,0,0);
    check(ENGINE("currentOutputPower","125,2"),EX_KW,0,0);
    check(ENGINE("absChargingAirPressure","0"),EX_BAR,0,0);
    check(ENGINE("absChargingAirPressure","1.21"),EX_BAR,1,1.21);
    check(ENGINE("absChargingAirPressure",".9"),EX_BAR,1,.9);
    check(ENGINE("absChargingAirPressure","."),EX_BAR,0,0);
    check(OBJ("relChargingAirPressure","Rel","relChargingAirPressure","0"),EX_PERCENT,1,0);
    check(OBJ("relChargingAirPressure","Rel","relChargingAirPressure","101"),EX_PERCENT,0,0);
    check(ENGINE("relChargingAirPressure","1"),-1,0,0);
    check("<Dat url='currentTorque'><Abs name='currentTorque' state='error'/></Dat>",EX_NM,0,0);
    check(FUEL("7.9","valid","l/100km"),EX_REFUEL,1,100./7.9);
    check(FUEL("7.9","valid","km/l"),EX_REFUEL,1,7.9);
    check(FUEL("0","valid","l/100km"),EX_REFUEL,0,0);
    check(FUEL("7.9","noData","l/100km"),EX_REFUEL,0,0);
    check(FUEL("7.9","valid","mpg"),EX_REFUEL,0,0);
    check(OBJ("seatHeater_zone1","Abs","level","1"),EX_LEFT,0,0);
    check("<Dat url='seatHeater_zone2'><Abs name='level' val='1.5'/>"
          "<Enm name='state' val='on'/></Dat>",EX_RIGHT,0,0);
    check(ENGINE("notAReading","1"),-1,0,0);
    check("<Dat/>",-1,0,0);
    check("<Dat url='currentTorque'><Abs name='currentTorque' val='1'/>"
          "<Abs name='currentTorque' val='2'/></Dat>",-1,0,0);
    check("<!DOCTYPE Dat>" ENGINE("currentTorque","10"),-1,0,0);
    check(ENGINE("currentTorque","&#49;"),-1,0,0);
    check(ENGINE("currentTorque","1") ENGINE("currentTorque","2"),-1,0,0);
    char buf[520]={0};
    struct ex_parse23 p;
    assert(!ex_read23(&p,buf,sizeof buf) && !ex_read23(&p,buf,1));
    struct ex_sample23 s={.time=10,.valid=1};
    assert(!ex_fresh23(&s,EX_BAR,9) && ex_fresh23(&s,EX_BAR,1009));
    assert(!ex_fresh23(&s,EX_BAR,1010) && !ex_fresh23(&s,EX_REFUEL,10010));
    puts("EXLAP types, error states, malformed input, units and expiry OK");

    // Optional replay of Dat elements from the eight public MQB recordings
    // referenced in TELEMETRIA-5532.md. No envelope, session or car identifiers.
    unsigned count[EX_COUNT]={0},total=0,usable=0;
    while(fgets(buf,sizeof buf,stdin)){
        assert(ex_read23(&p,buf,strlen(buf)));
        double v=0;
        int valid=ex_value23(&p,&v);
        assert(valid==(p.id!=EX_KW && p.id!=EX_NM && p.id!=EX_BAR));
        if(p.id==EX_REFUEL)assert(v>12.65 && v<12.66);
        if(p.id==EX_COOLANT)assert(v==90);
        if(p.id==EX_LEFT || p.id==EX_RIGHT)assert(v==0 && !strcmp(p.state,"off"));
        if(p.id==EX_PERCENT)assert(v==0);
        count[p.id]++;
        total++;usable+=valid;
    }
    assert(!ferror(stdin));
    if(total){
        for(int i=0;i<EX_COUNT;i++)assert(count[i]==(unsigned)(i==EX_BAR || i==EX_PERCENT?11:1));
        printf("MQB reference: %u parsed, %u valid before seat calibration, %u unavailable\n",
               total,usable,total-usable);
    }
    return 0;
}
