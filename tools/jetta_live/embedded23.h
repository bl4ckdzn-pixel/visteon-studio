/* Only linked into the single-file build. Inflate directly into renderer
 * memory, without extracting any file or relying on writable storage. */
#include "ui23_resources.h"
extern int uncompress(unsigned char *,unsigned long *,const unsigned char *,unsigned long);
static int expand23(uint8_t *dest,unsigned long expected,const uint8_t *src,unsigned long size) {
    unsigned long written=expected;
    return uncompress(dest,&written,src,size)==0 && written==expected;
}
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
