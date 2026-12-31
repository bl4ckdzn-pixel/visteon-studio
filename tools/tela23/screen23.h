// Draws a phone's H.264 picture with the unit's own CarPlay video library
// (libCarPlayPlatformScreen.so of 5532): hardware decoder, image converter and
// /dev/fb1, the plane below the interface. No CarPlay session is involved.
//
// The library calls IpuCreate, IpuOutputFrame and IpuDestroy through its own
// import table, so the ones exported here run instead. That is how decoding
// goes on while the plane is left alone: the reversing picture and CarPlay use
// it too. Addresses below were read in the 5532 file.
#ifndef TELA23_SCREEN_H
#define TELA23_SCREEN_H
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct factory23 {
    int (*create)(void **);                                  // 0x14f0
    int (*finalize)(void *);                                 // 0x15e8, frees the converter too
    int (*start)(void *, const uint16_t *);                  // 0x1754, width and height
    int (*stop)(void *);                                     // 0x18f8
    int (*header)(void *, void *, int);                      // 0x1c00
    int (*data)(void *, void *, int, uint64_t);              // 0x1a38, frees the bytes when it returns 0
    int (*ipu_create)(void **);                              // 0x2dc8
    int (*ipu_destroy)(void *);                              // 0x31f0
    int (*ipu_frame)(void *, void *);                        // 0x3268
};
enum { IPU_SIZE23=872, IPU_W23=0x360, IPU_H23=0x364,         // CarPlayScreenStart
       IPU_IN23=0x104, IPU_OUT23=0x12c };                    // struct ipu_input and ipu_output of kernel 3.0.35

static struct {
    struct factory23 lib;
    pthread_mutex_t lock;
    void *handle,*ipu;               // ipu: only while the plane is ours
    void **slot;                     // where the library keeps the converter
    int visible,width,height,ready;
} screen23={.lock=PTHREAD_MUTEX_INITIALIZER};

static int *word23(void *p,int at) {return (int *)((char *)p+at);}

// The factory fills the width, which is right for CarPlay. A phone held
// upright would lose its top and bottom, so the picture is fitted whole.
static void fit23(void *ipu,int w,int h) {
    int *in=word23(ipu,IPU_IN23),*out=word23(ipu,IPU_OUT23);
    const int fw=out[0],fh=out[1];
    if(w<=0 || h<=0 || fw<=0 || fh<=0)return;
    int ow=fw,oh=(int)((int64_t)fw*h/w);
    if(oh>fh){oh=fh;ow=(int)((int64_t)fh*w/h);}
    ow&=~7;oh&=~7;
    in[3]=in[4]=0;in[5]=w&~7;in[6]=h&~7;
    out[4]=((fw-ow)/2)&~7;out[5]=(fh-oh)/2;out[6]=ow;out[7]=oh;
}
static int take_plane23(void) {
    int r=screen23.lib.ipu_create(screen23.slot);
    void *ipu=*screen23.slot;
    // It returns 0 even without its devices, and then has no thread to end.
    if(r || *word23(ipu,0)<0 || *word23(ipu,4)<0)return -1;
    fit23(ipu,screen23.width,screen23.height);
    screen23.ipu=ipu;
    return 0;
}
static void leave_plane23(void) {
    void *ipu=screen23.ipu;
    if(!ipu)return;
    screen23.ipu=NULL;
    const int w=*word23(ipu,IPU_W23),h=*word23(ipu,IPU_H23);
    screen23.lib.ipu_destroy(ipu);
    memset(ipu,0,IPU_SIZE23);
    *word23(ipu,IPU_W23)=w;*word23(ipu,IPU_H23)=h;
}

__attribute__((visibility("default"))) int IpuCreate(void **slot) {
    screen23.slot=slot;
    if(screen23.visible)take_plane23();
    return 0;
}
__attribute__((visibility("default"))) int IpuDestroy(void *ipu) {
    if(ipu && ipu==screen23.ipu)leave_plane23();
    return 0;
}
__attribute__((visibility("default"))) int IpuOutputFrame(void *ipu,void *picture) {
    return ipu && ipu==screen23.ipu?screen23.lib.ipu_frame(ipu,picture):0;
}

static void close23(void) {
    if(screen23.handle){
        screen23.lib.stop(screen23.handle);
        screen23.lib.finalize(screen23.handle);
    }
    screen23.handle=screen23.ipu=NULL;screen23.slot=NULL;screen23.ready=0;
}
static int open23(int w,int h) {
    // Decoded pictures are kept in blocks of 16. The converter needs that size.
    const uint16_t size[2]={(uint16_t)((w+15)&~15),(uint16_t)((h+15)&~15)};
    close23();
    screen23.width=w;screen23.height=h;
    if(screen23.lib.create(&screen23.handle) || !screen23.handle){screen23.handle=NULL;return -1;}
    if(screen23.lib.start(screen23.handle,size)){
        screen23.lib.finalize(screen23.handle);
        screen23.handle=screen23.ipu=NULL;screen23.slot=NULL;
        return -1;
    }
    return 0;
}
// Length of the parameter sets in front of the first picture slice.
static int sets23(const uint8_t *p,int n) {
    for(int i=0;i+4<n;i++)if(!p[i] && !p[i+1] && p[i+2]==1){
        const int type=p[i+3]&31;
        if(type>=1 && type<=5)return i && !p[i-1]?i-1:i;
        i+=2;
    }
    return n;
}
static int give23(const uint8_t *p,int n,int header) {
    if(n<=0)return 0;
    uint8_t *own=malloc((size_t)n);                          // the library frees it
    if(!own)return -1;
    memcpy(own,p,(size_t)n);
    int r=header?screen23.lib.header(screen23.handle,own,n):screen23.lib.data(screen23.handle,own,n,0);
    if(r)free(own);
    return r;
}
static int first_type23(const uint8_t *p,int n) {
    for(int i=0;i+3<n && i<5;i++)if(!p[i] && !p[i+1] && p[i+2]==1)return p[i+3]&31;
    return -1;
}
// One picture in Annex B form. 1 when it was decoded.
static int picture23(const uint8_t *p,int n,int w,int h) {
    int done=0;
    if(!p || n<5 || w<16 || h<16 || w>1920 || h>1088)return 0;
    pthread_mutex_lock(&screen23.lock);
    const int type=first_type23(p,n),fresh=type==7;
    if(fresh && (!screen23.handle || w!=screen23.width || h!=screen23.height) && open23(w,h))goto out;
    if(!screen23.handle || (!screen23.ready && !fresh))goto out;   // starts only at a complete picture
    int sets=fresh?sets23(p,n):0;
    if(sets && give23(p,sets,1)){close23();goto out;}
    if(sets)screen23.ready=1;
    if(n>sets){
        if(give23(p+sets,n-sets,0)){close23();goto out;}
        done=1;
    }
out:
    pthread_mutex_unlock(&screen23.lock);
    return done;
}
static void visible23(int on) {
    pthread_mutex_lock(&screen23.lock);
    if(on!=screen23.visible){
        screen23.visible=on;
        if(!on)leave_plane23();
        else if(screen23.slot && *screen23.slot)take_plane23();
    }
    pthread_mutex_unlock(&screen23.lock);
}
static void end23(void) {
    pthread_mutex_lock(&screen23.lock);
    close23();
    pthread_mutex_unlock(&screen23.lock);
}
#endif
