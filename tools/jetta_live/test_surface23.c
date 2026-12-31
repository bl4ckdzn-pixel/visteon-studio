/* Native host-side tests. The grant is a test double, never a vehicle signal. */
#include "surface23.h"
#include <stdint.h>
#ifdef NDEBUG
#error "UI23 tests require active assertions. Compile with -UNDEBUG."
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

static FILE *record;
struct fixture {
    uint64_t now, authorized, serial, deadline, releases, draws, checksum;
    int revoke_after, fail, expire_after;
};
static uint64_t milliseconds(void *p) {
    struct fixture *f=p;
    if(f->expire_after && !--f->expire_after)f->now=f->deadline;
    return f->now;
}
static uint64_t authorized(void *p) {
    struct fixture *f=p;
    if(f->revoke_after && !--f->revoke_after)f->authorized=0;
    return f->authorized;
}
static uint64_t longest=1300; // the primary menu holds a frame for up to 5 s
static int present(void *p,uint64_t serial,const uint8_t *rgb,uint64_t until) {
    struct fixture *f=p;
    assert(serial && serial==f->authorized && until>f->now && until-f->now<=longest);
    if(f->fail)return 0;
    f->deadline=until;
    f->draws++;
    if(record)assert(fwrite(rgb,1,800*480*3,record)==800*480*3);
    uint64_t sum=0;
    for(size_t i=0;i<800*480*3;i+=17)sum=sum*31+rgb[i];
    assert(sum);
    f->checksum=sum;
    return 1;
}
static void release(void *p,uint64_t serial) {
    struct fixture *f=p;
    assert(serial);
    f->releases++;
    if(serial==f->authorized)f->authorized=0;
}
static struct fixture f={.now=100};
static int offer(void) {
    f.authorized=++f.serial;
    return ui23_foreground(f.serial);
}
static void acquire(void) {assert(offer());assert(ui23_draw());}
static void blocked(void) {
    uint64_t count=f.draws;
    assert(!ui23_draw() && f.draws==count && !f.authorized);
    assert(!ui23_foreground(f.serial));
}
static void report(uint8_t group,uint8_t event,const uint8_t *data,size_t n) {
    uint8_t bytes[64]={2};
    assert(n<=sizeof bytes-26);
    bytes[20]=group;bytes[21]=event;bytes[24]=n;
    memcpy(bytes+26,data,n);
    ui23_receive(bytes,26+n);
}
#define FEED(g,e,...) do {const uint8_t d[]={__VA_ARGS__};report(g,e,d,sizeof d);}while(0)
static void readings(void) {
    FEED(12,1,3);
    FEED(162,6,0,0,0,0,0,0,0);
    FEED(198,0,1,0,0xae,0,0,0,0);
}
// Only for a new session with no latched parking activity.
static void clear_session(void) {
    readings();
    assert(ui23_vehicle_status()==UI23_WAITING);
    FEED(112,1,1,255,255,255,255);
    assert(ui23_vehicle_status()==UI23_WAITING);
    FEED(112,1,3,255,255,255,255);
    assert(ui23_vehicle_status()==UI23_CLEAR);
}
static void boot_priority(void) {
    assert(!ui23_signal_mask());
    assert(ui23_vehicle_gaps()==(UI23_NO_FRONT|UI23_NO_REAR|UI23_NO_POWER|
                                 UI23_NO_REVERSE|UI23_NO_EX_REVERSE));
    readings();
    assert(ui23_vehicle_gaps()==(UI23_NO_FRONT|UI23_NO_REAR));
    assert(ui23_vehicle_status()==UI23_WAITING && !offer());
    FEED(112,1,0x4b,2,0,0);
    FEED(112,1,3,255,255,255,255);
    FEED(112,1,3,255,255,255,255);
    assert(ui23_vehicle_gaps()==UI23_NO_FRONT);
    assert(ui23_vehicle_status()==UI23_WAITING);
    f.authorized=++f.serial;
    assert(!ui23_draw_granted() && !f.authorized && !f.draws);
    ui23_touch(f.serial,UI23_DOWN,310,300);
    f.authorized=++f.serial; // issued before the missing report
    FEED(112,1,1,255,255,255,255);
    assert(!ui23_vehicle_gaps());
    assert(ui23_signal_mask()==(3u<<25));
    FEED(112,1,0x4c,1,6,15,15,15);
    assert(ui23_signal_mask()==((3u<<25)|(1u<<24)));
    FEED(112,1,0x4c,1);
    assert(ui23_signal_mask()==(3u<<25));
    assert(ui23_vehicle_status()==UI23_CLEAR && !f.authorized);
    blocked();
    FEED(12,4,5,0,0,0);
    FEED(198,0,1,2,0xbd,0,0,0,125,0,0,0,0);
    assert(ui23_signal_mask()==((3u<<25)|(3u<<27)|4u));
    blocked();
    FEED(198,0,2,2,0xbd,1,0); // restore the no-temperature menu fixture
    FEED(12,4,15,0,0,0);
    assert(ui23_signal_mask()==(3u<<25));
    FEED(112,1,0x0c,4,4,4,4);
    assert(ui23_vehicle_status()==UI23_PARKING && !offer());
    FEED(112,1,0x0c,4,4,0,0);
    assert(ui23_signal_mask()&(1u<<31));
    assert(ui23_vehicle_status()==UI23_WAITING && !offer());
    FEED(112,1,3,255,255,255,255);
    assert(ui23_vehicle_status()==UI23_WAITING && !offer());
    FEED(112,1,1,255,255,255,255);
    assert(ui23_vehicle_status()==UI23_CLEAR && !f.authorized);
    puts("Boot waits for both 8K banks and retires early grants OK");
}
static uint64_t tap(int x,int y) {
    ui23_touch(f.serial,UI23_DOWN,x,y);
    ui23_touch(f.serial,UI23_UP,x,y);
    assert(ui23_draw());
    while(ui23_animating()){f.now+=60;assert(ui23_draw());}   // the page at rest
    return f.checksum;
}

