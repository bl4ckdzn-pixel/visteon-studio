/* Status row icons and the UI23 volume popup. Display only, no audio, phone or
 * vehicle command. Every icon needs a state reported by the unit itself. */
#ifndef JETTA_HEADER23_H
#define JETTA_HEADER23_H

static const struct live *status_live23; // set before each frame
static int header_height23(void);

// Shrink a white OEM glyph by averaging its coverage.
static void small_glyph23(const uint8_t *src,int w,int h,int x,int y,int dw,int dh,unsigned ink) {
    for(int j=0;j<dh;j++)for(int i=0;i<dw;i++) {
        int sum=0;
        for(int v=0;v<4;v++)for(int u=0;u<4;u++)
            sum+=src[4*(((4*j+v)*h/(4*dh))*w+(4*i+u)*w/(4*dw))+3];
        if(sum)alpha_px(x+i,y+j,ink,sum/16);
    }
}
static void battery23(int x,int y,int level) {
    const unsigned ink=0xe7e7e9;
    // The factory row has five pictures for the six reported levels.
    int cells=level>4?4:level;
    box(x,y,28,2,ink);box(x,y+13,28,2,ink);
    box(x,y,2,15,ink);box(x+26,y,2,15,ink);
    box(x+28,y+4,3,7,ink);
    if(!cells)box(x+4,y+4,3,7,0xff392f);
    for(int i=0;i<cells;i++)box(x+4+5*i,y+4,4,7,cells==1?0xff392f:ink);
}
// Called by dpStatusLine with the left edge of the outside temperature.
static void status_icons23(int right) {
    int x=right-14;
    if(bt_connected23(status_live23)) {
        if(status_live23->bt_battery_known) {
            x-=31;
            battery23(x,13,status_live23->bt_battery);
            x-=4;
        }
        x-=28;
        small_glyph23(OEM_BT_LIST,39,39,x,6,30,30,0xffffff);
        x-=6;
    }
    if(status_live23->mute_known && status_live23->mute_on)
        volumeBlit(volumeArt+V21_MUTE,x-39,7,39,27);
}

// drawVolume21 with the level reported by the unit. The strip covers the
// whole header of the current page and leaves its content untouched.
static void draw_audio_notice23(const struct audio23 *a,int height,uint64_t now) {
    if(!a->visible)return;
    int cy=(height-3)/2,page_id=bpage;
    box(0,0,800,height,0);
    if(a->muted==1 || !a->level)volumeBlit(volumeArt+V21_MUTE,381,cy-13,39,27);
    else volumeBlit(volumeArt+V21_MUSIC,381,cy-19,39,39);
    bpage=height>=62?10:height>=48?U_COMFORT:0;  // clip height of volumeRail
    volumeRail(0,800,height-2);
    volumeRail(1,(int)lround(audio_rail23(a,now)*800.),height-2);
    bpage=page_id;
}
#endif
