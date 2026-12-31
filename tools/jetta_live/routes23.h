#ifndef JETTA_ROUTES23_H
#define JETTA_ROUTES23_H
// Cabeçalho b8 compartilhado (def em views23.h), usado também por home23.h.
#if defined(VST_ARM23_DISPLAY) || defined(VST_IN_PROCESS23)
// Nem todo teste que inclui as rotas usa estas duas.
__attribute__((unused)) static void header23(const char *title);
__attribute__((unused)) static int header_back_tap23(int x,int y);
#endif
// The ARM display and its reader exchange the page as a single ASCII digit.
// Keep the seven original numbers intact for the separate VMF benchmark.
enum panel_page {SPORT23, STATUS23, HOME23, MENU23, MORE23, VEHICLE23, AUDIO23,
#if defined(VST_ARM23_DISPLAY) && !defined(VST_IN_PROCESS23)
                 TRIP_START23, TRIP_LONG23, SPORT_OIL23,
#endif
                 NUM_VIEWS23};
static const char *const panel_pages[]={"sport","status","home","menu","more","vehicle","audio",
#if defined(VST_ARM23_DISPLAY) && !defined(VST_IN_PROCESS23)
                                        "tripStart","tripLong","sportOil",
#endif
};
_Static_assert(NUM_VIEWS23<=10,"one digit per guest page");
_Static_assert(sizeof panel_pages/sizeof *panel_pages==NUM_VIEWS23,"page names");
#ifdef VST_IN_PROCESS23
// Keep the legacy guest protocol (one digit per page) unchanged.
enum private_view23 { SETTINGS23=NUM_VIEWS23, TUNER23, PHOTOS23, MODE23,
                      TRIP_START23, TRIP_FUEL23, TRIP_LONG23, BALANCE23, PLAYBACK23,
                      ONLINE23, CONNECT23, PHONE23, NAV23, TRAFFIC23, TV23,
                      COLORS23, PERSONALIZE_HOME23, SOUND_CFG23, EQ23,
                      MANUAL_TUNE23, FM_LIST23,
                      DATETIME23, LANGUAGE23, KBLANG23, UNITS23, SYSINFO23, CREDITS23,
                      TIREPRESS23, INDIVIDUAL23, LAPTIMER23,
                      APPCONN23, CARPLAY23, PROJECTION23, ANDROIDAUTO23, MIRRORLINK23,
                      PAGESEDIT23, FMSET23, MEDIASET23, SOURCES23,
                      CLIMATE23, VEHDIAG23, VOLSET23, VOLLEVEL23,
                      BAND23, ERASE23, SCAN23, BTSET23, PHONESET23, DIAL23,
                      START23, NAME23, MOREOPT23, MYPAGE23, TRIPRESET23,
                      PHOTOLIST23, PHOTOSRC23, PHOTOSET23, RESET23, SPOTIFY23, MIRROR23,
                      OFFROAD23, ECO23,
                      PRIVATE_END23 };
#endif

// Coordinates refer exclusively to the private UI23 surface. Do not pass
// through unimplemented tiles to the original program or start a demo.
static int panel_route23(int page,int x,int y) {
    if((unsigned)x>=800 || (unsigned)y>=480)return -1;
    if(page==HOME23 && y>=42)return x>=544&&y>=261?AUDIO23:SPORT23;
    if(page==VEHICLE23 && x<320 && y>=100 && y<380)return STATUS23;
#if defined(VST_ARM23_DISPLAY) && !defined(VST_IN_PROCESS23)
    if(page==VEHICLE23 && y>=400)return x<400?TRIP_START23:SPORT23;
    if(page==TRIP_START23 || page==TRIP_LONG23) {
        if(y>=400)return x<400?VEHICLE23:SPORT23;
        if(y>=42 && y<105 && (x<96 || x>=704))
            return page==TRIP_START23?TRIP_LONG23:TRIP_START23;
    }
    if((page==SPORT23 || page==SPORT_OIL23) && x>=545 && x<745 && y>=120 && y<390)
        return page==SPORT23?SPORT_OIL23:SPORT23;
#endif
    if(page!=MENU23 && page!=MORE23)return -1;
    if(y>=420 && x>=350 && x<450)return x<400?MENU23:MORE23;
    if(y>=245 && y<395){
        if(page==MENU23 && x>=235 && x<385)return VEHICLE23;
        if(page==MORE23 && x>=55 && x<205)return AUDIO23;
    }
    return -1;
}

enum { RETURN_OEM23 = -2 };
static inline int panel_tap23(int page,int x,int y) {
    if((unsigned)x>=800 || (unsigned)y>=480)return -1;
    if((x>=708&&y<42)||(page==MENU23&&x>=55&&x<205&&y>=51&&y<201))
        return RETURN_OEM23;
    if(y<42)return x<180?MENU23:HOME23;
    return panel_route23(page,x,y);
}
#endif
