// The factory library is replaced by a recorder that behaves as its code does:
// it calls the exported Ipu functions and frees the bytes that it accepted.
#include <assert.h>
#include <stdio.h>
#include "screen23.h"
struct lib { void *vpu,*ipu; int w,h; };
static int made,ended,shown,headers,datas,refuse,started_w,started_h,no_device;
static uint8_t last[64];
static int f_create(void **p) {*p=calloc(1,sizeof(struct lib));return 0;}
static int f_start(void *h,const uint16_t *s) {
    struct lib *l=h;
    l->ipu=calloc(1,IPU_SIZE23);*word23(l->ipu,IPU_W23)=started_w=s[0];*word23(l->ipu,IPU_H23)=started_h=s[1];
    return IpuCreate(&l->ipu);
}
static int f_stop(void *h) {(void)h;return 0;}
static int f_finalize(void *h) {struct lib *l=h;if(l->ipu)IpuDestroy(l->ipu);free(l->ipu);free(l);return 0;}
static int f_data(void *h,void *d,int n,uint64_t t) {
    (void)t;
    if(refuse)return -1;
    memcpy(last,d,n<64?(size_t)n:64);free(d);datas++;
    IpuOutputFrame(((struct lib *)h)->ipu,NULL);
    return 0;
}
static int f_header(void *h,void *d,int n) {(void)h;(void)n;if(refuse)return -1;free(d);headers++;return 0;}
static int r_create(void **s) {
    int *out=word23(*s,IPU_OUT23);
    *word23(*s,0)=*word23(*s,4)=no_device?-1:9;out[0]=800;out[1]=480;made++;
    assert(*word23(*s,IPU_W23)==started_w && *word23(*s,IPU_H23)==started_h);
    return 0;
}
static int r_destroy(void *i) {(void)i;ended++;return 0;}
static int r_frame(void *i,void *p) {(void)i;(void)p;shown++;return 0;}
static const uint8_t key[]={0,0,0,1,0x67,1,2,3,0,0,0,1,0x68,4,0,0,0,1,0x65,9,9},delta[]={0,0,0,1,0x41,7,7};
int main(void) {
    screen23.lib=(struct factory23){f_create,f_finalize,f_start,f_stop,f_header,f_data,r_create,r_destroy,r_frame};
    assert(!picture23(delta,sizeof delta,800,368));              // never starts in the middle
    assert(!screen23.handle);
    assert(sets23(key,sizeof key)==14);
    assert(picture23(key,sizeof key,800,362) && headers==1 && datas==1 && last[4]==0x65);
    assert(started_w==800 && started_h==368 && !made && !shown);  // hidden: decodes, plane untouched
    visible23(1);
    assert(made==1 && screen23.ipu);
    int *in=word23(screen23.ipu,IPU_IN23),*out=word23(screen23.ipu,IPU_OUT23);
    assert(in[5]==800 && in[6]==360 && out[6]==800 && out[7]==360 && out[4]==0 && out[5]==60);
    assert(picture23(delta,sizeof delta,800,362) && shown==1);
    visible23(0);
    assert(ended==1 && !screen23.ipu);
    assert(picture23(delta,sizeof delta,800,362) && shown==1);    // reversing: still decoding
    visible23(1);
    assert(made==2 && picture23(delta,sizeof delta,800,362) && shown==2);
    assert(picture23(key,sizeof key,222,480));                    // phone turned upright
    assert(ended==2 && made==3 && started_w==224);
    out=word23(screen23.ipu,IPU_OUT23);
    assert(out[7]==480 && out[6]==216 && out[4]==288 && out[5]==0);
    refuse=1;assert(!picture23(delta,sizeof delta,222,480) && !screen23.handle && ended==3);
    refuse=0;assert(!picture23(delta,sizeof delta,222,480));
    no_device=1;assert(picture23(key,sizeof key,222,480) && !screen23.ipu);
    visible23(0);end23();end23();
    assert(!picture23(key,4,800,480) && !picture23(key,sizeof key,8000,480) && !picture23(NULL,9,800,480));
    puts("screen23: OK");
    return 0;
}
