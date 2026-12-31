// Screen mirroring receiver for the radio (Waze, or any other app of the
// iPhone, without CarPlay). The AirPlay side is UxPlay's library, GPL-3.0.
// State goes to $T23_RUN/status; orders come from the FIFO $T23_RUN/cmd:
// 's' the page is on screen (repeated), 'h' leave the plane.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <time.h>
#include "screen23.h"
#include "sound23.h"
#include "raop.h"
#include "mdns23.h"
#include "dnssd.h"
#include "stream.h"
#include "logger.h"
enum { SHOW_MS=3000 };

static volatile sig_atomic_t leaving;
static volatile int clients,lost,broken;
static volatile uint32_t pictured;
static volatile int source_w,source_h;
static char run_dir[128];

static uint32_t ms23(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000)|1u;
}
static void quit23(int n) {(void)n;leaving=1;}

// The threads of the video library report here. Nothing on this side watches them.
__attribute__((visibility("default"))) void *CarPlaySystemRegisterThread(const char *name) {(void)name;return NULL;}
__attribute__((visibility("default"))) void CarPlaySystemUnregisterThread(void *t) {(void)t;}
__attribute__((visibility("default"))) void CarPlaySystemHeartbeatThread(void *t) {(void)t;}
__attribute__((visibility("default"))) int CarPlaySystemGetHeartbeatInterval(void) {return 5;}

static int load23(const char *path) {
    void *lib=dlopen(path,RTLD_LAZY|RTLD_LOCAL);
    if(!lib){fprintf(stderr,"tela23: %s\n",dlerror());return -1;}
    struct { const char *name; void *to; } want[]={
        {"CarPlayScreenCreate",&screen23.lib.create},{"CarPlayScreenFinalize",&screen23.lib.finalize},
        {"CarPlayScreenStart",&screen23.lib.start},{"CarPlayScreenStop",&screen23.lib.stop},
        {"CarPlayScreenProcessHeader",&screen23.lib.header},{"CarPlayScreenProcessData",&screen23.lib.data},
        {"IpuCreate",&screen23.lib.ipu_create},{"IpuDestroy",&screen23.lib.ipu_destroy},
        {"IpuOutputFrame",&screen23.lib.ipu_frame}};
    for(unsigned i=0;i<sizeof want/sizeof *want;i++){
        void *f=dlsym(lib,want[i].name);
        if(!f){fprintf(stderr,"tela23: %s is missing\n",want[i].name);return -1;}
        memcpy(want[i].to,&f,sizeof f);
    }
    return 0;
}

static void on_video(void *c,raop_ntp_t *n,video_decode_struct *d) {
    (void)c;(void)n;
    if(d->is_h265)return;
    if(picture23(d->data,d->data_len,source_w,source_h)){pictured=ms23();broken=0;}
    else if(first_type23(d->data,d->data_len)==7)broken=1;
}
static void on_size(void *c,float *ws,float *hs,float *w,float *h) {
    (void)c;(void)ws;(void)hs;
    source_w=(int)*w;source_h=(int)*h;
}
static void on_audio(void *c,raop_ntp_t *n,audio_decode_struct *d) {(void)c;(void)n;play23(d->ct,d->data,d->data_len);}
static void on_volume(void *c,float v) {(void)c;volume23(v);}
static double on_first_volume(void *c) {(void)c;return 0.0;}
static int on_codec(void *c,video_codec_t k) {(void)c;return k==VIDEO_CODEC_H265?-1:0;}
static void on_connect(void *c) {(void)c;__sync_fetch_and_add(&clients,1);}
static void on_leave(void *c) {(void)c;if(__sync_sub_and_fetch(&clients,1)<=0){pictured=0;end23();}}
static void on_lost(void *c,int why) {(void)c;(void)why;lost=1;}
static void on_reset(void *c,reset_type_t t) {(void)c;(void)t;pictured=0;}
static void on_request(void *c,char *id,char *model,char *name,bool *admit) {(void)c;(void)id;(void)model;(void)name;*admit=true;}
static bool on_known(void *c,const char *pk) {(void)c;(void)pk;return true;}
static void nothing(void *c) {(void)c;}
static void on_register(void *c,const char *a,const char *b,const char *d) {(void)c;(void)a;(void)b;(void)d;}
static void on_bytes(void *c,const void *b,int n) {(void)c;(void)b;(void)n;}
static void on_remote(void *c,const char *a,const char *b) {(void)c;(void)a;(void)b;}
static void on_progress(void *c,uint32_t *a,uint32_t *b,uint32_t *d) {(void)c;(void)a;(void)b;(void)d;}
static void on_format(void *c,unsigned char *t,unsigned short *s,bool *u,bool *m,uint64_t *f) {(void)c;(void)t;(void)s;(void)u;(void)m;(void)f;}
static void on_running(void *c,bool on) {(void)c;if(!on){pictured=0;end23();}}
static void on_pin(void *c,char *pin) {(void)c;(void)pin;}
static const char *on_password(void *c,int *n) {(void)c;*n=0;return NULL;}
static void on_log(void *c,int level,const char *text) {(void)c;if(level<=LOGGER_WARNING)fprintf(stderr,"%s\n",text);}

static void say23(const char *word) {
    static char last[16];
    char a[160],b[160];
    if(!strcmp(word,last))return;
    snprintf(last,sizeof last,"%s",word);
    snprintf(a,sizeof a,"%s/status.new",run_dir);snprintf(b,sizeof b,"%s/status",run_dir);
    FILE *f=fopen(a,"w");
    if(!f)return;
    fprintf(f,"%s\n",word);
    if(!fclose(f))rename(a,b);
}

