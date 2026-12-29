/* Isolated LS integration test. No display owner is present in this process.
 * Never fabricate ownership. Report the VMF side independently. */
#include "igdt23.h"
#include "surface23.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static uint64_t clock_ms(void *ctx) {
    (void)ctx;
    struct timespec ts;
    if(clock_gettime(CLOCK_MONOTONIC,&ts))return UINT64_MAX;
    return (uint64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;
}
int main(int argc,char **argv) {
    setvbuf(stdout,NULL,_IONBF,0);
    if(argc==2 && !strcmp(argv[1],"--preload")) {
        // Inflate the immutable artwork while the OS boots. The private
        // lab marker gates the passive listener only. Never request focus.
        if(!ui23_preload())return 1;
        puts("UI23-OBS artwork ready");
        unsigned attempts=0;
        while(access("/tmp/ui23-service-ready",F_OK)) {
            if(++attempts>1200)return 1;
            usleep(100000);
        }
    } else if(argc!=1)return 1;
    if(!ui23_native_prepare(NULL,clock_ms))return 1;
    puts("UI23-OBS native loaded");
    puts("UI23-OBS waiting for page owner");
    int online=0,previous=-1;
    unsigned last_gaps=~0u;
    for(;;) {
        int state=ui23_igdt_pump();
        if(state==UI23_OFFLINE) {
            if(online) {puts("UI23-OBS disconnected");return 1;}
            usleep(25000);
            continue;
        }
        if(!online) {
            online=1;
            puts("UI23-OBS subscribed");
        }
        if(state==UI23_VISIBLE || ui23_native_target()) {
            puts("UI23-OBS unexpected focus");
            return 11;
        }
        if(state==UI23_PENDING)continue;
        int vehicle=ui23_vehicle_status();
        unsigned gaps=ui23_vehicle_gaps();
        if(gaps!=last_gaps) {
            printf("UI23-OBS gaps=%u%s%s%s%s%s%s%s%s\n",gaps,
                   gaps&UI23_NO_CLOCK?" clock":"",
                   gaps&UI23_SUSPENDED?" suspended":"",
                   gaps&UI23_NO_POWER?" power":"",
                   gaps&UI23_STANDBY?" standby":"",
                   gaps&UI23_NO_FRONT?" front":"",
                   gaps&UI23_NO_REAR?" rear":"",
                   gaps&UI23_NO_REVERSE?" reverse":"",
                   gaps&UI23_NO_EX_REVERSE?" ex-reverse":"");
            last_gaps=gaps;
        }
        if(vehicle!=previous) {
            puts(vehicle==UI23_PARKING ? "UI23-OBS vehicle=parking" :
                 vehicle==UI23_CLEAR ? "UI23-OBS vehicle=clear" : "UI23-OBS vehicle=waiting");
            previous=vehicle;
        }
        usleep(12500);
    }
}
