#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "texture23.h"
#define GL_FB_SHIM_HOST_TEST
#include "gl_fb_shim.c"

enum {
    TWO_D=0xde1, CUBE=0x8513, UNIT0=0x84c0, BIND=0x8069, ACTIVE=0x84e0, UNPACK=0xcf5,
    RGB=0x1907, BYTE=0x1401, FBO=0x8d40, COLOR=0x8ce0
};

static int get(uint32_t pname) {
    int value = -1;
    glGetIntegerv(pname, &value);
    return value;
}

int main(void) {
    gl_fb_shim_test_reset();
    assert(!glIsTexture(0) && !glIsTexture(1) && !glIsTexture(UINT32_MAX));
    assert(get(UNPACK) == 4 && get(ACTIVE) == UNIT0);
    uint32_t names[4];
    glGenTextures(4, names);
    uint32_t a=names[0], b=names[1], cube=names[2], reserved=names[3];
    assert(a && b && a != b && !glIsTexture(a) && !glIsTexture(b));
    glBindTexture(0xdeadbeef, a);
    assert(glGetError()==0x500 && !glIsTexture(a) && get(BIND)==0);
    glBindTexture(TWO_D, a);
    assert(glIsTexture(a) && !glIsTexture(b));
    assert(!gl_fb_shim_test_tex_pixels(a, NULL, NULL));
    glBindTexture(TWO_D, 0);
    assert(glIsTexture(a) && !glIsTexture(0));
    glBindTexture(TWO_D, a);
    glBindTexture(CUBE,cube);
    assert(glIsTexture(cube) && get(BIND)==(int)a);
    glBindTexture(TWO_D,cube);
    assert(glGetError()==0x502 && get(BIND)==(int)a);
    glActiveTexture(UNIT0+5);
    assert(get(ACTIVE)==UNIT0+5 && !get(BIND));
    glBindTexture(TWO_D, a);
    uint8_t rgb[] = { 1,2,3,0xff, 4,5,6,0xff };
    glTexImage2D(TWO_D,0,RGB,1,2,0,RGB,BYTE,rgb);
    const uint32_t *p = gl_fb_shim_test_tex_pixels(a,NULL,NULL);
    assert(p && p[0]==0xff030201u && p[1]==0xff060504u);
    glPixelStorei(UNPACK,8);
    uint8_t padded[] = {7,8,9,0,0,0,0,0, 10,11,12};
    glTexSubImage2D(TWO_D,0,0,0,1,2,RGB,BYTE,padded);
    assert(p[0]==0xff090807u && p[1]==0xff0c0b0au);
    uint32_t fbo;
    glGenFramebuffers(1,&fbo);
    glBindFramebuffer(FBO,fbo);
    glFramebufferTexture2D(FBO,COLOR,TWO_D,a,0);
    assert(glCheckFramebufferStatus(FBO)==0x8cd5);
    glDeleteTextures(1,&a);
    assert(!glIsTexture(a) && !get(BIND) && !gl_fb_shim_test_tex_pixels(a,NULL,NULL));
    assert(glCheckFramebufferStatus(FBO)==0x8cd7);
    glActiveTexture(UNIT0);
    assert(!get(BIND));
    glDeleteTextures(1,&a);
    glDeleteTextures(1,&reserved);
    assert(!glGetError() && !glIsTexture(reserved));
    uint32_t recycled;
    glGenTextures(1,&recycled);
    assert(recycled==a && !glIsTexture(recycled));
    glBindTexture(TWO_D,recycled);
    assert(glIsTexture(recycled));
    glTexImage2D(TWO_D,0,RGB,800,480,0,RGB,BYTE,NULL);
    assert(glCheckFramebufferStatus(FBO)==0x8cd7);
    glBindTexture(TWO_D,b);
    glTexImage2D(TWO_D,0,RGB,1,1,0,RGB,BYTE,rgb);
    static uint8_t image[800*480*3];
    image[0]=0x5c; image[sizeof image-1]=0xd4;
    assert(!ui23_upload_rgb(cube,image));
    assert(!ui23_upload_rgb(reserved,image));
    assert(ui23_upload_rgb(recycled,image));
    assert(get(UNPACK)==8 && get(ACTIVE)==UNIT0 && get(BIND)==(int)b);
    p=gl_fb_shim_test_tex_pixels(recycled,NULL,NULL);
    assert(p && p[0]==0xff00005cu && p[800*480-1]==0xffd40000u);
    assert(gl_fb_shim_test_tex_pixels(b,NULL,NULL)[0]==0xff030201u);
    glDeleteTextures(1,&recycled);
    assert(!ui23_upload_rgb(recycled,image));
    assert(get(BIND)==(int)b && get(UNPACK)==8);
    gl_fb_shim_test_reset();
    assert(!glIsTexture(b) && !glIsTexture(cube) && !glGetError());
    puts("PASS texture reservation/binding/deletion/reuse, units, row pitch, 800x480 UI23 upload and state restoration");
}
