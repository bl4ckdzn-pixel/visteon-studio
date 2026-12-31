/* Offline, no vehicle I/O. Fixture license is in fixtures/LICENSE.txt. */
#include "klima33.h"
#include <assert.h>
#include <stdio.h>

// Replay the captured list after a valid baseline. Timing, A/C OFF and
// incompatible profiles here are synthetic tests, not vehicle readings.
static void check_list(struct klima33 baseline,const uint8_t *head,const uint8_t *tail) {
    const uint8_t ac_off[]={0x40,0x71,0};
    struct ui23_climate event;
    uint64_t t=baseline.last_ms+1;
    struct klima33 m=baseline;
    assert(!klima33_rx(&m,t,0x6db,head,8,NULL,&event));
    assert(!klima33_rx(&m,t+50,0x6db,tail,5,NULL,&event));
    assert(klima33_rx(&m,t+51,0x6db,ac_off,3,NULL,&event) && event.event==UI23_AC);
    assert(!event.ac && klima33_active(&m,t+51).fan==2);
    for(int i=0;i<8;i++) {
        uint8_t first[8],last[5];
        memcpy(first,head,8);
        memcpy(last,tail,5);
        if(i<4)first[4+i]^=1;
        else last[1+i-4]^=1;
        m=baseline;
        assert(!klima33_rx(&m,t,0x6db,first,8,NULL,&event));
        assert(!klima33_rx(&m,t+50,0x6db,last,5,NULL,&event) && !m.ready);
        assert(!klima33_rx(&m,t+51,0x6db,ac_off,3,NULL,&event));
        // Even a subsequent matching list cannot restore a lost baseline.
        assert(!klima33_rx(&m,t+52,0x6db,head,8,NULL,&event));
        assert(!klima33_rx(&m,t+53,0x6db,tail,5,NULL,&event) && !m.ready);
    }
    m=baseline;
    assert(!klima33_rx(&m,t,0x6db,head,8,NULL,&event));
    assert(!klima33_rx(&m,t+251,0x6db,tail,5,NULL,&event) && !m.ready);
    m=baseline;
    assert(!klima33_rx(&m,t,0x6db,head,8,NULL,&event));
    assert(!klima33_rx(&m,t+1,0x6db,ac_off,3,NULL,&event) && !m.ready);
    const uint8_t wrong_df[]={0x30,0x42,3,0,1,0,3,4};
    m=baseline;
    assert(!klima33_rx(&m,t,0x6db,wrong_df,8,NULL,&event) && !m.ready);
}

