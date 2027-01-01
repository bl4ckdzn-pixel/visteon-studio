#include "live.h"
#include "priority23.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static struct live s;
static void feed(int g,int e,const uint8_t *d,int n) {
    uint8_t buf[4096]={2};
    buf[20]=g;buf[21]=e;buf[24]=n;
    memcpy(buf+26,d,n);
    struct live old=s;
    for(int size=0;size<26+n;size++) assert(!consume_vmf(&s,buf,size,100));
    assert(!memcmp(&old,&s,sizeof s));
    assert(consume_vmf(&s,buf,26+n,100));
}
#define FEED(g,e,...) do {uint8_t data[]={__VA_ARGS__};feed(g,e,data,sizeof data);} while(0)
#define EQ(id,n) assert(available(&s,id,100) && s.field[id].value==(n))
#define MISSING(id) assert(!available(&s,id,100))
static void test_audio(void) {
    MISSING(MUTE); MISSING(VOLUME_RAW);
    // Dual-QEMU sound fixture: synthetic volume report, not an OEM trace.
    FEED(63,1,0,12,12,12,12,12); EQ(VOLUME_RAW,12); MISSING(MUTE);
    // Match the event and lengths measured on 5532 LS. Use intentionally
    // distinct synthetic bytes to catch a change in the volume offset.
    FEED(63,0,0,10,11,12,13,14); EQ(VOLUME_RAW,10); MISSING(MUTE);
    FEED(63,0,4,1,0,1,0);
    EQ(MUTE,1); EQ(MUTE_1,0); EQ(MUTE_2,1); EQ(MUTE_3,0); EQ(VOLUME_RAW,10);
    FEED(63,0,4,0,1,0,1);
    EQ(MUTE,0); EQ(MUTE_1,1); EQ(MUTE_2,0); EQ(MUTE_3,1);
    FEED(63,0,0,0,10,10,0,0); EQ(VOLUME_RAW,0); EQ(MUTE,0);
    // Synthetic variations match the 5532 VAudioProxy selector routing.
    // Include extra bytes and use different values to catch offset errors.
    FEED(63,4,0,13,0,11); EQ(VOLUME_RAW,13); EQ(MUTE,0);
    FEED(63,9,0,0,11,13,14); EQ(VOLUME_RAW,0); EQ(MUTE,0);
    FEED(63,1,4,1,0,1,0,77);
    EQ(MUTE,1); EQ(MUTE_1,0); EQ(MUTE_2,1); EQ(MUTE_3,0); EQ(VOLUME_RAW,0);
    FEED(63,0,4,2,1,255,0);
    MISSING(MUTE); EQ(MUTE_1,1); MISSING(MUTE_2); EQ(MUTE_3,0);
    assert(available(&s,VOLUME_RAW,10099) && !available(&s,VOLUME_RAW,10100));
    assert(!available(&s,MUTE_3,10100));
    // Even when the declared size is consistent, incomplete replies must
    // leave all values and their existing expiration times unchanged.
    uint8_t buf[33]={2};
    struct live old=s;
    buf[20]=63;
    const uint8_t selectors[]={0,4,11,12}, minimum[]={4,5,2,2};
    for(unsigned k=0;k<sizeof selectors;k++) {
        buf[26]=selectors[k];
        for(int i=0;i<minimum[k];i++) {
            buf[24]=i;
            assert(!consume_vmf(&s,buf,26+i,101));
        }
    }
    buf[24]=6; buf[26]=99;
    assert(!consume_vmf(&s,buf,32,101));
    buf[20]=62; buf[26]=0;
    assert(!consume_vmf(&s,buf,32,101));
    assert(!memcmp(&old,&s,sizeof s));
}
static void test_parking_layout(void) {
    FEED(12,1,3);
    FEED(162,6,0,0,0,0,0,0,0);
    FEED(198,0,1,0,0xae,0,0,0,0);
    FEED(112,1,1,255,255,255,255);
    FEED(112,1,3,255,255,255,255);
    assert(s.parking_layout==OPS_LAYOUT_UNSEEN23 && owner23(&s,1,100)==PANEL23);
    FEED(112,1,0x0c,4,4,0,0);
    assert(s.parking_layout==OPS_LAYOUT_8K23 && !s.parking_seen && !lifetime23(&s,1,100));
    FEED(112,1,1,255,255,255,255);
    assert(owner23(&s,1,100)==UNKNOWN23);
    FEED(112,1,3,255,255,255,255);
    FEED(112,1,0x0c,4,4,0,0);
    assert(owner23(&s,1,100)==PANEL23);
    // Neither a different layout nor stale distances can clear an obstacle.
    FEED(112,1,0x0c,4,4,4,4);
    assert(s.parking_layout==OPS_LAYOUT_OTHER23 && owner23(&s,1,100)==OEM23);
    FEED(112,1,1,20,255,255,255);
    FEED(112,1,1,255,255,255,255);
    FEED(112,1,3,255,255,255,255);
    assert(!s.parking_seen && s.parking_banks==OPS_FRONT23);
    FEED(112,1,0x0c,4,4,0,0);
    assert(!s.parking_seen && owner23(&s,1,100)==OEM23);
    FEED(112,1,1,255,255,255,255);
    FEED(112,1,3,255,255,255,255);
    assert(owner23(&s,1,100)==PANEL23);
    FEED(112,1,3,255,255,18,255); EQ(OPS_3+2,18);
    FEED(112,1,0x0c,4,4,0); MISSING(OPS_3+2);
    assert(s.parking_layout==OPS_LAYOUT_OTHER23 && s.parking_banks==OPS_REAR23);
    FEED(112,1,0x0c,4,4,0,0);
    // Real replies through the CAN processor arrive padded to 14 bytes.
    FEED(112,1,0x0c,4,4,0,0,0,0,0,0,0,0,0,0,0);
    assert(s.parking_layout==OPS_LAYOUT_8K23);
    FEED(112,1,0x0c,4,4,4,4,0,0,0,0,0,0,0,0,0);
    assert(s.parking_layout==OPS_LAYOUT_OTHER23);
    FEED(110,200,1);
    uint8_t late[31]={2,[20]=112,[21]=1,[24]=5,[26]=0x0c,4,4,0,0};
    assert(!consume_vmf(&s,late,sizeof late,100));
    FEED(110,200,2);
    assert(s.parking_layout==OPS_LAYOUT_OTHER23);
    FEED(112,1,0x0c,4,4,0,0);
    invalidate_readings23(&s);
    assert(s.parking_layout==OPS_LAYOUT_UNSEEN23 && s.parking_banks==OPS_REAR23);
    memset(&s,0,sizeof s);
}
static void test_parking_priority(void) {
    assert(owner23(&s,1,100)==UNKNOWN23);
    FEED(12,1,3);
    FEED(162,6,0,0,0,0,0,0,0);
    assert(owner23(&s,1,100)==UNKNOWN23);
    FEED(198,0,1,0,0xae,0,0,0,0);
    // At boot neither the reverse pair nor a closed popup means 8K is clear.
    assert(owner23(&s,1,100)==UNKNOWN23 && !lifetime23(&s,1,100));
    FEED(112,1,0x4b,2,0,0);
    FEED(112,1,3,255,255,255,255);
    FEED(112,1,3,255,255,255,255);
    uint8_t short_front[30]={[0]=2,[20]=112,[21]=1,[24]=4,[26]=1,[27]=255,[28]=255,[29]=255};
    assert(!consume_vmf(&s,short_front,sizeof short_front,100));
    assert(owner23(&s,1,100)==UNKNOWN23 && !lifetime23(&s,1,100));
    FEED(112,1,1,255,255,255,255);
    assert(owner23(&s,1,100)==PANEL23);
    assert(lifetime23(&s,1,100)==1300);
    // Mode 12 is the power proxy's IGN_ON. A full parking cycle in that
    // mode must stay visible until close, then allow a return to RUN.
    FEED(12,1,6);
    FEED(112,1,0x4b,1,1,0);
    FEED(12,1,12);
    assert(owner23(&s,1,100)==OEM23);
    FEED(112,1,0x4b,2,0,0);
    assert(owner23(&s,1,100)==PANEL23);
    FEED(12,1,3);
    assert(owner23(&s,1,100)==PANEL23);
    assert(!lifetime23(&s,1,3000)); // switching modes cannot refresh expiry
    for(int bank=5;bank<=7;bank+=2)for(int i=1;i<=4;i++){
        uint8_t faults[]={bank,0,0,0,0};
        faults[i]=1;
        feed(112,1,faults,sizeof faults);
        FEED(112,1,1,255,255,255,255);
        FEED(112,1,3,255,255,255,255);
        FEED(112,1,0x4b,2,0,0);
        assert(owner23(&s,1,100)==OEM23 && !lifetime23(&s,1,100));
        faults[i]=0;
        feed(112,1,faults,sizeof faults);
        assert(owner23(&s,1,100)==PANEL23);
    }
    assert(lifetime23(&s,1,2599)==1);
    assert(lifetime23(&s,1,2600)==0);
    assert(!lifetime23(&s,0,100));
    FEED(110,200,1);
    MISSING(POWER_MODE); MISSING(REVERSE); MISSING(EX_REVERSE);
    FEED(12,1,3);
    FEED(162,6,0,0,0,0,0,0,0);
    FEED(198,0,1,0,0xae,0,0,0,0);
    assert(owner23(&s,1,100)==UNKNOWN23);
    FEED(112,1,1,255,20,255,255);
    FEED(112,1,1,255,255,255,255); // late clear during HMI idle
    FEED(112,1,3,255,255,255,255);
    assert(owner23(&s,1,100)==OEM23);
    invalidate_readings23(&s);
    FEED(110,200,2);
    assert(owner23(&s,1,100)==OEM23);
    FEED(112,1,1,255,255,255,255);
    assert(owner23(&s,1,100)==UNKNOWN23);
    FEED(12,1,3);
    FEED(162,6,0,0,0,0,0,0,0);
    FEED(198,0,1,0,0xae,0,0,0,0);
    assert(owner23(&s,1,100)==UNKNOWN23 && !lifetime23(&s,1,100));
    FEED(112,1,3,255,255,255,255);
    assert(owner23(&s,1,100)==PANEL23);
    FEED(198,0,1,0,0xae,0,0,0,1);
    assert(owner23(&s,1,100)==OEM23);
    FEED(198,0,1,0,0xae,0,0,0,255);
    assert(owner23(&s,1,100)==UNKNOWN23);
    FEED(162,6,0,0,0,0,0,0,1);
    assert(owner23(&s,1,100)==OEM23);
    FEED(198,0,1,0,0xae,0,0,0,0);
    assert(owner23(&s,1,100)==OEM23);
    FEED(162,6,0,0,0,0,0,0,0);
    // Pressing the parking button need not imply any measured obstacle.
    FEED(112,1,0x59,1,1);
    assert(owner23(&s,1,100)==OEM23);
    FEED(112,1,0x4b,2,0,0);
    assert(owner23(&s,1,100)==OEM23);
    FEED(112,1,0x4b,0,1);
    FEED(112,1,0x59,2,0,0);
    assert(owner23(&s,1,100)==OEM23);
    FEED(112,1,0x4b,2,0,0);
    assert(owner23(&s,1,100)==PANEL23);
    FEED(112,1,0x4b,2,1,0);
    assert(owner23(&s,1,100)==OEM23);
    FEED(112,1,1,255,255,255,255);
    FEED(112,1,3,255,255,255,255);
    uint8_t ignored[30]={[0]=2,[20]=112,[21]=1,[24]=4,[26]=0x4b,[27]=1};
    assert(!consume_vmf(&s,ignored,sizeof ignored,100));
    ignored[27]=2; ignored[24]=3;
    assert(!consume_vmf(&s,ignored,sizeof ignored,100));
    assert(owner23(&s,1,100)==OEM23);
    FEED(112,1,0x4b,2,0,0);
    assert(owner23(&s,1,100)==PANEL23);
    FEED(112,1,0x4b,2,2,0);
    assert(owner23(&s,1,100)==OEM23);
    FEED(112,1,1,20,255,255,255);
    FEED(112,1,0x4b,2,0,0);
    assert(owner23(&s,1,100)==OEM23);
    FEED(112,1,1,255,255,255,255);
    assert(owner23(&s,1,100)==PANEL23);
    // A single sensor must release the screen even with both reverse inputs off.
    for (int bank=1;bank<=3;bank+=2) {
        for (int k=0;k<4;k++) {
            uint8_t row[]={bank,255,255,255,255};
            row[1+k]=0;
            feed(112,1,row,sizeof row);
            assert(owner23(&s,1,100)==OEM23 && lifetime23(&s,1,100)==0);
            row[1+k]=255;
            feed(112,1,row,sizeof row);
            assert(owner23(&s,1,100)==PANEL23);
        }
    }
    // The end of an individual group must not clear the other one.
    FEED(112,1,1,20,255,255,255);
    FEED(112,1,3,255,255,255,5);
    FEED(112,1,1,255,255,255,255);
    assert(owner23(&s,1,100)==OEM23);
    FEED(112,1,3,255,255,255,0);
    assert(owner23(&s,1,100)==OEM23);
    assert(!available(&s,OPS_3+3,1300));
    memset(&s.field[OPS_1],0,8*sizeof(struct sample));
    assert(owner23(&s,1,1300)==OEM23);
    FEED(112,1,3,255,255,255,255);
    assert(owner23(&s,1,1300)==PANEL23);
    FEED(12,1,2);
    assert(owner23(&s,1,100)==UNKNOWN23);
    FEED(112,1,1,255,0,255,255);
    FEED(112,1,0x4b,2,1,0);
    FEED(12,1,2);
    FEED(112,1,1,255,255,255,255);
    FEED(112,1,3,255,255,255,255);
    assert(s.parking_banks==1 && s.parking_popup==1);
    FEED(12,1,3);
    FEED(162,6,0,0,0,0,0,0,0);
    FEED(198,0,1,0,0xae,0,0,0,0);
    FEED(112,1,0x4b,2,0,0);
    assert(owner23(&s,1,100)==OEM23);
    FEED(112,1,1,255,255,255,255);
    assert(owner23(&s,1,100)==UNKNOWN23 && !lifetime23(&s,1,100));
    FEED(112,1,3,255,255,255,255);
    assert(owner23(&s,1,100)==PANEL23);
    memset(&s,0,sizeof s);
}
static void test_pq_memories(void) {
    FEED(16,3,6,0x1a,0x90,0);
    EQ(SPEED16_100,6800);MISSING(KMH100);
    FEED(198,0,1,2,0xcd,0,0,0,32,0,0,0,0);
    FEED(198,0,1,2,0xce,0,0,0,80,0,0,0,0);
    FEED(198,0,1,2,0xd3,0,0,0,43,0,0,0,0);
    struct pq_trip23 t=pq_trip23(&s,0,100);
    assert(t.km==-1 && t.minutes==-1 && t.kmh==-1 && t.km_l10==-1);
    FEED(198,0,1,2,0xcf,0,0,0,1,0,0,0,0);
    FEED(198,0,1,2,0xd0,0,0,0,72,0,0,0,0);
    FEED(198,0,1,2,0xd1,0,0,0,0,0,0,0,0);
    FEED(198,0,1,2,0xd2,0,0,0,0,0,0,0,0);
    FEED(198,0,1,2,0xd4,0,0,0,86,0,0,0,0);
    FEED(198,0,1,2,0xd5,0,0,0,2,0,0,0,0);
    FEED(198,0,1,2,0xd6,0,0,0,115,0,0,0,0);
    FEED(198,0,1,2,0xd7,0,0,0,86,0,0,0,0);
    FEED(198,0,1,2,0xd8,0,0,0,0,0,0,0,0);
    FEED(198,0,1,2,0xd9,0,0,0,40,0,0,0,0);
    FEED(198,0,1,2,0xda,0,0,0,0,0,0,0,0);
    t=pq_trip23(&s,0,100);
    assert(t.km==32 && t.minutes==72 && t.kmh==43 && t.km_l10==125);
    t=pq_trip23(&s,1,100);
    assert(t.km==86 && t.minutes==115 && t.kmh==40 && t.km_l10==86);
    FEED(198,0,1,2,0xd1,0,0,0,1,0,0,0,0);
    FEED(198,0,1,2,0xd2,0,0,0,1,0,0,0,0);
    FEED(198,0,1,2,0xce,0,0,0,0,0,0,0,0);
    t=pq_trip23(&s,0,100);
    assert(t.km==-1 && t.kmh==-1 && t.km_l10==-1 && t.minutes==72);
    FEED(198,0,2,2,0xd0,1,1);
    FEED(198,0,2,2,0xd0,2,0);
    assert(pq_trip23(&s,0,100).minutes==-1);
    FEED(198,0,1,2,0xd7,0,0,63,255,0,0,0,0);
    FEED(198,0,1,2,0xd4,0,0,15,254,0,0,0,0);
    FEED(198,0,1,2,0xd9,0,0,63,254,0,0,0,0);
    FEED(198,0,1,2,0xd6,0,0,63,255,0,0,0,0);
    t=pq_trip23(&s,1,100);
    assert(t.km==-1 && t.minutes==-1 && t.kmh==-1 && t.km_l10==-1);
    FEED(198,0,1,2,0xd6,0,0,0,0,0,0,0,0);
    assert(pq_trip23(&s,1,100).minutes==0 && pq_trip23(&s,1,10100).minutes==-1);
    FEED(198,0,1,2,0xca,0,0,0,0,0,0,0,0);
    assert(available(&s,MFA1_RATE,100) && !available(&s,MFA1_UNIT,100));
    FEED(198,0,1,2,0xcc,0,0,0,8,0,0,0,0);
    assert(available(&s,MFA1_UNIT,2599) && !available(&s,MFA1_UNIT,2600));
    assert(!available(&s,MFA1_RATE,2600));
    FEED(198,0,1,2,0xcc,0,0,0,3,0,0,0,0);
    assert(!available(&s,MFA1_UNIT,100));
    FEED(198,0,1,2,0xca,0,0,15,254,0,0,0,0);
    assert(!available(&s,MFA1_RATE,100));
    FEED(198,0,1,2,0xca,0,0,0,80,0,0,0,0);
    assert(available(&s,MFA1_RATE,100) && s.field[MFA1_RATE].value==80);
    FEED(198,0,2,2,0xca,1,1);
    assert(!available(&s,MFA1_RATE,100));
    memset(&s,0,sizeof s);
}
static void test_bap_display_request(void) {
    // These are VMF reports from 112/1 only. A display request is neither
    // authorization to draw nor a measured seat temperature or heat level.
    uint8_t p[32]={2,[20]=52,[21]=1,[24]=6,[26]=0x4c,1,6,15,15,15};
    assert(!consume_vmf(&s,p,sizeof p,100));
    p[20]=112;p[21]=0;
    assert(!consume_vmf(&s,p,sizeof p,100));
    assert(bap_climate23(&s,0x4c,100)==-1 && bap_climate23(&s,0x14c,100)==-1);
    p[21]=1;
    assert(consume_vmf(&s,p,sizeof p,100));
    assert(bap_climate23(&s,0x4c,100)==BAP_REQUEST_CLIMATE);
    assert(bap_climate23(&s,0x4c,99)==-1 && !climate_candidates23(&s,99));
    assert(climate_candidates23(&s,599)==1024 && !climate_candidates23(&s,600));
    assert(bap_climate23(&s,0x4c,600)==-1 && owner23(&s,1,100)==UNKNOWN23);
    p[27]=2;
    assert(!consume_vmf(&s,p,sizeof p,99));
    EQ(BAP_DISPLAY_4C,BAP_REQUEST_CLIMATE);
    FEED(112,1,0x4c,1,2,15,15,15); EQ(BAP_DISPLAY_4C,BAP_REQUEST_FL);
    FEED(112,1,0x4c,1,15,2,15,15); EQ(BAP_DISPLAY_4C,BAP_REQUEST_FR);
    FEED(112,1,0x4c,1,2,2,0,0); EQ(BAP_DISPLAY_4C,BAP_REQUEST_FL|BAP_REQUEST_FR);
    FEED(112,1,0x4c,1,15,15,3,3); EQ(BAP_DISPLAY_4C,BAP_REQUEST_RL|BAP_REQUEST_RR);
    FEED(112,1,0x4c,1,15,15,15,15); EQ(BAP_DISPLAY_4C,0);
    assert(bap_climate23(&s,0x4c,100)==0 && climate_candidates23(&s,100)==1024);
    FEED(112,1,0x4c,2,6,15,15,15); EQ(BAP_DISPLAY_4C,BAP_DISPLAY_ACK);
    assert(!s.parking_seen && !parking_active23(&s));
    MISSING(BAP_SEAT_4F); MISSING(BAP_TEMP_L100);
    FEED(112,1,0x4c,1,2,15,15); MISSING(BAP_DISPLAY_4C);
    FEED(112,1,0x4c,1,2,15,15,15,15); MISSING(BAP_DISPLAY_4C);
    FEED(112,1,0x4c,1,2,255,15,15); MISSING(BAP_DISPLAY_4C);
    FEED(112,1,0x4c,1,0,0,0,0); MISSING(BAP_DISPLAY_4C);
    FEED(112,1,0x4c,3,6,15,15,15); MISSING(BAP_DISPLAY_4C);
    FEED(112,1,0x4b,1,1,0);
    FEED(112,1,0x4c,1,15,15,15,15);
    assert(owner23(&s,1,100)==OEM23 && s.parking_popup);
    FEED(12,1,2);
    assert(!consume_vmf(&s,p,sizeof p,101) && bap_climate23(&s,0x4c,101)==-1);
    FEED(12,1,3); FEED(112,1,0x4c,1,6,15,15,15); EQ(BAP_DISPLAY_4C,BAP_REQUEST_CLIMATE);
    FEED(110,200,1);
    assert(!consume_vmf(&s,p,sizeof p,101) && bap_climate23(&s,0x4c,101)==-1);
    assert(owner23(&s,1,100)==OEM23);
    memset(&s,0,sizeof s);
}
static void test_bap_candidates(void) {
    FEED(112,1,0x3b,8,52,0); EQ(BAP_TEMP_L100,2100);
    FEED(112,1,0x3c,9,96,0); EQ(BAP_TEMP_R100,2400);
    FEED(112,1,0x3d,0,1,1,3,0); EQ(BAP_FLOW_L,3);
    FEED(112,1,0x3e,1,0,0,1,0); EQ(BAP_FLOW_R,4);
    FEED(112,1,0x5c,0); EQ(BAP_MASTER,0);
    FEED(112,1,0x9e,1); EQ(BAP_SYNC,1);
    for(int i=0;i<4;i++) {
        FEED(112,1,0x4f+i,i);
        EQ(BAP_SEAT_4F+i,i);
    }
    assert(climate_candidates23(&s,599)==1023 && !climate_candidates23(&s,600));
    const unsigned selectors[]={0x3b,0x3c,0x3d,0x3e,0x5c,0x9e,0x4f,0x50,0x51,0x52};
    const int expected[]={2100,2400,3,4,0,1,0,1,2,3};
    for(unsigned i=0;i<sizeof selectors/sizeof selectors[0];i++){
        assert(bap_climate23(&s,selectors[i],599)==expected[i]);
        assert(bap_climate23(&s,selectors[i],600)==-1);
    }
    assert(owner23(&s,1,100)==UNKNOWN23 && !s.parking_seen);
    FEED(112,1,0x3b,8,52,1); MISSING(BAP_TEMP_L100); EQ(BAP_TEMP_R100,2400);
    FEED(112,1,0x3d,1,255,0,0,0); MISSING(BAP_FLOW_L);
    FEED(112,1,0x4f); MISSING(BAP_SEAT_4F);
    FEED(112,1,0x50,4); MISSING(BAP_SEAT_50);
    FEED(112,1,0x51,1,0); MISSING(BAP_SEAT_51);
    FEED(112,1,0x9e,2); MISSING(BAP_SYNC);
    FEED(112,1,1,32,255,255,255);
    FEED(112,1,0x52,0); EQ(BAP_SEAT_52,0);
    assert(owner23(&s,1,100)==OEM23);
    FEED(12,1,2);
    assert(!climate_candidates23(&s,100));
    uint8_t late[28]={2,[20]=112,1,0,0,2,0,0x50,2};
    assert(!consume_vmf(&s,late,sizeof late,100));
    FEED(110,200,1);
    assert(!consume_vmf(&s,late,sizeof late,100));
    assert(!climate_candidates23(&s,100) && owner23(&s,1,100)==OEM23);
    memset(&s,0,sizeof s);
}
int main(void) {
    test_bap_display_request();
    test_bap_candidates();
    test_pq_memories();
    test_parking_layout();
    test_parking_priority();
    MISSING(KMH100);
    FEED(162,0,0,0,0,0); EQ(KMH100,0); EQ(RPM4,0);
    FEED(162,0,0x13,0x88,0x27,0x10); EQ(KMH100,5000); EQ(RPM4,10000);
    assert(available(&s,RPM4,2599) && !available(&s,RPM4,2600));
    FEED(162,0,255,255,255,255); MISSING(KMH100); MISSING(RPM4);
    FEED(162,5,0,156,0,0,0,1); EQ(TEMP10,280); EQ(NIGHT,1);
    FEED(162,5,0,80,0,0); EQ(TEMP10,-100);
    FEED(162,5,0,80,0,1); MISSING(TEMP10);
    FEED(162,3,0,1,0); EQ(IGNITION,1); EQ(ACCESSORY,0); EQ(LIGHTS,0);
    FEED(162,6,0,0,0,0,0,1,1); EQ(TRUNK,1); EQ(REVERSE,1);
    FEED(162,9,4,1,0,1,0,255,255); EQ(TRUNK,1); MISSING(HOOD); EQ(DOOR_PASSENGER,1);
    FEED(162,9,3,0,1,2); EQ(ODOMETER_KM,258);
    FEED(162,2,1); EQ(PQ_162_2,1);
    FEED(112,1,1,30,255,10,20); FEED(112,1,3,5,6,7,8);
    EQ(OPS_1,30); MISSING(OPS_1+1); EQ(OPS_3+3,8);
    test_audio();
    FEED(63,0,11,9); EQ(BAL_RIGHT,0); MISSING(BAL_REAR);
    FEED(63,0,12,0); EQ(BAL_REAR,-9);
    FEED(63,5,11,18,66); EQ(BAL_RIGHT,9); EQ(BAL_REAR,-9);
    FEED(63,1,12,8,15); EQ(BAL_REAR,-1); EQ(BAL_RIGHT,9);
    FEED(63,0,11,19); MISSING(BAL_RIGHT);
    assert(!available(&s,BAL_REAR,10100));
    FEED(116,1,0x83,4); EQ(WHEEL,4);
    FEED(116,1,0x83,0x5d); EQ(WHEEL,0x5d); MISSING(MUTE);
    assert(!available(&s,WHEEL,700));
    FEED(12,5,0,4,236); EQ(VOLTS100,1260);
    FEED(16,6,22,4,6,12,30,2,0); EQ(CLOCK_SECONDS,45002);
    FEED(16,6,22,4,6,30,30,2,0); MISSING(CLOCK_SECONDS);
    FEED(198,0,1,0,0xc0,0,0,0x25,8); EQ(EX_RPM4,9480); MISSING(RPM4);
    FEED(198,0,1,0,0xbd,0,0,0,156); EQ(EX_TEMP_RAW,156);
    FEED(198,0,1,0,0xae,0,0,0,1); EQ(EX_REVERSE,1);
    FEED(198,0,1,0,0xe4,0,0,0,75); EQ(EX_DIM,75);
    FEED(198,0,1,0,0xc0,0,1,0,1); MISSING(EX_RPM4);
    FEED(12,1,2); EQ(POWER_MODE,2); MISSING(VOLTS100); MISSING(REVERSE);
    MISSING(VOLUME_RAW); MISSING(MUTE_1); MISSING(MUTE_3); MISSING(WHEEL);
    uint8_t bad[4097]={2};
    assert(!consume_vmf(&s,bad,sizeof bad,100));
    bad[20]=198;bad[21]=0;bad[24]=7;
    assert(!consume_vmf(&s,bad,33,100));
    uint8_t sample[30]={2};
    sample[20]=162;sample[24]=4;
    assert(!consume_vmf(&s,sample,sizeof sample,101));
    assert(in_standby(&s,60000));
    assert(!consume_vmf(&s,sample,sizeof sample,60000));
    FEED(12,1,6); MISSING(RPM4); MISSING(EX_DIM);
    FEED(162,3,1,0,0); EQ(IGNITION,0); EQ(ACCESSORY,1);
    FEED(12,1,3); EQ(ACCESSORY,1);
    assert(consume_vmf(&s,sample,sizeof sample,101));
    uint8_t gr[]={12,16,112,116,162,63,198};
    for (int i=0;i<250000;i++) {
        for (int k=20;k<46;k++) bad[k]=(uint8_t)rand();
        bad[20]=gr[i%7];bad[21]%=10;bad[25]=0;bad[24]%=20;
        consume_vmf(&s,bad,rand()%47,i);
    }
    puts("PASS invalid frames, ranges, expiry, ignition, parking, clock, volume, mute, keys, power, 250000 variations");
}
