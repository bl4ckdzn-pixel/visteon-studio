/* Only linked into the single-file build. Inflate directly into renderer
 * memory, without extracting any file or relying on writable storage. */
#include "ui23_resources.h"
extern int uncompress(unsigned char *,unsigned long *,const unsigned char *,unsigned long);
static int expand23(uint8_t *dest,unsigned long expected,const uint8_t *src,unsigned long size) {
    unsigned long written=expected;
    return uncompress(dest,&written,src,size)==0 && written==expected;
}
#ifdef PREVIEW_LEN
/* Pacote da referência UI23-Completo (embed23.py): os segmentos de ui23ref.raw
 * vão para os mesmos deslocamentos absolutos que load_discover_file23 usa, e
 * media5532.raw para mediaArt (ícones OEM). */
static int load_embedded23(void) {
    static const struct { size_t at, len; } seg[]={
        {4096,PREVIEW_LEN},{20000000,468u*223u*4u},{24000000,2985524},
        {90948418,LEN_JETTA},{UI23_REF_EXTRA_OFFSET,UI23_REF_EXTRA_LEN},
        {UI23_REF_START_OFFSET,UI23_REF_START_LEN}};
    enum { SEGMENTS=sizeof seg/sizeof seg[0] };
    size_t total=0;
    for(size_t i=0;i<SEGMENTS;i++) {
        if(seg[i].at+seg[i].len>B8_BYTES)return 0;
        total+=seg[i].len;
    }
    uint8_t *packed=malloc(total);
    uint8_t *raw=mmap(NULL,B8_BYTES,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    int ok=packed && raw!=MAP_FAILED &&
           expand23(font,sizeof font,font_z23,sizeof font_z23) &&
           expand23(packed,total,assets_z23,sizeof assets_z23) &&
           expand23(mediaArt,sizeof mediaArt,media_z23,sizeof media_z23) &&
           expand23(volumeArt,sizeof volumeArt,volume_z23,sizeof volume_z23) &&
           expand23(parkArt,sizeof parkArt,park_z23,sizeof park_z23);
    if(ok) {
        size_t from=0;
        for(size_t i=0;i<SEGMENTS;i++) {
            memcpy(raw+seg[i].at,packed+from,seg[i].len);
            from+=seg[i].len;
        }
        art=raw;
    } else if(raw!=MAP_FAILED)munmap(raw,B8_BYTES);
    free(packed);
    return ok;
}
#else
static int load_embedded23(void) {
    size_t base=ui_clima.offset;
    if(base!=90908238 || dpCabinSeats.offset!=94541250 || B8_BYTES!=107446686)return 0;
    uint8_t *raw=mmap(NULL,B8_BYTES,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(raw==MAP_FAILED)return 0;
    if(!expand23(font,sizeof font,font_z23,sizeof font_z23) ||
       !expand23(raw+base,B8_BYTES-base,assets_z23,sizeof assets_z23)) {
        munmap(raw,B8_BYTES);
        return 0;
    }
    art=raw;
    return 1;
}
#endif