int main(void) {
    struct klima33 r={0}, started={0};
    // Join after the startup snapshot. Each additional reader omits one
    // required response from the recorded periodic cycle (frames 52..77).
    const unsigned omit[]={52,53,54,62,65,68,70,73,75,76,77};
    struct klima33 late={0},missing[sizeof omit/sizeof *omit]={0};
    struct klima33 interrupted={0},duplicate={0},expired={0};
    struct ui23_climate change;
    unsigned count=0,shown=0,ac=0,fan=0,lists=0;
    uint8_t head[8]={0},tail[5]={0};
    char line[96];
    while(fgets(line,sizeof line,stdin)) {
        unsigned sec,us,id;
        uint8_t d[8];
        int n=sscanf(line,"%u.%u 1R11 %x %hhx %hhx %hhx %hhx %hhx %hhx %hhx %hhx",
                     &sec,&us,&id,d,d+1,d+2,d+3,d+4,d+5,d+6,d+7)-3;
        assert(id==0x6db && n>=2);
        uint64_t ms=sec*1000+us/1000;
        count++;
        if(count>=52) {
            assert(!klima33_rx(&late,ms,id,d,n,NULL,&change));
            assert(late.ready==(count>=77));
            for(unsigned i=0;i<sizeof omit/sizeof *omit;i++) {
                if(count!=omit[i])assert(!klima33_rx(&missing[i],ms,id,d,n,NULL,&change));
                assert(!missing[i].ready);
            }
            // Mutate the periodic cycle in isolated copies only. Reject
            // an actual change during acquisition, a duplicate field and
            // a cycle stretched beyond the observed period without gaps.
            const uint8_t fan[]={0x40,0x5c,3};
            if(count==70)assert(!klima33_rx(&interrupted,ms,id,fan,3,NULL,&change));
            assert(!klima33_rx(&interrupted,ms,id,d,n,NULL,&change) && !interrupted.ready);
            if(count==68)assert(!klima33_rx(&duplicate,ms,id,d,n,NULL,&change));
            assert(!klima33_rx(&duplicate,ms,id,d,n,NULL,&change) && !duplicate.ready);
            assert(!klima33_rx(&expired,ms+100*(count-52),id,d,n,NULL,&change) && !expired.ready);
        }
        if(klima33_rx(&r,ms,id,d,n,NULL,&change)) {
            shown++;
            if(change.event==UI23_AC) {
                assert(ms==12762 && change.ac==1);
                ac++;
            } else {
                assert(change.event==UI23_FAN && change.fan==fan+1);
                struct ui23_climate flags=klima33_active(&r,ms);
                assert(flags.ac && flags.fan==change.fan && !flags.rear && !flags.flow);
                assert(!flags.temp2[0] && !flags.temp2[1]);
                assert(ms==(fan?22416:21777));
                fan++;
            }
        }
        if(d[0]==0x80 && n==8 && d[3]==0x41)started=r;
        if(d[0]==0x80 && n==8 && d[3]==0x43)memcpy(head,d,8);
        if(d[0]==0xc0 && n==5 && head[0]){
            memcpy(tail,d,5);
            lists++;
        }
        if(d[0]==0xc7) {
            assert(r.ready && !shown && !r.status[K33_SEAT1] && !r.status[K33_SEAT2]);
            assert(!r.status[K33_AC] && !r.status[K33_FAN1] && !r.status[K33_FAN2]);
        }
    }
    assert(count==90 && shown==3 && ac==1 && fan==2 && r.ready);
    assert(!memcmp(late.status,r.status,sizeof r.status));
    assert(late.status[K33_AC]==1 && late.status[K33_FAN1]==2 && late.status[K33_FAN2]==2);
    check_list(late,head,tail);
    assert(lists==3);
    check_list(r,head,tail);
    assert(started.used==4 && !started.ready);
    const uint8_t seq1[]={0xc1,0,0,0,0,0,0,0},seq0[]={0xc0,3,3,8,0,0x38,7,0x43};
    struct klima33 m=started;
    assert(!klima33_rx(&m,m.last_ms+10,0x6db,seq1,8,NULL,&change) && !m.used);
    m=started;
    assert(!klima33_rx(&m,m.last_ms+251,0x6db,seq0,8,NULL,&change) && !m.used);
    m=started;
    assert(!klima33_rx(&m,m.last_ms+1,0x6db,seq0,7,NULL,&change) && !m.used);
    m=r;m.block[9]^=1;m.ready=0;
    assert(!klima33_snapshot(&m) && !m.ready);
    // Synthetic events below. Different wire codes per seat. Never assign
    // these codes to a car from a trace where both heaters stayed off.
    const struct ui23_heat_codes map={2,{{0,2,4,6},{0,1,3,5}}};
    const uint8_t driver[]={0x40,0x65,6},passenger[]={0x40,0x5f,3};
    uint64_t t=r.last_ms;
    assert(!klima33_rx(&r,t+1,0x6da,driver,3,&map,&change));
    assert(!klima33_rx(&r,t-1,0x6db,driver,3,&map,&change));
    m=r;
    assert(!klima33_rx(&m,t+1,0x6db,driver,3,NULL,&change));
    assert(klima33_rx(&r,t+1,0x6db,driver,3,&map,&change));
    assert(change.event==UI23_SEAT_L && change.heat[0]==3 && !change.heat[1]);
    assert(!change.ac && !change.fan); // Keep seat events independent.
    assert(!klima33_rx(&r,t+2,0x6db,driver,3,&map,&change));
    assert(klima33_rx(&r,t+3,0x6db,passenger,3,&map,&change));
    assert(change.event==UI23_SEAT_R && change.heat[0]==3 && change.heat[1]==2);
    const uint8_t off[]={0x40,0x65,0},unknown[]={0x40,0x65,255};
    assert(klima33_rx(&r,t+4,0x6db,off,3,&map,&change) && !change.heat[0]);
    assert(!klima33_rx(&r,t+5,0x6db,unknown,3,&map,&change));
    const uint8_t suppress[]={0x40,0x6f,1},rear[]={0x40,0x58,1},glass[]={0x40,0x6e,1};
    assert(klima33_rx(&r,t+6,0x6db,glass,3,&map,&change) && change.event==UI23_GLASS);
    m=r;
    assert(klima33_rx(&m,t+7,0x6db,rear,3,&map,&change) && change.event==UI23_REAR);
    struct ui23_climate flags=klima33_active(&m,t+7);
    assert(flags.ac && flags.flow==4 && flags.rear && flags.fan==2);
    const uint8_t bad_ac[]={0x40,0x71,255},one_fan[]={0x40,0x5c,3},no_glass[]={0x40,0x6e,0};
    assert(!klima33_rx(&m,t+8,0x6db,bad_ac,3,&map,&change));
    assert(!klima33_rx(&m,t+9,0x6db,one_fan,3,&map,&change));
    assert(klima33_rx(&m,t+10,0x6db,no_glass,3,&map,&change));
    assert(change.event==UI23_GLASS && !change.flow);
    flags=klima33_active(&m,t+10);
    assert(!flags.flow && flags.rear && !flags.ac && !flags.fan);
    // An ordinary periodic packet drops its icon without an action message.
    const uint8_t rear_periodic[]={0x30,0x58,0};
    assert(!klima33_rx(&m,t+11,0x6db,rear_periodic,3,&map,&change));
    assert(!klima33_active(&m,t+11).rear && change.event==UI23_GLASS);
    assert(klima33_active(&r,t+6).ac && !klima33_active(&r,t+5).ac && !klima33_active(&r,t+2507).ac);
    assert(!klima33_rx(&r,t+7,0x6db,suppress,3,&map,&change));
    assert(!klima33_active(&r,t+7).ac);
    assert(!klima33_rx(&r,t+8,0x6db,rear,3,&map,&change));
    assert(!klima33_rx(&r,t+3000,0x6db,driver,3,&map,&change) && !r.ready);
    puts("PQ Klima1 DF3.3: 90 RX frames, A/C and two fan changes. Late join, profile checks and synthetic seat/defrost tests OK");
}
