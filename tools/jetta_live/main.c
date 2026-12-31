/* Companion to the OEM HMI. Only receives VMF. No input devices, sound
 * outputs, display handles, vehicle commands or user/device identifiers. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <pthread.h>
#include <time.h>
#include <math.h>
#include <unistd.h>
#include <sys/stat.h>
#include "live.h"
#include "signals23.h"
#include "panel.h"

#include "vmf23.h"

static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static struct live values;
static volatile sig_atomic_t done;
static unsigned received, used, faults, group_seen[256];
static int connected;
// Only envelope metadata. Record the first event and size observed per audio selector.
static unsigned audio_meta[2],wheel_events;
static int view;
#ifdef VST_TELEMETRY
#ifndef VST_ARM23_DISPLAY
static int write_view(int n) {
    if(n<0||n>=NUM_VIEWS23)return 2;
    if((n==MENU23||n==MORE23||n==VEHICLE23)&&access("/opt/vstudio/discover.raw",R_OK))return 2;
    FILE *f=fopen("view.new","w");
    if(!f)return 1;
    int ok=fputc('0'+n,f)!=EOF;
    return fclose(f)||!ok||rename("view.new","view");
}
static int select_view(const char *name) {
    for(int i=0;i<NUM_VIEWS23;i++)if(!strcmp(name,panel_pages[i]))return write_view(i);
    return 2;
}
#endif
static int read_view(void) {
    FILE *f=fopen("view","r");
#ifdef VST_ARM23_DISPLAY
    if(!f)return MENU23;
#else
    if(!f)return SPORT23;
#endif
    int n=fgetc(f)-'0';
    fclose(f);
    return n>=0&&n<NUM_VIEWS23?n:SPORT23;
}
#ifndef VST_ARM23_DISPLAY
static int coordinate(const char *v) {
    if(!*v||strlen(v)>3||strspn(v,"0123456789")!=strlen(v))return -1;
    return atoi(v);
}
#endif
#else
static const char *const panel_pages[]={"sport"};
static int read_view(void){return 0;}
#endif
static uint64_t now_ms(void) {
    struct timespec ts={0};
    clock_gettime(CLOCK_MONOTONIC,&ts);
    return (uint64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;
}
static void stop(int sig) { (void)sig; done=1; }

#ifdef VST_ARM23_DISPLAY
#include "priority23.h"

// Called with lock held. The receiver can withdraw the display while the
// renderer is busy. An empty file hands it to the OEM without repainting FM.
static enum ownership23 issued23;
static void revoke23(enum ownership23 owner) {
    if(owner==PANEL23 || owner==issued23)return;
    if(owner==OEM23) {
        int fd=open("display",O_CREAT|O_WRONLY|O_TRUNC|O_CLOEXEC,0600);
        if(fd>=0)close(fd);
        else unlink("display");
    } else unlink("display");
    issued23=owner;
}

static void renew23(const struct live *s,unsigned online,uint64_t sampled,unsigned revision) {
    unsigned ttl=lifetime23(s,online,sampled);
    struct stat st;
    int prepared=0;
    if(ttl && revision && !stat("panel.rgb",&st) && st.st_size==800*480*3) {
        FILE *lease=fopen("display.new","w");
        if(lease) {
            int written=fprintf(lease,"%u %u %d %u %u\n",(unsigned)sampled,revision,view,
                                (unsigned)st.st_ino,ttl);
            prepared=!fclose(lease)&&written>0;
        }
    }
    // Recheck live values, not just the snapshot taken before rasterization.
    pthread_mutex_lock(&lock);
    uint64_t now=now_ms();
    enum ownership23 owner=owner23(&values,connected,now);
    if(owner!=PANEL23)revoke23(owner);
    else if(!done && prepared && now-sampled<ttl && !rename("display.new","display"))
        issued23=PANEL23;
    else revoke23(UNKNOWN23);
    pthread_mutex_unlock(&lock);
}
#endif

static void *receive_loop(void *unused) {
    (void)unused;
    // One regular subscription. Never claim an exclusive observer slot.
    uint8_t buf[VMF23_CAPACITY];
    while(!done) {
        int h=vmf23_subscribe("jetta_panel");
        if (h<1) {sleep(1);continue;}
        pthread_mutex_lock(&lock);
        connected=1;
        pthread_mutex_unlock(&lock);
        while(!done) {
            int size=nw_vmf_receive(h,buf,sizeof buf);
            if(size<=0) break;
            if(size<26 || size>(int)sizeof buf || buf[0]!=2 || buf[24]+256*buf[25]>size-26) continue;
            pthread_mutex_lock(&lock);
            group_seen[buf[20]]++;
            if(buf[20]==63 && size>26 && (buf[26]==0 || buf[26]==4)){
                unsigned *meta=&audio_meta[buf[26]==4];
                if(!*meta)*meta=(buf[21]<<16)|buf[24]|(buf[25]<<8);
            }
            if(buf[20]==116&&buf[21]==1&&buf[24]+256*buf[25]>=2&&buf[26]==0x83)wheel_events++;
            received++;
            uint64_t received_at=now_ms();
            used+=consume_vmf(&values,buf,(size_t)size,received_at);
#ifdef VST_ARM23_DISPLAY
            revoke23(owner23(&values,connected,received_at));
#endif
            pthread_mutex_unlock(&lock);
        }
        pthread_mutex_lock(&lock);
        faults++;
        connected=0;
#ifdef VST_ARM23_DISPLAY
        revoke23(UNKNOWN23);
#endif
        invalidate_readings23(&values);
        pthread_mutex_unlock(&lock);
        nw_vmf_disconnect(h);
        sleep(1);
    }
    return NULL;
}

static void snapshot(struct live *current,unsigned *summary,uint64_t now) {
    pthread_mutex_lock(&lock);
    *current=values;
    summary[0]=connected;summary[1]=received;summary[2]=used;summary[3]=faults;
    summary[4]=group_seen[63];summary[5]=group_seen[42];summary[6]=group_seen[31];
    summary[7]=group_seen[52];summary[8]=group_seen[198];summary[9]=group_seen[162];
    summary[10]=audio_meta[0];summary[11]=audio_meta[1];summary[12]=wheel_events;
    summary[13]=group_seen[112];
    pthread_mutex_unlock(&lock);
    int standby=in_standby(current,now);
    for(int i=0;i<SIGNAL_COUNT;i++) {
        if(!available(current,i,now)||(standby&&i!=POWER_MODE))current->field[i]=(struct sample){0};
    }
}

static void metric23(FILE *f,const char *key,int valid,int value) {
    fprintf(f,",\"%s\":",key);
    if(valid)fprintf(f,"%d",value);else fputs("null",f);
}
// Converted, unit-checked readings in the guest's private status file.
// Never include the odometer, identifiers, or unconfirmed seat assignments.
static void data_status23(FILE *f,const struct live *s,uint64_t now,int online) {
    uint32_t bits=online?signal_bits23(s,now):0;
    fprintf(f,",\"signalMask\":%u",bits);
    metric23(f,"oilC",bits&16u,s->field[OIL_RAW].value-60);
    metric23(f,"instant10",bits&32u,s->field[MFA1_RATE].value);
    metric23(f,"instantUnit",bits&32u,s->field[MFA1_UNIT].value);
    for(int i=0;i<=1;i++) {
        const struct pq_trip23 t=pq_trip23(s,i,now);
        unsigned valid=(bits>>(6+4*i))&15;
        fprintf(f,",\"%s\":{\"valid\":%u",i?"longTerm":"sinceStart",valid);
        metric23(f,"km",valid&1,t.km);
        metric23(f,"minutes",valid&2,t.minutes);
        metric23(f,"kmh",valid&4,t.kmh);
        metric23(f,"kmPerLiter10",valid&8,t.km_l10);
        fputc('}',f);
    }
}

static void publish(const struct live *s,const unsigned *info,uint64_t now) {
    FILE *f=fopen("status.new","w");
    if(!f) return;
    fprintf(f,"{\"connected\":%u,\"messages\":%u,\"decoded\":%u,\"faults\":%u,"
              "\"groups\":{\"63\":%u,\"42\":%u,\"31\":%u,\"52\":%u,\"198\":%u,\"162\":%u,\"112\":%u}",
            info[0],info[1],info[2],info[3],info[4],info[5],info[6],info[7],info[8],info[9],info[13]);
    fprintf(f,",\"page\":\"%s\",\"audioMeta\":[[%u,%u],[%u,%u]]",panel_pages[view],
            info[10]>>16,info[10]&0xffff,info[11]>>16,info[11]&0xffff);
    fprintf(f,",\"wheelEvents\":%u",info[12]);
    static const char *const names[]={"kmh100","rpm4","temp10","volts100","seconds",NULL,
        "accessory","ignition","lights","night","pq162_2","reverse","power","rl","rr","passenger",
        "driver","trunk","hood","ops1","ops2","ops3","ops4","ops5","ops6","ops7","ops8","wheel","mute","volumeRaw","mute1","mute2","mute3",
        "exRpm4","exTempRaw","exReverse","exDim","balanceRight","faderRear"};
    // Keep the original allowlist. No raw trip fields or tentative climate values.
    _Static_assert(sizeof names/sizeof *names==BAL_REAR+1,"published field names");
    data_status23(f,s,now,info[0]);
    fprintf(f,",\"bapClimateCandidates\":%u",info[0]?(signal_bits23(s,now)>>14)&2047u:0);
    for(int i=0;i<=BAL_REAR;i++) if(names[i]) {
        fprintf(f,",\"%s\":",names[i]);
        if(available(s,i,now)) fprintf(f,"%d",s->field[i].value); else fputs("null",f);
    }
    fputs("}\n",f);
    int bad=ferror(f);
    if(!fclose(f)&&!bad) rename("status.new","status");
}

#ifdef VST_TELEMETRY
// QEMU companion: only the panel revision and the minimum state needed by
// Studio to yield to the OEM display. No incoming bytes on the console.
static void report23(const struct live *s,unsigned connected,uint64_t now,unsigned revision) {
#ifndef VST_ARM23_DISPLAY
    static int console=-1;
    if(console<0)console=open("/dev/console",O_WRONLY|O_NOCTTY|O_NONBLOCK);
#endif
    int parking=parking_active23(s);
    int values[]={POWER_MODE,REVERSE,EX_REVERSE,VOLUME_RAW,MUTE};
    int fields[5];
    for(int i=0;i<5;i++)
        fields[i]=available(s,values[i],now)?s->field[values[i]].value:-1;
    char line[100];
    int n=snprintf(line,sizeof line,"VST-VMF23 %u %d %d %d %d %d %d %d %u END\n",
        connected,fields[0],fields[1],fields[2],parking,fields[3],fields[4],view,revision);
#ifdef VST_ARM23_DISPLAY
    // Only the test launcher routes stderr to a serial log. No device handle.
    if(n>0&&(size_t)n<sizeof line) (void)write(STDERR_FILENO,line,(size_t)n);
    fprintf(stderr,"VST-DATA23 %u END\n",connected?signal_bits23(s,now):0);
#else
    if(console>=0&&n>0&&(size_t)n<sizeof line && write(console,line,n)<0){close(console);console=-1;}
#endif
}
#endif

int main(int argc,char **argv) {
    umask(0077);
    if(chdir("/tmp/jetta-panel")!=0) return 1;
#ifdef VST_ARM23_DISPLAY
    (void)argv;
#else
    if(argc==2 && !strcmp(argv[1],"capture")) return encode_frame();
#ifdef VST_TELEMETRY
    if(argc==3 && !strcmp(argv[1],"page")) return select_view(argv[2]);
    if(argc==4 && !strcmp(argv[1],"tap"))
        return write_view(panel_route23(read_view(),coordinate(argv[2]),coordinate(argv[3])));
    if(argc!=1||!load_discover23())return 2;
#endif
#endif
    if(argc!=1)return 2;
#ifndef VST_ARM23_DISPLAY
    if(!load_font())return 2;
#endif
    signal(SIGTERM,stop); signal(SIGINT,stop);
    pthread_t listener;
    if(pthread_create(&listener,NULL,receive_loop,NULL)) return 3;
#ifdef VST_ARM23_DISPLAY
    // Subscribe to power first. Render into private memory only, independently
    // of tuning, the presentation client, and the stock display's foreground.
    int loaded=0;
#endif
    // Give metadata separate slots, including the last signal in the enum.
    enum { KEY_AUDIO=SIGNAL_COUNT+1, KEY_VIEW, KEY_SUSPENDED, KEY_LAYOUT, KEY_COUNT };
    int previous[KEY_COUNT]={-1};
    uint64_t last_status=0;
#ifdef VST_TELEMETRY
    unsigned revision=0;
#endif
    while(!done) {
        uint64_t now=now_ms();
        struct live s;
        unsigned stats[14];
        snapshot(&s,stats,now);
#ifdef VST_ARM23_DISPLAY
        if(!stats[0] || !available(&s,POWER_MODE,now) || in_standby(&s,now)) {
            // The receive thread revokes display leases on standby or disconnect.
            // Force a fresh private frame after every return to a running mode.
            previous[0]=-1;
            if(!last_status || now-last_status>=500) {
                publish(&s,stats,now);
                fprintf(stderr,"VST-DATA23 0 END\n");
                last_status=now;
            }
            usleep(100000);
            continue;
        }
        if(!loaded) {
            if(!load_discover23() || !art || !load_font())return 2;
            loaded=1;
        }
#endif
        int target=read_view();
        int key[KEY_COUNT]={stats[0]};
        key[KEY_VIEW]=target;
        key[KEY_SUSPENDED]=s.hmi_suspended;
        key[KEY_LAYOUT]=s.parking_layout;
        for(int i=0;i<EX_RPM4;i++) {
            key[i+1]=-99999;
            reading23(&s,i,now,&key[i+1]);
        }
        key[PQ_DIM23+1]=available(&s,PQ_DIM23,now)?s.field[PQ_DIM23].value:-99999;
#ifdef VST_TELEMETRY
        key[EX_REVERSE+1]=available(&s,EX_REVERSE,now)?s.field[EX_REVERSE].value:-99999;
        for(int i=MFA1_RATE;i<=OIL_ERROR;i++)key[i+1]=available(&s,i,now)?s.field[i].value:-99999;
        key[BAP_TEMP_L100+1]=(int)climate_candidates23(&s,now);
        int backing=(available(&s,REVERSE,now)&&s.field[REVERSE].value) ||
                    (available(&s,EX_REVERSE,now)&&s.field[EX_REVERSE].value);
        key[KEY_AUDIO]=update_audio23(&panel_audio23,&s,stats[0]&&!backing,now);
#endif
        int changed=memcmp(key,previous,sizeof key);
        int rendered=!changed || render(&s,stats[0],now,target);
        if(changed && rendered) {
            memcpy(previous,key,sizeof key);
            view=target;
#ifdef VST_TELEMETRY
            revision++;
#ifdef VST_ARM23_DISPLAY
            if(revision==1)fprintf(stderr,"UI23 private frame %s %zu bytes\n",
                                   panel_pages[view],sizeof pixels);
#endif
#endif
        }
        if(changed || now-last_status>=500) {
#ifdef VST_ARM23_DISPLAY
            renew23(&s,stats[0],now,rendered?revision:0);
#endif
            publish(&s,stats,now);
#ifdef VST_TELEMETRY
            report23(&s,stats[0],now,revision);
#endif
            last_status=now;
        }
        usleep(100000);
    }
    unlink("display");unlink("panel.rgb");unlink("status");unlink("view");
    return 0;
}
