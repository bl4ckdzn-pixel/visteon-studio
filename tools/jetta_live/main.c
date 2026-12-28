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
#include "panel.h"

extern int nw_vmf_connect(const char *, int, int, int, int);
extern int nw_vmf_register_msg_group(int, uint16_t, uint8_t *);
extern int nw_vmf_receive(int, void *, int);
extern int nw_vmf_disconnect(int);

static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static struct live values;
static volatile sig_atomic_t done;
static unsigned received, used, faults, group_seen[256];
static int connected;
static uint64_t now_ms(void) {
    struct timespec ts={0};
    clock_gettime(CLOCK_MONOTONIC,&ts);
    return (uint64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;
}
static void stop(int sig) { (void)sig; done=1; }

static void *receive_loop(void *unused) {
    (void)unused;
    // One regular subscription. Never claim an exclusive observer slot.
    uint8_t groups[]={12,16,112,116,162,63,42,31,52,198};
    uint8_t buf[4096];
    while(!done) {
        int h=nw_vmf_connect("jetta_panel",0,0,100,sizeof buf);
        if (h<1) {sleep(1);continue;}
        if (nw_vmf_register_msg_group(h,sizeof groups,groups)!=0) {
            nw_vmf_disconnect(h);sleep(2);continue;
        }
        pthread_mutex_lock(&lock);
        connected=1;
        pthread_mutex_unlock(&lock);
        while(!done) {
            int size=nw_vmf_receive(h,buf,sizeof buf);
            if(size<=0) break;
            if(size<26 || size>(int)sizeof buf || buf[0]!=2 || buf[24]+256*buf[25]>size-26) continue;
            pthread_mutex_lock(&lock);
            group_seen[buf[20]]++;
            received++;
            used+=consume_vmf(&values,buf,(size_t)size,now_ms());
            pthread_mutex_unlock(&lock);
        }
        pthread_mutex_lock(&lock);
        faults++;
        connected=0;
        memset(&values,0,sizeof values);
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
    pthread_mutex_unlock(&lock);
    for(int i=0;i<SIGNAL_COUNT;i++) if(!available(current,i,now)) current->field[i]=(struct sample){0};
}

static void publish(const struct live *s,const unsigned *info,uint64_t now) {
    FILE *f=fopen("status.new","w");
    if(!f) return;
    fprintf(f,"{\"connected\":%u,\"messages\":%u,\"decoded\":%u,\"faults\":%u,"
              "\"groups\":{\"63\":%u,\"42\":%u,\"31\":%u,\"52\":%u,\"198\":%u,\"162\":%u}",
            info[0],info[1],info[2],info[3],info[4],info[5],info[6],info[7],info[8],info[9]);
    static const char *const names[]={"kmh100","rpm4","temp10","volts100","seconds",NULL,
        "accessory","ignition","lights","night","handbrake","reverse","power","rl","rr","passenger",
        "driver","trunk","hood","ops1","ops2","ops3","ops4","ops5","ops6","ops7","ops8","wheel","mute"};
    _Static_assert(sizeof names/sizeof *names==SIGNAL_COUNT,"field names");
    for(int i=0;i<SIGNAL_COUNT;i++) if(names[i]) {
        fprintf(f,",\"%s\":",names[i]);
        if(available(s,i,now)) fprintf(f,"%d",s->field[i].value); else fputs("null",f);
    }
    fputs("}\n",f);
    int bad=ferror(f);
    if(!fclose(f)&&!bad) rename("status.new","status");
}

int main(int argc,char **argv) {
    umask(0077);
    if(chdir("/tmp/jetta-panel")!=0) return 1;
    if(argc==2 && !strcmp(argv[1],"capture")) return encode_frame();
    if(argc!=1 || !load_font()) return 2;
    signal(SIGTERM,stop); signal(SIGINT,stop);
    pthread_t listener;
    if(pthread_create(&listener,NULL,receive_loop,NULL)) return 3;
    int previous[SIGNAL_COUNT+1]={-1};
    uint64_t last_status=0;
    while(!done) {
        uint64_t now=now_ms();
        struct live s;
        unsigned stats[10];
        snapshot(&s,stats,now);
        int key[SIGNAL_COUNT+1]={stats[0]};
        for(int i=0;i<SIGNAL_COUNT;i++) key[i+1]=available(&s,i,now)?s.field[i].value:-99999;
        int changed=memcmp(key,previous,sizeof key);
        if(changed && render(&s,stats[0],now)) memcpy(previous,key,sizeof key);
        if(changed || now-last_status>=500) {publish(&s,stats,now);last_status=now;}
        usleep(100000);
    }
    unlink("panel.rgb");unlink("status");
    return 0;
}
