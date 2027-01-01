// The GLES calls that only the direct path of texture23.c makes, with a small
// driver behind them: memory handed out by glTexDirectVIV is "drawn" by
// sampling it, and a picture is only seen after glTexDirectInvalidateVIV.
#ifndef JETTA_TEST_GLES23_H
#define JETTA_TEST_GLES23_H
#include <stdint.h>
#include <string.h>
static struct {
    int offered, stale, wrong, back, maps, invalidated, plain;
    uint8_t memory[480*3200], seen[480*3200];
    int program, fbo, buffer, view[4], on[5];
} viv;
static const unsigned viv_caps[]={0x0BE2,0x0C11,0x0B71,0x0B44,0x0B90};
static int viv_integer(unsigned p,int *v) {
    switch(p){
    case 0x8B8D:*v=viv.program;return 1;
    case 0x8CA6:*v=viv.fbo;return 1;
    case 0x8894:*v=viv.buffer;return 1;
    case 0x0BA2:memcpy(v,viv.view,sizeof viv.view);return 1;
    case 0x84E0:*v=0x84C0;return 1;
    }
    for(int i=0;i<5;i++)if(viv_caps[i]==p){*v=viv.on[i];return 1;}
    return 0;
}
void glTexDirectVIV(unsigned t,int w,int h,unsigned f,void **p) {
    (void)t;viv.maps++;
    if(viv.offered && w==800 && h==480 && f==0x80E1)p[0]=viv.memory;
}
void glTexDirectInvalidateVIV(unsigned t) {
    (void)t;
    if(!viv.stale || !viv.invalidated)memcpy(viv.seen,viv.memory,sizeof viv.seen);
    viv.invalidated++;
}
void glReadPixels(int x,int y,int w,int h,unsigned f,unsigned t,void *out) {
    (void)x;(void)y;(void)f;(void)t;uint8_t *o=out;
    for(int j=0;j<h;j++)for(int i=0;i<w;i++,o+=4){
        const uint8_t *s=viv.seen+((2*j+1)*480/(2*h))*3200+((2*i+1)*800/(2*w))*4;
        o[0]=s[viv.wrong?0:2];o[1]=s[1];o[2]=s[viv.wrong?2:0];o[3]=255;
    }
}
void glDisableVertexAttribArray(unsigned i) {(void)i;}
void glTexImage2D(unsigned t,int l,int n,int w,int h,int b,unsigned f,unsigned y,const void *p) {
    (void)t;(void)l;(void)n;(void)h;(void)b;(void)y;(void)p;
    if(w==800 && f==0x1907)viv.back++;
}
unsigned glCreateShader(unsigned t) {(void)t;return 5;}
void glShaderSource(unsigned s,int n,const char *const *t,const int *l) {(void)s;(void)n;(void)t;(void)l;}
void glCompileShader(unsigned s) {(void)s;}
void glDeleteShader(unsigned s) {(void)s;}
unsigned glCreateProgram(void) {return 6;}
void glAttachShader(unsigned p,unsigned s) {(void)p;(void)s;}
void glBindAttribLocation(unsigned p,unsigned i,const char *n) {(void)p;(void)i;(void)n;}
void glLinkProgram(unsigned p) {(void)p;}
void glGetProgramiv(unsigned p,unsigned n,int *v) {(void)p;(void)n;*v=1;}
void glUseProgram(unsigned p) {viv.program=(int)p;}
void glDeleteProgram(unsigned p) {(void)p;}
int glGetUniformLocation(unsigned p,const char *n) {(void)p;(void)n;return 0;}
void glUniform1i(int l,int v) {(void)l;(void)v;}
void glGenTextures(int n,unsigned *o) {(void)n;*o=31;}
void glDeleteTextures(int n,const unsigned *o) {(void)n;(void)o;}
void glTexParameteri(unsigned t,unsigned p,int v) {(void)t;(void)p;(void)v;}
void glGenFramebuffers(int n,unsigned *o) {(void)n;*o=9;}
void glBindFramebuffer(unsigned t,unsigned f) {(void)t;viv.fbo=(int)f;}
void glDeleteFramebuffers(int n,const unsigned *o) {(void)n;(void)o;}
void glFramebufferTexture2D(unsigned t,unsigned a,unsigned x,unsigned n,int l) {(void)t;(void)a;(void)x;(void)n;(void)l;}
unsigned glCheckFramebufferStatus(unsigned t) {(void)t;return 0x8CD5;}
void glBindBuffer(unsigned t,unsigned b) {(void)t;viv.buffer=(int)b;}
void glEnableVertexAttribArray(unsigned i) {(void)i;}
void glVertexAttribPointer(unsigned i,int s,unsigned t,unsigned char n,int r,const void *p) {(void)i;(void)s;(void)t;(void)n;(void)r;(void)p;}
void glDrawArrays(unsigned m,int f,int c) {(void)m;(void)f;(void)c;}
void glViewport(int x,int y,int w,int h) {viv.view[0]=x;viv.view[1]=y;viv.view[2]=w;viv.view[3]=h;}
static void viv_cap(unsigned c,int v) {for(int i=0;i<5;i++)if(viv_caps[i]==c)viv.on[i]=v;}
void glEnable(unsigned c) {viv_cap(c,1);}
void glDisable(unsigned c) {viv_cap(c,0);}
#endif