int main(int argc,char **argv) {
    const char *name="Jetta UI23",*lib="libCarPlayPlatformScreen.so",*key="",*ip="192.168.23.1",*dir=getenv("T23_RUN");
    uint8_t mac[6]={2,0x23,0x23,0x23,0x23,0x23};
    char id[18],fifo[160];
    int probe=0;
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"--probe"))probe=1;
        else if(i+1<argc && !strcmp(argv[i],"--name"))name=argv[++i];
        else if(i+1<argc && !strcmp(argv[i],"--lib"))lib=argv[++i];
        else if(i+1<argc && !strcmp(argv[i],"--key"))key=argv[++i];
        else if(i+1<argc && !strcmp(argv[i],"--ip"))ip=argv[++i];
        else if(i+1<argc && !strcmp(argv[i],"--mac")){
            unsigned m[6];
            if(sscanf(argv[++i],"%x:%x:%x:%x:%x:%x",m,m+1,m+2,m+3,m+4,m+5)!=6)return 2;
            for(int k=0;k<6;k++)mac[k]=(uint8_t)m[k];
        }else return 2;
    }
    if(!inet_aton(ip,(struct in_addr *)&mdns23.ip))return 2;
    signal(SIGPIPE,SIG_IGN);signal(SIGTERM,quit23);signal(SIGINT,quit23);
    if(load23(lib))return 3;
    if(probe){puts("tela23: video library ready");return 0;}
    snprintf(run_dir,sizeof run_dir,"%s",dir?dir:"/tmp/tela23");
    snprintf(fifo,sizeof fifo,"%s/cmd",run_dir);
    snprintf(id,sizeof id,"%02x:%02x:%02x:%02x:%02x:%02x",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);

    raop_callbacks_t cb;
    memset(&cb,0,sizeof cb);
    cb.audio_process=on_audio;cb.video_process=on_video;cb.video_pause=nothing;cb.video_resume=nothing;
    cb.conn_feedback=nothing;cb.conn_reset=on_lost;cb.video_reset=on_reset;cb.conn_init=on_connect;cb.conn_destroy=on_leave;
    cb.audio_flush=nothing;cb.video_flush=nothing;cb.audio_set_client_volume=on_first_volume;cb.audio_set_volume=on_volume;
    cb.audio_set_metadata=on_bytes;cb.audio_set_coverart=on_bytes;cb.audio_stop_coverart_rendering=nothing;
    cb.audio_remote_control_id=on_remote;cb.audio_set_progress=on_progress;cb.audio_get_format=on_format;
    cb.video_report_size=on_size;cb.mirror_video_running=on_running;cb.report_client_request=on_request;cb.display_pin=on_pin;
    cb.register_client=on_register;cb.check_register=on_known;cb.passwd=on_password;cb.export_dacp=on_remote;cb.video_set_codec=on_codec;

    raop_t *raop=raop_init(&cb);
    int error=0;
    if(!raop)return 4;
    raop_set_log_callback(raop,on_log,NULL);
    raop_set_log_level(raop,LOGGER_WARNING);
    if(raop_init2(raop,1,id,key))return 4;
    raop_set_plist(raop,"width",800);raop_set_plist(raop,"height",480);
    raop_set_plist(raop,"refreshRate",30);raop_set_plist(raop,"maxFPS",30);raop_set_plist(raop,"overscanned",0);
    unsigned short tcp[2]={0,0},udp[3]={0,0,0},port;
    raop_set_tcp_ports(raop,tcp);raop_set_udp_ports(raop,udp);
    port=raop_get_port(raop);
    if(raop_start_httpd(raop,&port)<0)return 4;
    raop_set_port(raop,port);
    dnssd_t *dns=dnssd_init(name,(int)strlen(name),(const char *)mac,6,&error,0);
    if(!dns || error){fprintf(stderr,"tela23: no name service, error %d\n",error);return 5;}
    // UxPlay's defaults: no HLS, no H.265, no web video.
    static const uint8_t on[]={1,2,5,6,7,9,10,11,12,13,14,15,16,17,18,19,20,21,22,25,27,28,30};
    for(int b=0;b<64;b++)dnssd_set_airplay_features(dns,b,0);
    for(unsigned i=0;i<sizeof on;i++)dnssd_set_airplay_features(dns,on[i],1);
    raop_set_dnssd(raop,dns);
    if((error=dnssd_register_raop(dns,port)) || (error=dnssd_register_airplay(dns,port))){
        fprintf(stderr,"tela23: name service refused, error %d\n",error);
        return 5;
    }
    int cmd=open(fifo,O_RDWR|O_NONBLOCK);
    uint32_t shown=0;
    if(cmd<0)return 6;
    while(!leaving){
        struct pollfd p={cmd,POLLIN,0};
        char c[32];
        const int n=poll(&p,1,250)>0?(int)read(cmd,c,sizeof c):0;
        const uint32_t now=ms23();
        for(int i=0;i<n;i++)if(c[i]=='s')shown=now;else if(c[i]=='h')shown=0;
        if(shown && now-shown>SHOW_MS)shown=0;               // the interface stopped asking
        const uint32_t last=pictured;
        visible23(shown!=0);
        // A still screen sends no pictures, so only the end of the session hides it.
        say23(broken?"no-video":last?"showing":clients>0?"linked":"waiting");
        if(lost){
            lost=0;pictured=0;
            raop_stop_httpd(raop);
            end23();
            port=raop_get_port(raop);
            raop_start_httpd(raop,&port);
            raop_set_port(raop,port);
        }
    }
    dnssd_unregister_raop(dns);dnssd_unregister_airplay(dns);
    raop_destroy(raop);dnssd_destroy(dns);
    end23();sound_close23();
    return 0;
}
