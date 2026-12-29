#include <assert.h>
#include <stdio.h>
#include "viewport23.h"

int main(void) {
    const struct viewport23 base={800,480,800,960,0,0,32,3200,3072000,4096,1};
    struct viewport23 page=base;
    assert(viewport_same23(&base,&page));
    assert(!viewport_same23(&base,NULL));
    assert(!viewport_same23(NULL,&page));
    static uint32_t surface[2*800*480];
    const int pixels=800*480;
    assert(mapping_bytes23(&base)==sizeof surface);
    assert(page_pixels23(surface,&base,&page)==surface);
    page.y=480;
    assert(viewport_ok23(&page) && !viewport_same23(&base,&page));
    assert(viewport_same23(&page,&page));
    uint32_t *second=page_pixels23(surface,&base,&page);
    assert(second==surface+pixels);
    second[0]=3;
    second[pixels-1]=7;
    assert(surface[pixels]==3 && surface[2*pixels-1]==7);
    for(int i=0;i<pixels;i++)assert(!surface[i]);
    assert(page_pixels23(surface,&page,&base)==surface);
    page.bytes--;
    assert(!mapping_bytes23(&page) && !page_pixels23(surface,&base,&page));
    page=base;
    page.virtual_height=480;
    assert(viewport_ok23(&page) && !viewport_same23(&base,&page));
    page.bytes=1536000;
    assert(viewport_same23(&page,&page));
    assert(mapping_bytes23(&page)==1536000);
    page.y=480;
    assert(!viewport_ok23(&page) && !page_pixels23(surface,&base,&page));
#define REJECT(field,val) do { page=base; page.field=(val); assert(!viewport_same23(&base,&page)); } while(0)
    REJECT(x,1);
    REJECT(y,481);
    REJECT(y,UINT32_MAX);
    REJECT(y,1);
    REJECT(width,799);
    REJECT(height,481);
    REJECT(virtual_width,801);
    REJECT(virtual_height,479);
    REJECT(virtual_height,UINT32_MAX);
    REJECT(stride,0);
    REJECT(stride,3204);
    REJECT(bytes,1535999);
    REJECT(bytes,3072001);
    REJECT(address,8192);
    REJECT(bpp,16);
    REJECT(rgb888,0);
    puts("PASS viewport: both pages, page flip, format, stride, backing store and bounds");
}
