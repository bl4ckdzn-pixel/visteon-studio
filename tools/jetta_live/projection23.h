#ifndef JETTA_PROJECTION23_H
#define JETTA_PROJECTION23_H
// Apple CarPlay as a page of UI23. carplay_App draws on the plane below, so
// the page is a hole while the phone has the screen. The host owns the
// session (igdt_source/ui23_carplay.h). Here are only the page, the order to
// open or cover it and the contacts that belong to the phone.
enum { CONTACTS23=32, CP_CONFIRM_MS23=5000, CP_ANSWER_MS23=3000, CP_REPEAT_MS23=1000 };
static struct { int kind,x,y; } contacts23[CONTACTS23];
static unsigned contact_first23,contact_count23;
static int projecting23,contact_held23,contact_x23,contact_y23;
static int cp_last23=-1;
static uint64_t cp_opened23,cp_covered23,cp_confirm23;

static int carplay_offered23(void) {
    const struct ui23_state *s=state23();
    return s->usb_phone==2 && (s->usb_apps&2);
}
static int bt_in_use23(void) {
    const struct ui23_state *s=state23();
    for(int i=0;i<s->paired_count && i<UI23_NAMES;i++)if(s->paired[i].connected)return 1;
    return 0;
}
// The factory asks before it takes the phone off Bluetooth. So does this:
// the first tap explains, the second within five seconds opens.
static int open_carplay23(int from) {
    if(!carplay_offered23())return CARPLAY23;
    if(state23()->carplay!=UI23_CP_HIDDEN && bt_in_use23() &&
       (!cp_confirm23 || frame_now23-cp_confirm23>=CP_CONFIRM_MS23)){
        cp_confirm23=frame_now23;
        notify23("O Bluetooth será desligado. Toque de novo para abrir");
        return from;
    }
    cp_confirm23=0;
    if(!ask23(UI23_DO_CARPLAY,1,0))return from;
    cp_opened23=frame_now23;
    notice_until23=0;
    return PROJECTION23;
}

static void queue_contact23(int kind,int x,int y) {
    if(contact_count23 && kind==2){          // only the newest position matters
        unsigned last=(contact_first23+contact_count23-1)%CONTACTS23;
        if(contacts23[last].kind==2){contacts23[last].x=x;contacts23[last].y=y;return;}
    }
    if(contact_count23==CONTACTS23){
        if(kind!=3)return;
        contact_count23--;                   // a lift is never lost
    }
    unsigned i=(contact_first23+contact_count23++)%CONTACTS23;
    contacts23[i].kind=kind;contacts23[i].x=x;contacts23[i].y=y;
}
static void stop_contact23(void) {
    if(contact_held23)queue_contact23(3,contact_x23,contact_y23);
    contact_held23=0;
}
static void project_contact23(enum ui23_contact phase,int x,int y) {
    int inside=(unsigned)x<800 && (unsigned)y<480;
    if(phase==UI23_DOWN && inside && !contact_held23){contact_held23=1;queue_contact23(1,x,y);}
    else if(phase==UI23_MOVE && inside && contact_held23)queue_contact23(2,x,y);
    else if(contact_held23 && phase!=UI23_DOWN){
        if(inside){contact_x23=x;contact_y23=y;}
        stop_contact23();
        return;
    }else return;
    contact_x23=x;contact_y23=y;
}
int ui23_projecting(void) {return projecting23;}
int ui23_take_contact(int *kind,int *x,int *y) {
    if(!kind || !x || !y || !contact_count23)return 0;
    *kind=contacts23[contact_first23].kind;
    *x=contacts23[contact_first23].x;*y=contacts23[contact_first23].y;
    contact_first23=(contact_first23+1)%CONTACTS23;contact_count23--;
    return 1;
}

static int projection_failed23(void) {
    const int now=state23()->carplay;
    return now==UI23_CP_FAILED || (now!=UI23_CP_OPENING && now!=UI23_CP_SHOWN &&
                                   frame_now23-cp_opened23>=CP_ANSWER_MS23);
}
static void render_projection23(void) {
    if(state23()->carplay==UI23_CP_SHOWN){projecting23=1;return;}   // ui23_draw leaves the hole
    int failed=projection_failed23();
    guide=1;
    dpHelpText=failed?"O CarPlay não abriu.":"Abrindo o CarPlay";
    dpHelpNote=failed?"Toque aqui para tentar de novo.":"Desbloqueie o iPhone e aceite o pedido na tela dele.";
    refpage23(U_HELP);
    dpHelpText=dpHelpNote=NULL;
}
static int projection_tap23(int x,int y) {
    if(header_back_tap23(x,y))return APPCONN23;
    if(slot22(y)==5)return SYSINFO23;
    if(y>=120 && y<340 && projection_failed23())return open_carplay23(PROJECTION23);
    return PROJECTION23;
}
#endif
