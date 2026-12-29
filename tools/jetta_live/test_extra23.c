// Offline VMF tuner status fixtures. No device I/O.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "extra23.h"

static void test_media(void) {
    uint8_t p[36]={[0]=2,[20]=42,[21]=2,[24]=10,[26]=0x0b,0,1,28,0,3,17,1,1,0xff};
    struct media23 m={0};
    assert(media23_decode(&m,p,sizeof p)==1);
    assert(m.device==1 && m.playing && m.elapsed==88 && m.total==197);
    p[26]=0x17;p[27]=2;
    assert(!media23_decode(&m,p,sizeof p) && m.playing); // another device
    p[26]=0;
    assert(!media23_decode(&m,p,sizeof p) && m.playing);
    p[27]=4;
    assert(media23_decode(&m,p,sizeof p)==-1 && !m.playing);
    p[26]=0x0b;p[27]=1;
    assert(media23_decode(&m,p,sizeof p)==-1); // elapsed > known duration
    p[30]=1;p[33]=0;p[34]=2;
    assert(media23_decode(&m,p,sizeof p)==1 && !m.playing);
    assert(m.elapsed==15448 && m.total==15557 && m.device==2);
    p[30]=p[31]=p[32]=0;
    assert(media23_decode(&m,p,sizeof p)==1 && !m.total);
    for(size_t n=0;n<sizeof p;n++)assert(media23_decode(&m,p,n)<=0);
    for(int i=29;i<=34;i++)if(i!=30 && i!=31) {
        uint8_t saved=p[i];
        p[i]=i<33?60:i==33?2:4;
        assert(media23_decode(&m,p,sizeof p)==-1 && !m.elapsed);
        p[i]=saved;
    }
    p[24]=9;
    assert(media23_decode(&m,p,sizeof p)==-1);
    p[24]=10;
    assert(media23_decode(&m,p,sizeof p)==1 && m.device==2);
    p[26]=0x17;p[27]=2;
    assert(media23_decode(&m,p,sizeof p)==-1 && !m.elapsed);
    p[26]=0x0b;p[21]=0;
    assert(!media23_decode(&m,p,sizeof p));
    puts("PASS UI23 media: device, elapsed time, duration, play/pause, removal, invalid VMF");
}

int main(void) {
    test_media();
    uint8_t p[41]={[0]=2,[20]=111,[24]=15,[26]=0x3d,0x6c,0x25,
                   ' ',' ',' ',' ',' ',' ',' ',' ',0,0xff,1,0};
    struct radio23 r={0};
    assert(radio23_decode(&r,p,sizeof p)==1);
    assert(r.fm && r.khz==95800 && !*r.station);
    memcpy(p+29,"RCD 330 ",8);
    assert(radio23_decode(&r,p,sizeof p)==1 && !strcmp(r.station,"RCD 330"));
    memcpy(p+29,"BAYERN 3",8);
    assert(radio23_decode(&r,p,sizeof p)==1 && !strcmp(r.station,"BAYERN 3"));
    p[26]=0x3f;
    assert(!radio23_decode(&r,p,sizeof p) && !strcmp(r.station,"BAYERN 3"));
    p[26]=0x3e;
    assert(radio23_decode(&r,p,sizeof p)==-1 && !r.khz && !*r.station);
    p[26]=0x3d;
    for(int i=0;i<256;i++) {
        p[36]=(uint8_t)i;
        assert(radio23_decode(&r,p,sizeof p)==1 && r.khz==95800);
        assert((r.station[0]!=0)==(i>=32 && i<=126) && !r.station[8]);
    }
    p[36]='3';
    p[37]=3;
    assert(radio23_decode(&r,p,sizeof p)==-1); // FM frequency on AM
    p[27]=0x13;p[28]=2;
    assert(radio23_decode(&r,p,sizeof p)==1 && !r.fm && r.khz==531 && !*r.station);
    p[37]=0;
    assert(radio23_decode(&r,p,sizeof p)==-1); // AM frequency on FM
    p[27]=0;p[28]=0x32;
    assert(radio23_decode(&r,p,sizeof p)==-1); // empty preset sentinel
    p[27]=0x6c;p[28]=0x25;p[39]=2;
    assert(radio23_decode(&r,p,sizeof p)==-1); // seeking
    p[39]=1;
    for(size_t n=0;n<sizeof p;n++)assert(radio23_decode(&r,p,n)<=0);
    for(int n=0;n<256;n++) {
        p[24]=(uint8_t)n;
        assert((radio23_decode(&r,p,sizeof p)==1)==(n==15));
    }
    p[24]=15;p[25]=1;
    assert(radio23_decode(&r,p,sizeof p)==-1);
    p[25]=0;p[21]=1;
    assert(!radio23_decode(&r,p,sizeof p));
    p[21]=0;p[20]=112;
    assert(!radio23_decode(&r,p,sizeof p));
    p[20]=111;p[0]=1;
    assert(!radio23_decode(&r,p,sizeof p));
    assert(!radio23_decode(NULL,p,sizeof p) && !radio23_decode(&r,NULL,sizeof p));
    puts("PASS UI23 tuner: FM/AM, RDS PS, seeking, band change, invalid and truncated VMF");
}
