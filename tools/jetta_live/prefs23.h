#ifndef JETTA_PREFS23_H
#define JETTA_PREFS23_H
#ifdef VST_IN_PROCESS23
// Interface choices only: colours, language, layout. No credential, vehicle
// value or service state. The host decides where the block is kept.
enum { PREFS23_VERSION=1, PREFS23_DATA=4, PREFS23_USED=PREFS23_DATA+26+90+17 };
_Static_assert(PREFS23_USED+2<=UI23_PREFERENCES,"preferences block");

static unsigned prefs_sum23(const uint8_t *d,unsigned n) {
    unsigned crc=0xffff;
    while(n--){
        crc^=(unsigned)*d++<<8;
        for(int i=0;i<8;i++)crc=crc&0x8000?(crc<<1^0x1021)&0xffff:crc<<1&0xffff;
    }
    return crc;
}
struct pref23 { int *value,low,high; };
#define PREF_LIST23 \
    {&menuTone,-2,55},{&manualHue,0,9},{&automatic,0,1},{&brightness,0,9}, \
    {&jLang,0,2},{&sys_kb23[0],0,1},{&sys_kb23[1],0,1},{&sys_kb23[2],0,1}, \
    {&units,0,7},{&splash,0,6},{&home_layout23[0],0,H_COUNT23-1}, \
    {&home_layout23[1],0,H_COUNT23-1},{&home_layout23[2],0,H_COUNT23-1}, \
    {&dialset[0],0,9},{&dialset[1],0,9},{&dialset[2],0,9}, \
    {&facePQ[0],0,3},{&facePQ[1],0,3},{&facePQ[2],0,3}, \
    {&individual[0],0,3},{&individual[1],0,3},{&individual[2],0,3}, \
    {&dpLoop,0,1},{&dpSeconds,3,10},{&nPages,0,30},{&show_start23,0,1}

unsigned ui23_preferences(uint8_t out[UI23_PREFERENCES]) {
    if(!out || !host.present)return 0;
    int units=(int)unitMask;
    const struct pref23 list[]={PREF_LIST23};
    _Static_assert(sizeof list/sizeof *list==26,"preferences version");
    memset(out,0,UI23_PREFERENCES);
    out[0]='U';out[1]='3';out[2]=PREFS23_VERSION;out[3]=PREFS23_USED;
    uint8_t *d=out+PREFS23_DATA;
    for(unsigned i=0;i<26;i++)*d++=(uint8_t)(*list[i].value-list[i].low);
    for(int i=0;i<30;i++,d+=3){
        int n=i<nPages?counts[i]:0,id[4]={15,15,15,15};
        for(int k=0;k<n && k<4;k++)id[k]=pages[i][k];
        d[0]=(uint8_t)n;d[1]=(uint8_t)(id[0]|id[1]<<4);d[2]=(uint8_t)(id[2]|id[3]<<4);
    }
    memcpy(d,dpDriver,17);
    unsigned sum=prefs_sum23(out,PREFS23_USED);
    out[PREFS23_USED]=(uint8_t)sum;out[PREFS23_USED+1]=(uint8_t)(sum>>8);
    return PREFS23_USED+2;
}