// Exercise the four open/return cycles reported by the launcher project.
// The test host models grants only. It does not emulate OEM authentication.
static void relaunches(const struct ui23_host *host,const char *font,const char *atlas,uint64_t menu) {
    for(int i=0;i<4;i++) {
        uint64_t old=f.serial,before=f.draws,releases=f.releases;
        ui23_touch(old,UI23_DOWN,310,300);
        ui23_stop();
        assert(f.releases==releases+1 && !f.authorized);
        assert(ui23_start(host,font,atlas));
        clear_session();
        f.authorized=old;
        assert(!ui23_draw_granted() && !f.authorized);
        f.authorized=old-1;
        assert(!ui23_draw_granted() && !f.authorized && f.draws==before);
        f.authorized=++f.serial;
        assert(ui23_draw_granted());
        ui23_touch(old,UI23_UP,310,300);
        ui23_touch(f.serial,UI23_UP,310,300);
        assert(ui23_draw_granted() && f.checksum==menu);
    }
    // A direct handoff without a zero sample must not carry the old tap.
    uint64_t old=f.serial;
    ui23_touch(old,UI23_DOWN,310,300);
    f.authorized=++f.serial;
    assert(ui23_draw_granted() && f.authorized==f.serial);
    ui23_touch(old,UI23_UP,310,300);
    ui23_touch(f.serial,UI23_UP,310,300);
    assert(ui23_draw_granted() && f.checksum==menu);
    // Discard the incoming offer too if the time source fails during handoff.
    f.now--;
    f.authorized=++f.serial;
    assert(!ui23_draw_granted() && !f.authorized);
    f.now++;
    clear_session();
    f.authorized=f.serial;
    assert(!ui23_draw_granted() && !f.authorized);
    acquire();
    puts("Four restart cycles, stale input, direct handoff and clock failure OK");
}

