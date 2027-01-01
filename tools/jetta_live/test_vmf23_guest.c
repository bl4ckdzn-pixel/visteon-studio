/* QEMU integration test. Uses the 5532 VMF broker alongside the original
 * application. No screen, input, credentials or vehicle commands. */
#ifndef VST_VMF23_TEST
#error "Only build the passive VMF observer in the temporary guest"
#endif
#include "launcher23.h"
#include "vmf23.h"
#include "live.h"
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static uint64_t now_ms(void *unused) {
    (void)unused;
    struct timespec ts;
    if(clock_gettime(CLOCK_MONOTONIC,&ts))return UINT64_MAX;
    return (uint64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;
}
#ifndef UI23_INSPECTOR_UNIT
static uint64_t no_grant(void *unused) {return 0;}
static int no_present(void *p,uint64_t id,const uint8_t *rgb,uint64_t end) {
    puts("UI23-OBS unexpected presentation");
    _exit(11);
}
static void no_release(void *p,uint64_t id) {
    puts("UI23-OBS unexpected release");
    _exit(12);
}
#endif

static unsigned delivered=0,wake=0,mode=0,ops=0,rev=0,secondary=0;
static int last=-1,reverse=-1,banks=-1;
static unsigned known=0,active=0;
static unsigned audio_seen=0;
static struct radio23 tuner={0};
static struct media23 media={0};
extern const struct live *ui23_test_reports(void);
static unsigned confirmed;
static unsigned climate_seen;
static int compare_start;
static unsigned bank_reports;

// bank_reports and ops count raw traffic, including reports during standby.
// OPS1/OPS2 and banks describe only data accepted in this awake session.
static void reset_bank_history(void) {
    known=active=0;
    banks=-1;
}

// Recognize only the fixed virtual fixtures in verify_vmf23_guest.py.
static void check_trip(const struct live *s) {
    uint64_t now=now_ms(NULL);
    struct pq_trip23 a=pq_trip23(s,0,now), b=pq_trip23(s,1,now);
    if(!(confirmed&1) && a.km==32 && a.minutes==72 && a.kmh==43 && a.km_l10==125) {
        confirmed|=1;puts("UI23-OBS MFA2 OK");
    }
    if(!(confirmed&2) && b.km==86 && b.minutes==115 && b.kmh==40 && b.km_l10==86) {
        confirmed|=2;puts("UI23-OBS MFA3 OK");
    }
    if(!(confirmed&4) && available(s,OIL_RAW,now) && available(s,OIL_ERROR,now)
        && s->field[OIL_RAW].value==141 && !s->field[OIL_ERROR].value) {
        confirmed|=4;puts("UI23-OBS oil OK");
    }
    if(!(confirmed&8) && (confirmed&4) && available(s,OIL_ERROR,now)
        && s->field[OIL_ERROR].value) {
        confirmed|=8;puts("UI23-OBS oil fault OK");
    }
}

static void inspect(const uint8_t *buf,size_t n) {
    const struct live *s=ui23_test_reports();
    // The inspector runs after ui23_receive. Follow the decoder's reset
    // on wake, standby or incomplete priority data, even on repeated RUN.
    if(!s->parking_seen)reset_bank_history();
    check_trip(s);
    static int previous_rate=-1,previous_unit=-1;
    uint64_t now=now_ms(NULL);
    int rate=available(s,MFA1_RATE,now)?s->field[MFA1_RATE].value:-1;
    int unit=available(s,MFA1_UNIT,now)?s->field[MFA1_UNIT].value:-1;
    if(rate!=previous_rate || unit!=previous_unit) {
        previous_rate=rate;
        previous_unit=unit;
        printf("UI23-OBS MFA1 rate=%d unit=%d.\n",rate,unit);
    }
    int state=ui23_vehicle_status();
    if(last!=state) {
        printf("UI23-OBS vehicle=%s\n",state==UI23_PARKING?"parking":
               state==UI23_CLEAR?"clear":"waiting");
        last=state;
    }
    if(n<26 || buf[0]!=2 || buf[24]+256u*buf[25]>(unsigned)n-26)return;
    unsigned g=buf[20],ev=buf[21],len=buf[24]+256u*buf[25];
    // A second possible route, distinct from the BAP proxy. Record presence
    // only. A report length cannot identify a driver action or a seat.
    if(g==52 && ev==1)printf("UI23-OBS VMF52/1 bytes=%u\n",len);
    if(g==198 && ev==0 && len==11 && buf[26]==0x43) {   // tools/vip_climate
        printf("UI23-OBS CLIMATE %u %u",buf[27],buf[28]);
        for(unsigned i=29;i<37;i++)printf(" %02X",buf[i]);
        puts(".");
    }
    if(g==112 && ev==1 && len && buf[26]==0x0c) {
        printf("UI23-OBS sensors");
        for(unsigned i=27;i<26u+len;i++)printf(" %u",buf[i]);
        printf(" layout=%d\n",(int)s->parking_layout);
    }
    if(g==112 && ev==1) {
        unsigned before=climate_seen;
        climate_seen|=climate_candidates23(s,now_ms(NULL));
        if(before!=climate_seen)printf("UI23-OBS BAP candidates=%u\n",climate_seen);
    }
    int log=0;
    // Log only the presence of matching status messages. Never record
    // station names, user selections or media metadata.
    unsigned old_audio=audio_seen;
    if(g==111 && radio23_decode(&tuner,buf,n)>0)audio_seen|=1;
    if(g==42 && media23_decode(&media,buf,n)>0)audio_seen|=2;
    if(g==63 && ev==0 && len==2 && buf[27]<=18) {
        if(buf[26]==11)audio_seen|=4;
        if(buf[26]==12)audio_seen|=8;
    }
    if(old_audio!=audio_seen)
        printf("UI23-OBS audio=%u\n",audio_seen);
    if(g==VMF23_HMI_POWER && ev==VMF23_WAKE && len) {
        wake++;
        printf("UI23-OBS wake=%u\n",buf[26]);
        log=1;
    }
    if(g==12 && ev==1 && len) {
        mode++;
        printf("UI23-OBS power=%u\n",buf[26]);
        log=1;
    }
    if(g==112 && ev==1 && len>=1 && (buf[26]==1 || buf[26]==3 || buf[26]==0x4b))
        log|=++ops==1;
    if(g==112 && ev==1 && len>=3 && buf[26]==0x4b)
        printf("UI23-OBS popup op=%u mode=%u held=%u\n",
               buf[27],buf[28],s->parking_popup);
    // Observe the two virtual stimuli separately from UI23's decision.
    // An overlapping trigger must still reach the reader even when
    // the screen priority does not transition.
    if(g==112 && ev==1 && len>=5 && (buf[26]==1 || buf[26]==3)) {
        bank_reports++;
        unsigned bit=buf[26]==1 ? OPS_FRONT23 : OPS_REAR23;
        // Compare each fixture with what the renderer actually accepted,
        // including FF (no distance). A stale sample is never a match.
        int first=bit==OPS_FRONT23 ? OPS_1 : OPS_3;
        int matched=(s->parking_seen & bit)!=0;
        for(int i=0;i<4;i++) {
            // FF explicitly clears the slot. An expired distance alone
            // cannot confirm that the decoder saw a clear report.
            const struct sample *v=&s->field[first+i];
            if(buf[27+i]==255 ? v->expires!=0 :
               !available(s,first+i,now) || v->value!=buf[27+i])matched=0;
        }
        static uint8_t last_values[2][4];
        uint8_t *previous=last_values[bit-1];
        if(!matched) {
            known&=~bit;
            active&=~bit;
            banks=-1;
        } else {
            if(!(known&bit) || memcmp(previous,buf+27,4)) {
                memcpy(previous,buf+27,4);
                printf("UI23-OBS OPS%u=%u,%u,%u,%u\n",bit,buf[27],buf[28],buf[29],buf[30]);
            }
            known|=bit;
            active&=~bit;
            for(int i=27;i<=30;i++)if(buf[i]!=255)active|=bit;
            if(known==OPS_8K23 && banks!=(int)active) {
                banks=(int)active;
                printf("UI23-OBS banks=%d\n",banks);
            }
        }
    }
    if(g==162 && ev==6 && len>=7) {
        log|=++rev==1;
        if(reverse!=buf[32]) {
            reverse=buf[32];
            printf("UI23-OBS reverse=%d\n",reverse);
        }
    }
    if(g==198 && ev==0 && len>=7 && buf[26]==1 && buf[28]==0xae)log|=++secondary==1;
    if(g==162 || g==198) {
        static int previous_rpm4=-1;
        uint64_t now=now_ms(NULL);
        if(available(s,RPM4,now) && available(s,EX_RPM4,now) &&
           s->field[RPM4].value==s->field[EX_RPM4].value &&
           previous_rpm4!=s->field[RPM4].value) {
            previous_rpm4=s->field[RPM4].value;
            printf("UI23-OBS rpm4=%d matched\n",previous_rpm4);
        }
    }
    ++delivered;
    if(compare_start && delivered==500)
        printf("UI23-OBS window wake=%u power=%u banks=%u reverse=%u/%u state=%d.\n",
               wake,mode,bank_reports,rev,secondary,state);
    if(log || delivered==1 || delivered%500==0)
        printf("UI23-OBS delivered=%u wake=%u mode=%u ops=%u reverse=%u/%u\n",
               delivered,wake,mode,ops,rev,secondary);
    if(g==16 && ev==3 && len==4 && buf[26]==6) {
        static int previous=-1;
        if(!available(s,SPEED16_100,now_ms(NULL)))return;
        int speed=s->field[SPEED16_100].value;
        if(previous!=speed)printf("UI23-OBS speed16=%d bytes=%u\n",speed,len);
        previous=speed;
    }
    if(g==162 && ev==0 && len>=4) {
        static int previous=-1;
        if(!available(s,KMH100,now_ms(NULL)))return;
        int speed=s->field[KMH100].value;
        if(previous!=speed)printf("UI23-OBS speed162=%d\n",speed);
        previous=speed;
    }
}

#ifndef UI23_INSPECTOR_UNIT
// Use the same ARM client a cooperating host would use, with no grant.
static void *listen23(void *unused) {
    struct ui23_host host={NULL,now_ms,no_grant,no_present,no_release};
    int cal[9];
    FILE *fp=fopen("/etc/pointercal","r");
    if(!fp)_exit(16);
    for(int i=0;i<9;i++)if(fscanf(fp,"%d",&cal[i])!=1)_exit(16);
    fclose(fp);
    if(!ui23_launcher_start(&host,cal))_exit(17);
    puts("UI23-OBS launcher started");
    int drained=0,connected=0,reopened=0;
    for(;;) {
        enum ui23_link_status result=ui23_launcher_step(inspect,NULL);
        if(result==UI23_LINK_LOST) {
            reset_bank_history();
            if(connected)printf("UI23-OBS disconnected phase=%d packets=%u\n",reopened,delivered);
            connected=drained=0;
            usleep(25000);
            continue;
        }
        if(!connected) {
            puts("UI23-OBS subscribed");
            connected=1;
        }
        if(result==UI23_MORE)continue;
        if(!drained) {
            puts("UI23-OBS drained");
            drained=1;
        }
        if(result==UI23_PRESENTED)_exit(13);
        if(compare_start && !reopened && delivered>=500) {
            // Intentional break in the lab only. A late client must never
            // keep the first session's cached power or parking status.
            ui23_launcher_stop();
            usleep(300000);
            reset_bank_history();
            wake=mode=ops=bank_reports=rev=secondary=delivered=0;
            last=reverse=-1;
            drained=connected=0;
            reopened=1;
            puts("UI23-OBS restarting");
            if(!ui23_launcher_start(&host,cal))_exit(18);
        }
    }
}

int main(int argc,char **argv) {
    if(argc==2 && !strcmp(argv[1],"--late"))compare_start=1;
    else if(argc!=1)return 19;
    pthread_t reader;
    setvbuf(stdout,NULL,_IONBF,0);
    if(pthread_create(&reader,NULL,listen23,NULL))return 14;
    return pthread_join(reader,NULL);
}
#endif
