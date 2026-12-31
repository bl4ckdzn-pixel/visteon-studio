// Decodes a recording of raw AAC-ELD packets (16-bit length before each one)
// and checks the tone in it. Made to run in the radio's own build under
// qemu-arm: test_sound23 FILE HZ.
#include <stdio.h>
#include <stdlib.h>
#include "sound23.h"
int main(int argc,char **argv) {
    static int16_t pcm[4096];
    uint8_t len[2],data[4096];
    FILE *f=argc==3?fopen(argv[1],"rb"):NULL;
    long frames=0,crossings=0;
    int last=0,peak=0;
    if(!f)return 2;
    while(fread(len,1,2,f)==2){
        const int n=len[0]<<8|len[1];
        if(n>(int)sizeof data || fread(data,1,(size_t)n,f)!=(size_t)n)return 3;
        const int got=decode23(8,data,n,pcm,2048);
        for(int i=0;i<got;i++){
            const int v=pcm[i*2];
            if((last<0)!=(v<0))crossings++;
            last=v;if(abs(v)>peak)peak=abs(v);
        }
        frames+=got;
    }
    const double hz=frames?crossings*44100./2/frames:0;
    volume23(-144);
    printf("sound23: %ld frames, %.0f Hz, peak %d, mute %d\n",frames,hz,peak,sound23.gain);
    return !(frames>40000 && fabs(hz-atof(argv[2]))<8 && peak>5000 && !sound23.gain);
}