static void parking_interruptions(void) {
    // A button activation and both banks can overlap. Silence and clipped
    // reports must not count as explicit clear events.
    FEED(112,1,0x4b,2,1,0);
    FEED(112,1,1,255,20,255,255);
    FEED(112,1,3,255,255,255,5);
    blocked();
    FEED(112,1,0x4b,2,0,0);
    FEED(112,1,1,255,255,255,255);
    assert(!offer());
    FEED(112,1,3,255);
    readings();
    assert(ui23_vehicle_status()==UI23_PARKING && !offer());
    FEED(112,1,3,255,255,255,255);
    assert(ui23_vehicle_status()==UI23_WAITING && !offer());
    FEED(112,1,1,255,255,255,255);
    blocked();
    acquire();
    // These frames have the declared length but are semantically short.
    const uint8_t invalid[][9]={
        {112,1,3,0x4b,2,1}, {112,1,2,1,10}, {112,1,4,3,255,255,255},
        {162,6,6,0,0,0,0,0,0}, {198,0,6,1,0,0xae,0,0,0}, {12,1,0},
        {112,1,4,5,0,0,0}, {112,1,4,7,0,0,0}, {112,1,2,0x4b,1},
        {112,1,2,0x59,1}, {112,1,3,0x59,2,0}, {112,1,3,0x59,1,6}
    };
    for(size_t i=0;i<sizeof invalid/sizeof *invalid;i++) {
        const uint8_t *b=invalid[i];
        report(b[0],b[1],b+3,b[2]);
        assert(!f.authorized && !offer());
        readings();
        FEED(112,1,0x4b,2,0,0);
        FEED(112,1,1,255,255,255,255);
        assert(ui23_vehicle_status()==UI23_WAITING && !offer());
        FEED(112,1,3,255,255,255,255);
        blocked();
        acquire();
    }
    // Requested before reverse, then acknowledged. Neither cleared distances
    // nor a close request release the HMI. Both fault banks are independent.
    FEED(112,1,0x59,1,2);
    blocked();
    FEED(112,1,0x59,1,0);
    FEED(112,1,0x4b,2,0,0);
    assert(ui23_vehicle_status()==UI23_PARKING && !offer());
    FEED(112,1,0x59,2,0,0);
    acquire();
    FEED(112,1,0x4b,1,1);
    blocked();
    FEED(112,1,0x4b,0,2);
    FEED(112,1,0x4b,1,0);
    assert(ui23_vehicle_status()==UI23_PARKING && !offer());
    FEED(112,1,5,1,0,0,0);
    FEED(112,1,7,0,0,0,1);
    FEED(112,1,0x4b,2,0,0);
    assert(!offer());
    FEED(112,1,5,0,0,0,0);
    assert(!offer());
    FEED(110,200,1);
    FEED(112,1,7,0,0,0,0);
    FEED(110,200,2);
    readings();
    FEED(112,1,1,255,255,255,255);
    FEED(112,1,3,255,255,255,255);
    assert(ui23_vehicle_status()==UI23_PARKING && !offer());
    FEED(112,1,7,0,0,0,0);
    assert(!ui23_draw_granted());
    acquire();
    FEED(112,1,0x4b,0,1);
    blocked();
    FEED(112,1,0x4b,2,0,0);
    acquire();
    puts("ParkPilot popup requests, independent sensor faults and standby OK");
    FEED(198,0,1,0,0xbd); // short temperature, not reverse
    assert(ui23_draw_granted());
    puts("Overlapping OPS signals and incomplete priority reports OK");
}
static void wake_cycle(uint64_t menu) {
    // The pending offer was never drawn. Both parking edges arrive
    // between two ticks of the renderer.
    ui23_background();
    uint64_t before=f.draws;
    f.authorized=++f.serial;
    FEED(112,1,0x4b,2,1,0);
    FEED(112,1,0x4b,2,0,0);
    assert(!ui23_draw_granted() && !f.authorized && f.draws==before);
    f.authorized=f.serial;
    assert(!ui23_draw_granted() && !f.authorized);
    acquire();
    uint64_t old=f.serial;
    ui23_touch(old,UI23_DOWN,310,300);
    FEED(110,217,1); // health check
    FEED(33,200,1);  // Bluetooth wake target
    assert(f.authorized==old);
    FEED(110,200,1); // HMI idle
    assert(!f.authorized);
    readings();      // stale RUN while HMI is idle
    assert(!offer());
    f.authorized=++f.serial;
    FEED(110,200,2); // wake requested, not an authorization
    assert(!f.authorized && !offer());
    clear_session();
    assert(!ui23_draw_granted());
    f.authorized=++f.serial;
    assert(ui23_draw_granted() && f.checksum==menu);
    ui23_touch(old,UI23_UP,310,300);
    ui23_touch(f.serial,UI23_UP,310,300);
    assert(ui23_draw_granted() && f.checksum==menu);
    // An interrupted wake must also yield to proximity, even with no reverse.
    FEED(110,200,3);
    FEED(112,1,3,255,11,255,255);
    FEED(112,1,3,255,255,255,255); // idle report cannot dismiss proximity
    FEED(110,200,2);
    readings();
    FEED(112,1,1,255,255,255,255);
    assert(ui23_vehicle_status()==UI23_PARKING && !offer());
    FEED(112,1,3,255,255,255,255);
    acquire();
    // A second wake request can arrive without an idle notification.
    FEED(110,200,2);
    blocked();
    assert(!offer());
    clear_session();
    acquire();
    FEED(110,200,0xff);
    readings();
    assert(!offer());
    FEED(110,200,2);
    uint8_t incomplete[26]={[0]=2,[20]=110,[21]=200};
    ui23_receive(incomplete,sizeof incomplete);
    readings();
    assert(!offer());
    FEED(110,200,2);
    f.authorized=++f.serial; // an offer before both reverse readings
    clear_session();
    assert(!f.authorized && !ui23_draw_granted());
    acquire();
    puts("HMI wake requests, pending grants and parking between draws OK");
}

