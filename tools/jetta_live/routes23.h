#ifndef JETTA_ROUTES23_H
#define JETTA_ROUTES23_H
enum panel_page {SPORT23, STATUS23, HOME23, MENU23, MORE23, VEHICLE23, AUDIO23, NUM_VIEWS23};
static const char *const panel_pages[]={"sport","status","home","menu","more","vehicle","audio"};
_Static_assert(sizeof panel_pages/sizeof *panel_pages==NUM_VIEWS23,"page names");
#ifdef VST_IN_PROCESS23
// Keep the legacy guest protocol (one digit per page) unchanged.
enum private_view23 { SETTINGS23=NUM_VIEWS23, TUNER23, PHOTOS23, MODE23,
                      TRIP_START23, TRIP_FUEL23, TRIP_LONG23, BALANCE23, PLAYBACK23 };
#endif

// Coordinates refer exclusively to the private UI23 surface. Do not pass
// through unimplemented tiles to the original program or start a demo.
static int panel_route23(int page,int x,int y) {
    if((unsigned)x>=800 || (unsigned)y>=480)return -1;
    if(page==HOME23 && y>=42)return x>=544&&y>=261?AUDIO23:SPORT23;
    if(page==VEHICLE23 && x<320 && y>=100 && y<380)return STATUS23;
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