int ui23_restore_preferences(const uint8_t *data,unsigned size) {
    if(!data || !host.present || size!=PREFS23_USED+2 || data[0]!='U' || data[1]!='3' ||
       data[2]!=PREFS23_VERSION || data[3]!=PREFS23_USED ||
       prefs_sum23(data,PREFS23_USED)!=(data[PREFS23_USED]|(unsigned)data[PREFS23_USED+1]<<8))return 0;
    int units=0;
    const struct pref23 list[]={PREF_LIST23};
    const uint8_t *d=data+PREFS23_DATA;
    // Check the whole block first. Never apply half of a damaged one.
    for(unsigned i=0;i<26;i++)if(d[i]>list[i].high-list[i].low)return 0;
    const uint8_t *page_data=d+26;
    int stored=d[24];
    for(int i=0;i<stored;i++){
        const uint8_t *p=page_data+3*i;
        int id[]={p[1]&15,p[1]>>4,p[2]&15,p[2]>>4};
        if(p[0]<1 || p[0]>4)return 0;
        for(int k=0;k<p[0];k++)if(id[k]>11)return 0;
    }
    const uint8_t *name=page_data+90;
    unsigned length=0;
    while(length<17 && name[length])length++;
    if(length==17)return 0;
    for(unsigned i=0;i<length;i++)
        if(!strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789- ",name[i]))return 0;
    for(unsigned i=0;i<26;i++)*list[i].value=d[i]+list[i].low;
    // Older versions had other palettes. Their ten colors, in the order of
    // vivid, and for the other tones the nearest color of this one.
    static const uint8_t ten[10]={ORIGINAL_COLOR23,0,13,4,30,16,25,29,8,18};
    if(menuTone!=-1 && menuTone<FIRST_TONE23){
        int best=menuTone==-2?ten[manualHue]:0,least=INT32_MAX;
        for(int i=0;menuTone>=0 && i<COLORS_TOTAL23;i++){
            int apart=0;
            for(int s=0;s<24;s+=8){
                int d=(int)(tones[menuTone]>>s&255)-(int)(tones[FIRST_TONE23+i]>>s&255);
                apart+=d*d;
            }
            if(apart<least){least=apart;best=i;}
        }
        menuTone=best==ORIGINAL_COLOR23?-1:FIRST_TONE23+best;
    }
    manualHue=automatic=0;
    memcpy(dpDriver,name,17);
    unitMask=(unsigned)units;
    for(int i=0;i<nPages;i++){
        const uint8_t *p=page_data+3*i;
        int id[]={p[1]&15,p[1]>>4,p[2]&15,p[2]>>4};
        counts[i]=p[0];
        for(int k=0;k<4;k++)pages[i][k]=k<p[0]?id[k]:0;
    }
    current=0;
    updateHue();
    if(show_start23)start_until23=START_PENDING23;
    return 1;
}
#undef PREF_LIST23

// CarPlay opens and ends by itself too: Siri on the phone, or the car icon
// inside CarPlay. Leaving the page covers it, as the factory HOME key does.
static void follow_projection23(uint64_t now) {
    int was=cp_last23,is=car23.carplay;
    cp_last23=is;
    if(page==PROJECTION23) {
        if((was==UI23_CP_OPENING || was==UI23_CP_SHOWN) && (is==UI23_CP_READY || is==UI23_CP_NONE))
            select_page23(primary_menu?RETURN_OEM23:MENU23);
        return;
    }
    if(is==UI23_CP_SHOWN && was!=UI23_CP_SHOWN && was!=-1) {
        if(!pressed){cp_opened23=now;select_page23(PROJECTION23);}
        return;
    }
    if((is==UI23_CP_SHOWN || is==UI23_CP_OPENING) && now-cp_covered23>=CP_REPEAT_MS23) {
        cp_covered23=now;
        frame_now23=now;
        ask23(UI23_DO_CARPLAY,0,0);
    }
}

static void state_popup23(uint64_t now);
int ui23_update_state(const struct ui23_state *state) {
    uint64_t now;
    if(!state || !host.present || !read_clock23(&now) || state->sampled_ms>now ||
       now-state->sampled_ms>=STATE_MS23 ||
       (car_known23 && state->sampled_ms<car23.sampled_ms))return 0;
    car23=*state;
    car_known23=1;
    vip_state23(&car23,&reports,now);
    accept_state23(now);
    state_popup23(now);
    follow_projection23(now);
    follow_library23(now);
    follow_mirror23(now);
    return 1;
}

int ui23_take_order(struct ui23_order *order) {
    uint64_t now;
    if(!order || !host.present || !read_clock23(&now))return 0;
    while(order_count23){
        unsigned i=order_first23;
        order_first23=(order_first23+1)%ORDERS23;
        order_count23--;
        // A tap must act at once or not at all.
        if(now>=orders23[i].at && now-orders23[i].at<ORDER_MS23){
            *order=orders23[i].order;
            return 1;
        }
    }
    if(store_pending23){
        store_pending23=0;
        *order=(struct ui23_order){.command=UI23_DO_STORE};
        return 1;
    }
    return 0;
}
#endif
#endif