#include "test_pages23.h"

static int run_tests(int argc,char **argv) {
    assert(argc==3 || argc==4);
    if(argc==4) {
        record=fopen(argv[3],"wb");
        assert(record);
    }
#ifdef VST_EMBEDDED23
    const char *font_path=NULL,*atlas_path=NULL;
    assert(ui23_preload() && ui23_preload());
    assert(ui23_vehicle_status()==UI23_WAITING && !ui23_draw());
#else
    const char *font_path=argv[1],*atlas_path=argv[2];
    assert(!ui23_preload());
#endif
    struct ui23_host host={&f,milliseconds,authorized,present,release};
    assert(!ui23_draw_granted() && !ui23_draw() && !ui23_start(NULL,font_path,atlas_path));
    assert(!ui23_start(&host,argv[1],argv[1])); // malformed atlas
    assert(ui23_start(&host,font_path,atlas_path));
    assert(!ui23_preload());
    assert(!ui23_start(&host,font_path,atlas_path));
    assert(!offer()); // No power/reverse status.
    boot_priority();
    assert(!ui23_foreground(++f.serial)); // Vehicle data cannot supply focus.
    blocked();
    assert(offer());
    ui23_touch(f.serial,UI23_DOWN,310,300);
    ui23_touch(f.serial,UI23_UP,310,300);
    assert(ui23_draw() && f.deadline==1400);
    uint64_t menu=f.checksum;
    FEED(198,0,1,2,0xbd,0,0,0,125,0,0,0,0);
    assert(ui23_draw() && f.checksum!=menu);
    FEED(198,0,2,2,0xbd,1,0);
    assert(ui23_draw() && f.checksum==menu);
    const int route[][2]={{310,300},{155,170},{350,20},{100,200},{100,20},{431,440},{130,300}};
    uint64_t views[8]={menu};
    for(int i=0;i<7;i++)views[i+1]=tap(route[i][0],route[i][1]);
    assert(views[0]==views[5]);
    for(int i=0;i<8;i++)for(int j=0;j<i;j++)
        if(i!=5 && j!=5)assert(views[i]!=views[j]);
    assert(tap(100,20)==menu);
    puts("7 UI23 views and touch navigation OK");
    for(int i=0;i<4;i++) {
        ui23_touch(f.serial,UI23_DOWN,310,300);
        if(i==0)ui23_touch(f.serial,UI23_MOVE,345,300);
        if(i==1)ui23_touch(f.serial,UI23_CANCEL,310,300);
        if(i==2)ui23_touch(f.serial,UI23_DOWN,310,300);
        if(i==3)ui23_touch(f.serial,UI23_MOVE,-1,300);
        ui23_touch(f.serial,UI23_UP,310,300);
        assert(ui23_draw() && f.checksum==menu);
    }
    uint64_t old=f.serial;
    ui23_touch(old,UI23_DOWN,310,300);
    FEED(112,1,0x4b,2,1,0); // Parking button with all sensors clear.
    assert(!f.authorized); // Release while handling the report, before another draw.
    blocked();
    assert(!offer());
    FEED(112,1,0x4b,2,0,0);
    blocked();
    acquire();
    ui23_touch(old,UI23_UP,310,300);
    ui23_touch(f.serial,UI23_UP,310,300);
    assert(ui23_draw() && f.checksum==menu);
    for(int bank=1;bank<=3;bank+=2)for(int i=1;i<=4;i++) {
        uint8_t parking[]={bank,255,255,255,255};
        parking[i]=12;
        report(112,1,parking,sizeof parking);
        assert(!f.authorized);
        blocked();
        assert(!offer());
        parking[i]=255;
        report(112,1,parking,sizeof parking);
        blocked();
        acquire();
    }
    FEED(162,6,0,0,0,0,0,0,1);
    assert(!f.authorized);
    blocked();
    FEED(198,0,1,0,0xae,0,0,0,1);
    FEED(162,6,0,0,0,0,0,0,0);
    assert(!offer());
    readings();
    acquire();
    FEED(198,0,1,0,0xae,0,0,0,1);
    blocked();
    puts("Parking popup, 8 individual sensor positions, both reverse reports and cancelled taps OK");
    readings();
    acquire();
    ui23_touch(f.serial,UI23_DOWN,100,100);
    ui23_touch(f.serial,UI23_UP,100,100);
    blocked(); // OEM tile
    acquire();
    ui23_background();
    blocked();
    acquire();
    f.authorized=0; // OEM lock or lost input while a tap is pending.
    ui23_touch(f.serial,UI23_DOWN,310,300);
    blocked();
    acquire();
    uint64_t count=f.draws;
    f.revoke_after=2; // Lost focus between render and present.
    blocked();
    assert(count==f.draws);
    acquire();
    f.fail=1;
    blocked();
    f.fail=0;
    acquire();
    f.expire_after=2; // Renderer took longer than its presentation interval.
    blocked();
    acquire();
    assert(f.deadline==2600);
    readings(); // Focus expires immediately after the host accepts the frame.
    f.expire_after=3;
    assert(!ui23_draw() && !f.authorized);
    blocked();
    acquire();
    assert(f.deadline==3900);
    f.now=3900;
    readings(); // Never revive expired focus through fresh telemetry.
    blocked();
    acquire();
    FEED(12,1,0);
    blocked();
    FEED(12,1,6);
    assert(!offer());
    clear_session();
    acquire();
    ui23_disconnect();
    blocked();
    assert(!offer());
    clear_session();
    acquire();
    uint8_t short_popup[28]={[0]=2,[20]=112,[21]=1,[24]=4,[26]=0x4b,[27]=2};
    ui23_receive(short_popup,sizeof short_popup);
    assert(!f.authorized && !offer());
    clear_session();
    acquire();
    // Refresh ON TIME: a new frame may extend display until the earlier
    // reverse sample expires. The prior deadline may then pass normally.
    uint64_t old_deadline=f.deadline;
    f.now+=1000;
    assert(ui23_draw() && f.deadline>old_deadline);
    f.now=old_deadline;
    assert(ui23_draw());
    f.now--;
    blocked();
    f.now++;
    assert(!offer());
    ui23_stop();
    assert(!ui23_draw());
    assert(ui23_start(&host,font_path,atlas_path));
    clear_session();
    assert(!ui23_draw_granted()); // telemetry alone never opens the UI
    f.authorized=++f.serial;
    assert(ui23_draw_granted() && f.checksum==menu);
    ui23_touch(f.serial,UI23_DOWN,310,300);
    f.authorized=0;
    assert(!ui23_draw_granted());
    f.authorized=f.serial;
    assert(!ui23_draw_granted()); // stale grant after OEM interruption
    f.authorized=++f.serial;
    assert(ui23_draw_granted());
    ui23_touch(f.serial,UI23_UP,310,300);
    assert(ui23_draw_granted() && f.checksum==menu);
    FEED(112,1,0x4b,2,1,0);
    f.authorized=++f.serial;
    assert(!ui23_draw_granted() && !f.authorized);
    FEED(112,1,0x4b,2,0,0);
    assert(!ui23_draw_granted());
    f.authorized=++f.serial;
    assert(ui23_draw_granted());
    FEED(12,1,0);
    assert(!ui23_draw_granted());
    f.authorized=++f.serial;
    assert(!ui23_draw_granted() && !f.authorized); // grant before valid reports
    clear_session();
    assert(!ui23_draw_granted());
    f.authorized=++f.serial;
    assert(ui23_draw_granted());
    relaunches(&host,font_path,atlas_path,menu);
    parking_interruptions();
    wake_cycle(menu);
    verify_private_pages(menu);
    klima33_indications(menu);
    indications23(menu);
    adapter23(menu);
    pq_screens23();
    exlap_screens23();
    ui23_disconnect();
    f.now+=3000;
    clear_session();
    const uint8_t delayed[33]={2,[20]=162,[21]=6,[24]=7};
    ui23_receive_at(delayed,sizeof delayed,f.now-2499);
    assert(ui23_vehicle_status()==UI23_CLEAR);
    ++f.now;
    assert(ui23_vehicle_status()==UI23_WAITING && ui23_vehicle_gaps()==UI23_NO_REVERSE);
    ui23_receive_at(delayed,sizeof delayed,f.now+1);
    assert(ui23_vehicle_gaps() & UI23_NO_POWER);
    ui23_stop();
    blocked();
    verify_primary_menu(&host,font_path,atlas_path);
    assert(f.draws>=7);
    if(record)assert(!fclose(record));
    printf("Presented %llu frames under explicit test grants\n",(unsigned long long)f.draws);
    puts("Host revocation, expiry, failed commit, disconnect, standby and restart OK");
    return 0;
}

#ifdef VST_TEST_INIT
#include <sys/wait.h>
#include <unistd.h>
extern int native23_cases(void);
// Only the CPU test image uses this entry point. Keep PID 1 alive until
// the host collects the child's real exit status from the serial console.
int main(void) {
    setvbuf(stdout,NULL,_IONBF,0);
    int status=0;
    pid_t pid=fork();
    if(pid==0)_exit(native23_cases());
    if(pid<=0 || waitpid(pid,&status,0)!=pid || !WIFEXITED(status) || WEXITSTATUS(status)) {
        puts("FAIL UI23 ARM native page");
        for(;;)pause();
    }
    pid=fork();
    if(pid==0) {
        char *args[]={"surface_test","missing-font","missing-atlas",NULL};
        _exit(run_tests(3,args));
    }
    int passed=pid>0 && waitpid(pid,&status,0)==pid && WIFEXITED(status) && !WEXITSTATUS(status);
    puts(passed?"PASS UI23 ARM":"FAIL UI23 ARM");
    for(;;)pause();
}
#else
int main(int argc,char **argv) { return run_tests(argc,argv); }
#endif
