// Sound of the mirrored phone: AAC to 16-bit, handed to the unit's aplay on
// the media output. The output is taken only while there is something to hear.
#ifndef TELA23_SOUND_H
#define TELA23_SOUND_H
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <libavcodec/avcodec.h>
enum { QUIET23=16, REST23=44100*3 };       // 3 s of silence give the output back
static struct { AVCodecContext *dec; AVPacket *pkt; AVFrame *pic; int type,fd,pid,silence; volatile int gain; } sound23={.fd=-1,.gain=65536};

static void volume23(float db) {sound23.gain=db<=-144.f?0:db>=0?65536:(int)(65536.f*powf(10.f,db/20.f));}
static void sound_close23(void) {
    if(sound23.fd>=0)close(sound23.fd);
    if(sound23.pid>0){kill(sound23.pid,SIGTERM);waitpid(sound23.pid,NULL,0);}
    sound23.fd=-1;sound23.pid=0;
}
static void sound_open23(void) {
    int p[2];
    if(pipe(p))return;
    const pid_t pid=fork();
    if(!pid){
        dup2(p[0],0);
        for(int i=3;i<256;i++)close(i);
        execlp("aplay","aplay","-q","-D","plughw:0,2","-t","raw","-f","S16_LE","-r","44100","-c","2",(char *)NULL);
        _exit(127);
    }
    close(p[0]);
    if(pid<0){close(p[1]);return;}
    fcntl(p[1],F_SETFL,O_NONBLOCK);
    fcntl(p[1],F_SETFD,FD_CLOEXEC);
    sound23.fd=p[1];sound23.pid=pid;
}
static int sound_setup23(int type) {
    // AudioSpecificConfig, 44.1 kHz stereo: 8 = AAC-ELD of mirroring, 4 = AAC-LC.
    static const uint8_t eld[]={0xf8,0xe8,0x50,0x00},lc[]={0x12,0x10};
    const uint8_t *cfg=type==8?eld:type==4?lc:NULL;
    const int n=type==8?4:2;
    if(sound23.type==type)return sound23.dec?0:-1;
    avcodec_free_context(&sound23.dec);
    sound23.type=type;
    const AVCodec *codec=cfg?avcodec_find_decoder(AV_CODEC_ID_AAC):NULL;
    if(!codec || !(sound23.dec=avcodec_alloc_context3(codec)))return -1;
    sound23.dec->extradata=av_mallocz((size_t)n+AV_INPUT_BUFFER_PADDING_SIZE);
    if(sound23.dec->extradata){memcpy(sound23.dec->extradata,cfg,(size_t)n);sound23.dec->extradata_size=n;}
    // For ELD frames the decoder repeats this field and never fills it in.
    sound23.dec->sample_rate=44100;
    if(!sound23.pkt)sound23.pkt=av_packet_alloc();
    if(!sound23.pic)sound23.pic=av_frame_alloc();
    if(!sound23.pkt || !sound23.pic || !sound23.dec->extradata || avcodec_open2(sound23.dec,codec,NULL)<0){
        avcodec_free_context(&sound23.dec);
        return -1;
    }
    return 0;
}
static int sample23(const AVFrame *f,int ch,int i) {
    const int c=ch<f->ch_layout.nb_channels?ch:0;
    float v=0;
    if(f->format==AV_SAMPLE_FMT_FLTP)v=((float *)f->extended_data[c])[i]*32767.f;
    else if(f->format==AV_SAMPLE_FMT_S32P)v=(float)(((int32_t *)f->extended_data[c])[i]>>16);
    v*=(float)sound23.gain/65536.f;
    return v>32767.f?32767:v<-32768.f?-32768:(int)v;
}
// Decodes one packet into out (stereo). Returns frames, 0 when there is none.
static int decode23(int type,const uint8_t *data,int size,int16_t *out,int room) {
    int total=0;
    if(size<=0 || sound_setup23(type))return 0;
    if(av_new_packet(sound23.pkt,size))return 0;
    memcpy(sound23.pkt->data,data,(size_t)size);
    const int sent=avcodec_send_packet(sound23.dec,sound23.pkt);
    av_packet_unref(sound23.pkt);
    if(sent<0)return 0;
    while(!avcodec_receive_frame(sound23.dec,sound23.pic)){
        for(int i=0;i<sound23.pic->nb_samples && total<room;i++,total++)
            for(int c=0;c<2;c++)out[total*2+c]=(int16_t)sample23(sound23.pic,c,i);
        av_frame_unref(sound23.pic);
    }
    return total;
}
static void play23(int type,const uint8_t *data,int size) {
    static int16_t pcm[2048*2];
    const int n=decode23(type,data,size,pcm,2048);
    int loud=0;
    if(n<=0)return;
    for(int i=0;i<n*2 && !loud;i++)loud=pcm[i]>QUIET23 || pcm[i]<-QUIET23;
    sound23.silence=loud?0:sound23.silence+n;
    if(sound23.silence>REST23){sound23.silence=REST23;sound_close23();return;}
    if(sound23.fd<0 && loud)sound_open23();
    // A full pipe means that nobody takes the sound. It is dropped, never waited for.
    if(sound23.fd>=0 && write(sound23.fd,pcm,(size_t)n*4)<0 && errno!=EAGAIN)sound_close23();
}
#endif
