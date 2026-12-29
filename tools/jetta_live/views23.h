#ifndef JETTA_VIEWS23_H
#define JETTA_VIEWS23_H
#include <errno.h>
#include <sys/mman.h>

#include "routes23.h"

// Absolute UI23 offsets. The standalone VMF bench still uses the old compact
// file. In-process views also need the climate icons, photos and cabins.
static int load_discover_file23(const char *path, int optional) {
    FILE *f=fopen(path,"rb");
    if(!f)return optional && errno==ENOENT;
    _Static_assert(B8_BYTES==107446686,"UI23.1 header required");
    size_t base=dpFront.offset,first=4u*dpFront.w*dpFront.h,last=dpMode0.offset;
#ifdef VST_IN_PROCESS23
    base=ui_clima.offset;
    first=0;
    last=base;
    int ok=base==90908238 &&
#else
    int ok=base==90948418 && last>=base+first && last<B8_BYTES &&
#endif
           !fseek(f,0,SEEK_END) && ftell(f)==(long)(B8_BYTES-base) && !fseek(f,0,SEEK_SET);
    if(ok) {
        void *mapping=mmap(NULL,B8_BYTES,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        ok=mapping!=MAP_FAILED;
        if(ok) {
            uint8_t *raw=mapping;
            ok=fread(raw+base,1,first,f)==first && !fseek(f,(long)(last-base),SEEK_SET)
               && fread(raw+last,1,B8_BYTES-last,f)==B8_BYTES-last;
            if(ok)art=raw;
            else munmap(mapping,B8_BYTES);
        }
    }
    fclose(f);
    return ok;
}
#ifndef VST_IN_PROCESS23
static int load_discover23(void) { return load_discover_file23("/opt/vstudio/discover.raw",1); }
#endif

static void render_vehicle23(const struct live *s,int connected,uint64_t now) {
    static const int ids[]={DOOR_DRIVER,DOOR_PASSENGER,DOOR_RL,DOOR_RR,HOOD,TRUNK};
    static const char *labels[]={"Motorista","Passageiro","Traseira esq.","Traseira dir.","Capô","Porta-malas"};
    dpBase();
    grad(0,42,800,135,0x040405,0x202024);
    grad(0,177,800,216,0x1a1a1f,0);
    vc(400,53,"Estado do veículo",1,0xffffff);
    for(int i=0;i<6;i++) {
        int known=connected&&available(s,ids[i],now);
        int open=known&&s->field[ids[i]].value;
        const char *state=!known?"--":open?(i<4?"Aberta":"Aberto"):(i<4?"Fechada":"Fechado");
        int y=111+i*45;
        vt(27,y,labels[i],0,0xe1e2e5);
        vt(302-measure(state,0),y,state,0,open?0xffc342:known?0xffffff:0x999999);
        if(i<5)box(26,y+35,278,1,0x454548);
    }
    if(art){
        dpCar(dpFront,539,313,414);
        dpReflection(332,746,313,80);
    }
    box(0,398,800,1,0xd71926);
}

static void render_audio23(const struct live *s,int connected,uint64_t now) {
    dpBase();
    vc(400,53,"Som",1,0xffffff);
    grad(0,96,800,144,0x050506,0x202024);
    grad(0,240,800,150,0x202024,0x030304);
    if(art)sprite(dpArtSound,102,167,-1);
    const int ids[]={VOLUME_RAW,MUTE,MUTE_1,MUTE_2,MUTE_3};
    const char *names[]={"Volume bruto","Mudo","Saída 1 · mudo","Saída 2 · mudo","Saída 3 · mudo"};
    for(int i=0;i<5;i++) {
        char raw[12];
        int known=connected&&available(s,ids[i],now);
        int val=known?s->field[ids[i]].value:0;
        snprintf(raw,sizeof raw,"%d",val);
        const char *state=!known?"--":i==0?raw:val?"Ligado":"Desligado";
        int y=122+i*51;
        vt(320,y,names[i],0,0xc9cccf);
        vt(726-measure(state,0),y,state,0,known?0xffffff:0x999999);
        if(i<4)box(318,y+39,412,1,0x454548);
    }
    box(0,398,800,1,0x489bff);
    vc(400,427,"Áudio da central",0,0xb4b6bd);
}

#endif
