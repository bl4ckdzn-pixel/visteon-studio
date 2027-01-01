#ifndef JETTA_STREAMING23_H
#define JETTA_STREAMING23_H
#include "spotify23.h"
// Apps that live on the phone. Spotify has its own page (spotify23.h). Waze and
// any other app are seen here through screen mirroring (tools/tela23): the
// phone draws, the radio shows. Neither CarPlay nor a cable takes part. The
// phone sends its picture one way, so it is also where the app is touched.
enum { MR_REPEAT23=1000 };
static int mirror_app23;               // 0 Waze, 1 the whole phone: only the words differ
static uint64_t mirror_asked23;        // last "on screen", 0 when the plane was given back

static const char *mirror_note23(void) {
    static const char *const notes[]={"Receptor não instalado","Ligue a ponte Wi-Fi","Pronto para receber",
        "iPhone conectado","Tela recebida","Vídeo não aceito","Reiniciando"};
    const int s=state23()->mirror;
    return notes[s>=0 && s<=UI23_MR_RESTARTING?s:0];
}
static void follow_mirror23(uint64_t now) {
    const int on=page==MIRROR23 && car23.mirror==UI23_MR_SHOWING;
    if(!on && !mirror_asked23)return;
    if(on && mirror_asked23 && now-mirror_asked23<MR_REPEAT23)return;
    frame_now23=now;
    if(ask23(UI23_DO_MIRROR,on,0))mirror_asked23=on?now:0;
}
static void render_mirror23(void) {
    static const char *const steps[2][3]={
        {"Entre no Wi-Fi da ponte","Espelhar Tela: Jetta UI23","Abra o Waze no iPhone"},
        {"Entre no Wi-Fi da ponte","Central de Controle, Espelhar Tela","Escolha Jetta UI23"}};
    const int s=state23()->mirror;
    if(s==UI23_MR_SHOWING){projecting23=1;return;}   // ui23_draw leaves the hole
    dpBase();
    dpTitle(mirror_app23?"Espelhar iPhone":"Waze");
    dpAppIcon(mirror_app23?2:1,130,200,s>=UI23_MR_WAITING?mediaColor():0x6c7076);
    vc(130,268,mirror_note23(),0,s>=UI23_MR_WAITING?mediaColor():0x9399a1);
    for(int i=0;i<3;i++){
        const int y=112+72*i;
        char n[2]={(char)('1'+i),0};
        grad(270,y,500,60,0x1d232b,0x070a0e);
        vc(300,y+15,n,1,mediaColor());
        vt(330,y+18,steps[mirror_app23][i],0,0xffffff);
    }
    vc(400,352,"Os toques são feitos no iPhone. Prepare tudo antes de sair.",0,0xbdbdbd);
    vc(400,384,"O som do iPhone sai com uma fonte de Mídia escolhida.",0,0x9399a1);
}
static int mirror_tap23(int x,int y) {
    if(state23()->mirror==UI23_MR_SHOWING)return TV23;       // one touch brings the interface back
    return header_back_tap23(x,y)?TV23:MIRROR23;
}
static void render_streaming23(void) {
    const int phone=bt_in_use23(),mirror=state23()->mirror,ready=mirror>=UI23_MR_WAITING;
    const char *own=spotify_note23();
    memset(dpApps,0,sizeof dpApps);
    dpApps[0].on=1;
    dpApps[0].line[0]=own?own:phone?"Telefone conectado":"Conecte o telefone";
    dpApps[0].action="Abrir";
    for(int i=1;i<3;i++){
        dpApps[i].on=ready;
        dpApps[i].line[0]=mirror_note23();
        dpApps[i].action=mirror==UI23_MR_SHOWING?"Mostrar":"Como abrir";
    }
    refpage23(DP_TV);
}
static int streaming_tap23(int x,int y) {
    if(y>=393 && x<124){vehicle_menu23=SOURCE_PANEL23;return TV23;}
    if(y>=393)return x>=665?MEDIASET23:TV23;
    if(y<112 || y>=370 || x<26 || (x-26)%254>=240)return TV23;
    switch((x-26)/254){
    case 0:return SPOTIFY23;
    case 1:mirror_app23=0;return MIRROR23;
    case 2:mirror_app23=1;return MIRROR23;
    }
    return TV23;
}
#endif
