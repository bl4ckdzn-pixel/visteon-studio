/* Opt-in ARM test client for QEMU. No CAN access, no vehicle commands.
 * Paint only on the known, stable FM test frame while data is current.
 * Return control on any OEM redraw, reverse, parking or loss of the reader. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <errno.h>
#include <time.h>
#include "touch23.h"
#include "routes23.h"
#include "viewport23.h"

#define ROOT23 "/tmp/jetta-panel/"
#define PIXELS23 (800*480)
static volatile sig_atomic_t stopping;
static void stop23(int sig){(void)sig;stopping=1;}
static struct {
    int radio,active,hold,fd,page,cal[7];
    unsigned since,revision;
    int fb;
    struct viewport23 mapped;
    uint32_t *base,*screen;
    struct Touch23 touch;
} disp={.fd=-1,.fb=-1};
static uint32_t original23[PIXELS23], sent23[PIXELS23], staging[PIXELS23];
#define FRAME23 (PIXELS23*sizeof(uint32_t))

static unsigned ticks23(void) {
    struct {int32_t sec,nsec;} t={0};
    if(syscall(SYS_clock_gettime,CLOCK_MONOTONIC,&t))return 0;
    return 1000u*(unsigned)t.sec+(unsigned)t.nsec/1000000;
}

static int fm23(const uint32_t *p) {
    // Only the known, unmodified 88.3 MHz FM fixture, below its status strip.
    // Never treat the presence of a few bright buttons as a known screen.
    if(!p || (p[408*800+300]&0xffffffu)!=0xffffffu)return 0;
    uint32_t hash=2166136261u;
    for(int i=42*800;i<PIXELS23;i++)hash=(hash^(p[i]&0xffffffu))*16777619u;
    return hash==0x895936ebu;
}

static int viewport23(int fd,struct viewport23 *out) {
    struct fb_var_screeninfo v;
    struct fb_fix_screeninfo f;
    if(ioctl(fd,FBIOGET_FSCREENINFO,&f)||ioctl(fd,FBIOGET_VSCREENINFO,&v))return 0;
    *out=(struct viewport23){
        v.xres,v.yres,v.xres_virtual,v.yres_virtual,v.xoffset,v.yoffset,
        v.bits_per_pixel,f.line_length,f.smem_len,f.smem_start,
        v.red.offset==16 && v.green.offset==8 && !v.blue.offset &&
        v.red.length==8 && v.green.length==8 && v.blue.length==8 &&
        !v.red.msb_right && !v.green.msb_right && !v.blue.msb_right &&
        !v.nonstd && !v.grayscale
    };
    return viewport_ok23(out);
}

static int visible23(void) {
    struct viewport23 now;
    return viewport23(disp.fb,&now) && viewport_same23(&disp.mapped,&now);
}

static int unchanged23(const uint32_t *expected) {
    return visible23() && !memcmp(disp.screen,expected,FRAME23) && visible23();
}

static void close23(int restore) {
    // The grab may already exist when a pending first frame is invalidated.
    if(disp.fd>=0){close(disp.fd);disp.fd=-1;}
    disp.touch=(struct Touch23){0};
    disp.radio=0;
    if(!disp.active)return;
    disp.active=0;
    if(restore && unchanged23(sent23))memcpy(disp.screen,original23,FRAME23);
    fprintf(stderr,"VST-ARM23 CLOSE\n");
}

static int open_touch23(void) {
    int fd=open("/dev/event1",O_RDONLY|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return 0;
    if(ioctl(fd,EVIOCGRAB,1)<0){close(fd);return 0;}
    disp.fd=fd;
    return 1;
}

static int select23(int page) {
    if(page<0||page>=NUM_VIEWS23)return 0;
    FILE *f=fopen(ROOT23 "arm.new","w");
    if(!f)return 0;
    int ok=fputc('0'+page,f)!=EOF;
    return !fclose(f)&&ok&&!rename(ROOT23 "arm.new",ROOT23 "view");
}

struct Lease23 {unsigned when,rev,ino;int page;};
static int read23(struct Lease23 *lease) {
    FILE *f=fopen(ROOT23 "display","r");
    if(!f)return 0;
    unsigned ttl=1300; // Older QEMU fixtures publish four fields.
    int n=fscanf(f,"%u %u %d %u %u",&lease->when,&lease->rev,&lease->page,&lease->ino,&ttl);
    int oem=(n==EOF && feof(f));
    fclose(f);
    if(oem)return -1; // Drop input and never restore cached pixels over the camera.
    return (n==5||n==4) && lease->rev && (unsigned)lease->page<NUM_VIEWS23 &&
        ttl<=1300 && (unsigned)(ticks23()-lease->when)<ttl;
}

static void handle23(void) {
    // Only read the emulated touchscreen for the foreground panel. Never
    // collect coordinates outside it or log any input values.
    struct sample32 e;
    for(int i=0;i<32;i++) {
        ssize_t n=read(disp.fd,&e,sizeof e);
        if(n<0&&(errno==EINTR||errno==EAGAIN))return;
        if(n!=sizeof e || (e.type==EV_SYN && e.code==SYN_DROPPED)){
            struct Lease23 current;
            close23(read23(&current)>=0);
            return;
        }
        int x,y;
        if(!tap23(&disp.touch,e,disp.cal,&x,&y))continue;
        // Do not dispatch a delayed release into another page or an OEM view.
        if(stopping || !unchanged23(sent23)){close23(0);return;}
        struct Lease23 current;
        int permission=read23(&current);
        if(permission<=0){close23(permission==0);return;}
        if(current.page!=disp.page)return;
        int target=panel_tap23(disp.page,x,y);
        if(target==RETURN_OEM23) {
            disp.hold=1;
            close23(1);
            return;
        }
        if(target>=0 && target!=disp.page){
            if(!select23(target))close23(1);
            return;
        }
    }
}

static void present23(void) {
    struct Lease23 lease;
    int permission=read23(&lease);
    if(permission<=0){close23(permission==0);return;}
    if(disp.active&&disp.revision==lease.rev){handle23();return;}
    int fd=open(ROOT23 "panel.rgb",O_RDONLY|O_CLOEXEC);
    struct stat st;
    if(fd<0||fstat(fd,&st)||st.st_size!=PIXELS23*3) {
        if(fd>=0)close(fd);
        close23(read23(&lease)>=0);
        return;
    }
    if((unsigned)st.st_ino!=lease.ino) {
        close(fd); // The next frame has been renamed. Wait for its own lease.
        return;
    }
    const uint8_t *rgb=mmap(NULL,PIXELS23*3,PROT_READ,MAP_PRIVATE,fd,0);
    close(fd);
    if(rgb==MAP_FAILED){close23(1);return;}
    for(int i=0;i<PIXELS23;i++)staging[i]=0xff000000u|((uint32_t)rgb[3*i]<<16)|
        ((uint32_t)rgb[3*i+1]<<8)|rgb[3*i+2];
    munmap((void *)rgb,PIXELS23*3);
    if(!disp.active && !unchanged23(original23)){close23(0);return;}
    if(!disp.active&&!open_touch23()) {
        fprintf(stderr,"VST-ARM23 touch unavailable\n");
        disp.hold=1;
        return;
    }
    // Rendering and acquiring the input handle can take time. Validate
    // ownership again before copying, including on the very first frame.
    if(!unchanged23(disp.active?sent23:original23)){close23(0);return;}
    struct Lease23 current;
    permission=read23(&current);
    if(permission<=0||lease.rev!=current.rev||lease.ino!=current.ino||lease.page!=current.page) {
        if(!disp.active || permission<=0)close23(permission==0);
        return;
    }
    if(stopping || !visible23()){close23(0);return;}
    memcpy(disp.screen,staging,FRAME23);
    if(!unchanged23(staging)){close23(0);return;}
    memcpy(sent23,staging,FRAME23);
    if(!disp.active || disp.page!=lease.page)
        fprintf(stderr,"VST-ARM23 %s %s\n",disp.active?"PAGE":"OPEN",panel_pages[lease.page]);
    else fprintf(stderr,"VST-ARM23 REFRESH\n");
    // Never apply the release of an in-flight gesture to a different page.
    if(disp.active && disp.page!=lease.page &&
       (disp.touch.held || disp.touch.down || disp.touch.moved || disp.touch.packets))
        disp.touch.cancelled=1;
    disp.revision=lease.rev;
    disp.page=lease.page;
    disp.active=1;
}

static int setup23(void) {
    char line[2048];
    FILE *cmd=fopen("/proc/cmdline","r");
    if(!cmd)return 0;
    int guest=0;
    if(fgets(line,sizeof line,cmd)){
        const char *delim=" \r\t\n";
        for(char *arg=strtok(line,delim);arg;arg=strtok(NULL,delim))
            if(!strcmp(arg,"vst.arm23=1"))guest=1;
    }
    fclose(cmd);
    if(!guest)return 0;
    FILE *cal=fopen("/etc/pointercal","r");
    if(!cal)return 0;
    int ok=1;
    for(int i=0;i<7;i++)if(fscanf(cal,"%d",&disp.cal[i])!=1)ok=0;
    fclose(cal);
    if(!ok||!disp.cal[6])return 0;
    int fb=open("/dev/fb0",O_RDWR|O_CLOEXEC);
    if(fb<0)return 0;
    if(!viewport23(fb,&disp.mapped)){close(fb);return 0;}
    disp.base=mmap(NULL,mapping_bytes23(&disp.mapped),PROT_READ|PROT_WRITE,MAP_SHARED,fb,0);
    if(disp.base==MAP_FAILED){close(fb);return 0;}
    disp.screen=page_pixels23(disp.base,&disp.mapped,&disp.mapped);
    disp.fb=fb;
    return 1;
}

int main(void) {
    if(!setup23()){fprintf(stderr,"VST-ARM23 display unavailable\n");return 1;}
    fprintf(stderr,"VST-ARM23 display ready\n");
    signal(SIGINT,stop23);
    signal(SIGTERM,stop23);
    while(!stopping) {
        struct viewport23 current;
        if(!viewport23(disp.fb,&current)){
            close23(0);
        } else if(!viewport_same23(&disp.mapped,&current)){
            // Never restore old pixels over a newly presented OEM page.
            // Release input first. The new page must qualify from scratch.
            close23(0);
            uint32_t *next=page_pixels23(disp.base,&disp.mapped,&current);
            if(!next)break;
            disp.mapped=current;
            disp.screen=next;
        } else if(disp.active) {
            if(memcmp(disp.screen,sent23,FRAME23))close23(0);
            else present23();
        } else if(!fm23(disp.screen)) {
            disp.radio=disp.hold=0;
        } else if(!disp.radio) {
            memcpy(original23,disp.screen,FRAME23);
            disp.since=ticks23();
            disp.radio=1;
            fprintf(stderr,"VST-ARM23 FM\n");
        } else if(!disp.hold&&ticks23()-disp.since>=1600) {
            memcpy(original23,disp.screen,FRAME23);
            if(fm23(original23))present23();
        }
        usleep(disp.active?18000:140000);
    }
    struct Lease23 last;
    close23(read23(&last)>=0);
    munmap(disp.base,mapping_bytes23(&disp.mapped));
    close(disp.fb);
    return 0;
}
