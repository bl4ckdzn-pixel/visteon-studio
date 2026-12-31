#ifndef JETTA_PAGES23_H
#define JETTA_PAGES23_H
// Private ARM views. No preview click handlers, trip counters, radio presets
// or fabricated drive profiles. A command leaves only as an order to the host
// (command23.h): this file never writes to an OEM service.
struct observations23 {
    struct ui23_trip trip[3];
    uint64_t range_at;
    int range_seen,range_km;
    uint64_t instant_at;
    unsigned instant_seen,instant_unit,instant10;
    uint64_t mode_at;
    unsigned trips, has_mode;
    int mode;
};
static struct observations23 observed;
static ui23_request request23;
static int recent23(uint64_t now,uint64_t t) {return now>=t && now-t<10000;}

// Desenha a página b8 da referência UI23-Completo (mesma rotina do exportador
// que gerou as telas Tela.png). Só estado de interface, nunca dado de veículo
// inventado. Páginas com rodapé b8 recolhem para a barra fina sem toque.

// The remaining range is common to the car, not stored per trip memory.
static void update_range23(uint64_t time,int km) {
    if(observed.range_seen && time<=observed.range_at)return;
    observed.range_seen=1;
    observed.range_at=time;
    observed.range_km=km;
}

static int menu_tiles;
static int sys_kb23[3]={0,0,0};   // igual additional22 da ref (nenhum extra)
#include "pages_live23.h"
#include "pages_car23.h"

// Brilho e cores da tela: the b8 color page (JettaUI.h colors17, bpage 13),
// exposed as a companion view. Read-only visual preference; no vehicle effect.
static void render_colors23(void) {
    bpage=13;
    colors17();
}
// Tap handling mirrors JettaUI.h's bpage==13 block, but navigation maps to the
// companion views: the back arrow returns to Ajustes instead of bShow(22).
static int colors_tap23(int x,int y) {
    int hit=1;
    // Geometria de 16-tela/04-brilho-e-cores (dpColors): ↩ no topo direito,
    // "Tema do menu" em botão largo no fim da página.
    if(y<104){
        if(x>=705){ if(choosingTone)choosingTone=0; else return SETTINGS23; }
        else hit=0;
    }else if(!choosingTone && y>=394 && x>=26 && x<774){
        choosingTone=1;
    }else if(y>=128 && y<186){
        if(choosingTone){ if(x<400)menuTone=-1; else if(menuTone==-1)menuTone=7; }
        else{ automatic=x<400; menuTone=automatic?-1:-2; }
    }else if(choosingTone){
        if(menuTone!=-1 && x>=32 && x<774 && y>=214 && y<332)
            menuTone=(x-32)/63+12*((y-214)/66);
        else hit=0;
    }else if(y>=214 && y<266 && x>=32 && x<768){
        manualHue=swatch[(x-32)/75]; automatic=0; menuTone=-2;
    }else if(y>=294 && y<=342 && x>=161 && x<=707)brightness=(x-160)/55;
    else hit=0;
    if(hit){                 // only persist on a real control hit, never a dead tap
        visualSave();
        save_choices23();
        if(state23()->backlight>=0 && !choosingTone && y>=294 && y<=342)ask23(UI23_DO_BACKLIGHT,brightness/2,0);
    }
    return COLORS23;
}
static void render_sysinfo23(void){
    dpTitle("Informações do sistema");  // dados reais HW (HARDWARE.md), nada fabricado
    row22(0,"Modelo   Visteon MIB2 STD+ PQ",PLAIN22,NULL,0,0);   // estilo informativo da ref (linha esmaecida)
    row22(1,"Part number   6RF035187C",PLAIN22,NULL,0,0);   // estilo informativo da ref (linha esmaecida)
    row22(2,"Hardware 557   Software 5532",PLAIN22,NULL,0,0);   // estilo informativo da ref (linha esmaecida)
    row22(3,"Firmware disponível   5532",PLAIN22,NULL,0,0);   // estilo informativo da ref (linha esmaecida)
    row22(4,"Resolução   800 x 480",PLAIN22,NULL,0,0);   // estilo informativo da ref (linha esmaecida)
}
static void render_credits23(void){
    dpTitle("Direitos autorais");
    vt(30,94,"Visteon Studio",2,0xffffff);
    vt(30,160,"Overlay somente leitura. Nada gravado na central.",1,0xdddddd);
    vt(30,200,"Fontes: VW Thesis MQB, Open Sans",1,0xdddddd);
    vt(30,240,"Estética inspirada na MIB2 do Passat B8",1,0xdddddd);
}
// 12 widgets, sem valores de sensor. O desenho com valores é render_mypage23.
static void render_pagesedit23(void){ bpage=21; jPages(); }
// ---- Task 10: Telefone/conexão (refs p65-69) ----
// App-Connect (ref p65): tela b8 nativa, estática e honesta (sem reivindicar conexão).
// App-Connect, CarPlay, Android Auto e MirrorLink usam as páginas b8 U_APP/U_HELP (refpage23).
// Só o aparelho que a central informou. A projeção em si continua na tela original.
#include "projection23.h"
#include "streaming23.h"
static void render_link23(int page){
    static char title[80];
    static const char *const kind[]={"","Dispositivo USB","iPhone","Android"};
    const struct ui23_state *s=state23();
    int phone=s->usb_phone>0 && s->usb_phone<=3?s->usb_phone:0;
    if(phone)snprintf(title,sizeof title,"Conectado: %s",s->usb_name[0]?s->usb_name:kind[phone]);
    guide=page==CARPLAY23?1:page==ANDROIDAUTO23?0:2;
    int app=page==APPCONN23 || page==CONNECT23;
    dpAppText=phone?title:NULL;
    dpHelpText=phone?title:NULL;
    dpHelpNote=!phone?NULL:!(s->usb_apps>>guide&1)?"Função não oferecida para este aparelho.":
        guide==1?"Toque aqui para abrir o CarPlay.":"Compatível. Abra pela tela original da central.";
    refpage23(app?U_APP:U_HELP);
    dpAppText=dpHelpText=dpHelpNote=NULL;
}
static int appconn_tap23(int x,int y){
    if(x>=716 && y<61)return MENU23;                 // ↩ (dpApp usa setupIcon/voltar)
    if(y>=220 && y<320){ int i=(x-40)/251;           // ícones dos 3 apps
        if(i==1)return open_carplay23(APPCONN23); if(i==0)return ANDROIDAUTO23; if(i==2)return MIRRORLINK23; }
    return APPCONN23;
}

static int draw_page23(uint64_t now) {
    frame_now23=now;
    car_use_vmf(&reports,1,now);
    link_dials23(now);
    switch(page){
    case SETTINGS23:render_settings23();break;
    case PERSONALIZE_HOME23:render_personalize_home23();break;
    case SOUND_CFG23:render_soundcfg23();break;
    case EQ23:render_eq23();break;
    case COLORS23:refpage23(13);break;
    case PHOTOS23:clock_page23(DP_IMAGES,now);break;
    case PHOTOLIST23:render_photolist23();break;
    case PHOTOSRC23:render_photosrc23();break;
    case PHOTOSET23:render_photoset23();break;
    case TUNER23:show_radio23(now);break;
    case MANUAL_TUNE23:render_manualtune23(now);break;
    case FM_LIST23:render_fmlist23(now);break;
    case BAND23:render_band23();break;
    case ERASE23:render_erase23();break;
    case DATETIME23:render_datetime23();break;
    case LANGUAGE23:render_language23();break;
    case KBLANG23:render_kblang23();break;
    case UNITS23:render_units23();break;
    case SYSINFO23:render_sysinfo23();break;
    case CREDITS23:refpage23(U_CREDIT);break;
    case RESET23:render_reset23();break;
    case MOREOPT23:render_moreopt23();break;
    case START23:render_start23();break;
    case NAME23:render_name23();break;
    case TIREPRESS23:dpTyres=1;alerts12=0;refpage23(1);dpTyres=0;break;
    case INDIVIDUAL23:refpage23(5);break;
    case LAPTIMER23:clock_page23(15,now);break;
    case OFFROAD23:refpage23(U_OFFROAD);break;
    case ECO23:show_eco23(now);break;
    case APPCONN23:case CONNECT23:case CARPLAY23:case ANDROIDAUTO23:case MIRRORLINK23:
        render_link23(page);break;
    case PROJECTION23:render_projection23();break;
    case PLAYBACK23:show_playback23(now);break;
    case PHONE23:show_phone23();break;
    case SCAN23:render_scan23();break;
    case BTSET23:render_btset23();break;
    case PHONESET23:render_phoneset23();break;
    case DIAL23:render_dial23();break;
    case ONLINE23:refpage23(10);break;        // 06-conexoes/01-car-net
    case NAV23:refpage23(11);break;           // 07-navegacao/01-mapa (demonstração rotulada)
    case TRAFFIC23:refpage23(12);break;       // 07-navegacao/08-transito
    case TV23:render_streaming23();break;
    case SPOTIFY23:render_spotify23();break;
    case MIRROR23:render_mirror23();break;
    case PAGESEDIT23:render_pagesedit23();break;
    case MYPAGE23:render_mypage23(now);break;
    case FMSET23:render_fmset23();break;
    case MEDIASET23:render_mediaset23();break;
    case SOURCES23:render_sources23();break;
    case MODE23:show_mode23(now);break;
    case CLIMATE23:render_climate_page23(now);break;
    case VEHDIAG23:render_vehdiag23(now);break;
    case BALANCE23:show_balance23(now);break;
    case VOLSET23:render_volset23();break;
    case VOLLEVEL23:render_vollevel23();break;
    case TRIPRESET23:render_tripreset23();break;
    case TRIP_START23:case TRIP_FUEL23:case TRIP_LONG23:show_trip23(page-TRIP_START23,now);break;
    default:
        if(!render(&reports,1,now,page))return 0;
        if(page==AUDIO23 && !primary_menu)footer23("Configurações de som","Som original");
        // VEHICLE23 desenha o próprio rodapé (Seleção/Rádio) em render_vehicle23
        return 1;
    }
    return save_surface();
}

static int handoff23(enum ui23_destination destination) {
    if(primary_menu)return RETURN_OEM23;
    uint64_t id=active_grant;
    ui23_background();
    // An intent is not an input event. Never proxy a tap from our menu to
    // the original program. Only the host decides whether to open a feature.
    if(id && request23)request23(host.ctx,destination);
    return -1;
}
// Páginas desenhadas com dpBase() + barra de status (as demais usam título b8).
static int status_bar_page23(int page){
    switch(page){
    case MENU23:case MORE23:case HOME23:case STATUS23:case SPORT23:case VEHICLE23:
    case TUNER23:case PLAYBACK23:case PHOTOS23:case TRIP_START23:case TRIP_FUEL23:case TRIP_LONG23:
    case PHONE23:case NAV23:case TRAFFIC23:case TV23:case APPCONN23:case CONNECT23:
    case TIREPRESS23:case VEHDIAG23:case LAPTIMER23:case OFFROAD23:case ECO23:case PAGESEDIT23:case MYPAGE23:return 1;
    }
    return 0;
}
// Páginas cujo rodapé se recolhe. Nas demais o primeiro toque já vale.
static int footer_page23(int page) {
    return page==AUDIO23?!primary_menu:status_bar_page23(page) &&
           page!=MENU23 && page!=MORE23 && page!=HOME23 && page!=PAGESEDIT23 && page!=MYPAGE23;
}
// Popup de volume: cobre só o cabeçalho da página atual.
static int header_height23(void) {
    return page==CLIMATE23?48:status_bar_page23(page)?42:62;
}
// Lista "Seleção" das telas de veículo (b8 dpSelect).
static const int vehicle_targets23[]={SPORT23,OFFROAD23,TRIP_START23,ECO23,VEHICLE23};
static int vehicle_family23(int p) {
    return p==VEHICLE23 || p==TIREPRESS23 || p==VEHDIAG23 || p==SPORT23 || p==LAPTIMER23 ||
           p==OFFROAD23 || p==ECO23 || (p>=TRIP_START23 && p<=TRIP_LONG23);
}
// Mesma moldura para Seleção, Fonte e Faixa: linhas de 70 px sobre a barra.
enum { PANEL_X23=16, PANEL_W23=310, PANEL_END23=394 };
static int panel_rows23(void) {
    return vehicle_menu23==SOURCE_PANEL23?source_count23():vehicle_menu23==BAND_PANEL23?2:5;
}
static int panel_height23(void) {
    int n=panel_rows23();
    return n>=5?349:n*70;
}
static int side_panel_tap23(int x,int y) {
    int kind=vehicle_menu23,n=panel_rows23(),top=PANEL_END23-panel_height23();
    int row=((y-top+1)*n-1)/(PANEL_END23-top-1);
    vehicle_menu23=NO_PANEL23;
    if(x<PANEL_X23 || x>=PANEL_X23+PANEL_W23 || y<top || y>=FOOTER_TOP23)return page;
    if(kind==SOURCE_PANEL23)return choose_source23(row,page);
    if(kind==BAND_PANEL23){
        ask23(UI23_DO_SOURCE,row?UI23_SRC_AM:UI23_SRC_FM,0);
        return TUNER23;
    }
    return vehicle_targets23[row];
}
static void dim_page23(void) {
    uint8_t *p=pixels[0][0];
    for(int i=0;i<FOOTER_TOP23*2400;i++)p[i]=p[i]*178>>8;
}
static void draw_panel23(void) {
    static const char *const bands[]={"FM","AM"};
    const uint8_t *icons[]={OEM_SD_LIST,OEM_USB_LIST,OEM_BT_LIST,OEM_AUX_LIST,OEM_USB_LIST,OEM_SD_LIST};
    const struct ui23_state *s=state23();
    int now_at=page==SPORT23 || page==LAPTIMER23?0:page==OFFROAD23?1:
               page>=TRIP_START23 && page<=TRIP_LONG23?2:page==ECO23?3:4;
    int n=panel_rows23(),h=panel_height23(),top=PANEL_END23-h;
    box(PANEL_X23,top,PANEL_W23,h,0x050608);
    for(int i=0;i<n;i++) {
        int y=top+i*(h-1)/n,next=top+(i+1)*(h-1)/n,mid=(y+next)/2-29;
        int on=i==now_at;
        const char *name=vehicle_menu23==VEHICLE_PANEL23?dpVehicleNames[i]:"";
        unsigned color=0xffffff;
        if(vehicle_menu23==SOURCE_PANEL23){
            int id=source_rows23[i];
            on=s->source==id;
            name=source_name23(id);
            if(!(s->devices>>id&1))color=0x707070;
        }else if(vehicle_menu23==BAND_PANEL23){
            on=s->source==(i?UI23_SRC_AM:UI23_SRC_FM);
            name=bands[i];
        }
        if(on)grad(17,y+1,308,next-y-1,0x303a48,0x0a101a);
        if(vehicle_menu23==SOURCE_PANEL23){
            mediaIcon(icons[i],30,mid+10,39,39,color);
            text22(84,mid,230,name,color);
        }else text22(30,mid,284,name,color);
        box(17,y,308,1,0x97999e);
    }
    bBorder(PANEL_X23,top,PANEL_W23,h,0xc3c4c7);
}
static void draw_panel_tip23(void) {     // aponta para a tecla que abriu o painel
    for(int i=0;i<10;i++){box(57+i,393+i,21-2*i,1,0x08090a);px(57+i,393+i,0xbdbec0);px(77-i,393+i,0xbdbec0);}
}
// Páginas do 10-estado/09-veiculo: Seleção 0–137, Rádio 138–271, Ajustes 600+.
static int vehicle_footer_tap23(int x) {
    int trip=page>=TRIP_START23 && page<=TRIP_LONG23;
    if(x<138){vehicle_menu23=VEHICLE_PANEL23;return page;}   // lista Sport, Offroad, Dados de condução...
    if(x<272)return TUNER23;
    if(x<600)return page;
    return trip?TRIPRESET23:page==SPORT23 || page==LAPTIMER23?MOREOPT23:SETTINGS23;
}
static int map_tap23(int x,int y) {
    // Sem GPS nem serviço de trânsito: só a coluna Mídia tem destino.
    if(y>=393 && x>=462 && x<574)return PLAYBACK23;
    notify23("Navegação indisponível nesta central");
    return page;
}
static int route_private23(int x,int y,uint64_t now) {
    if(start_until23){start_until23=0;return page;}               // tela de inicialização: um toque fecha
    if(vehicle_menu23)return side_panel_tap23(x,y);
    if(page==AUDIO23 && header_back_tap23(x,y))return primary_menu?RETURN_OEM23:SOUND_CFG23;
    // Páginas com título b8: o ↩ fica no canto superior direito. O título,
    // à esquerda, volta ao menu (x<180) ou à HOME, como nas demais.
    switch(page){
    case SETTINGS23:case SOUND_CFG23:case VOLSET23:case VOLLEVEL23:case EQ23:case BALANCE23:
    case ERASE23:case BAND23:case MANUAL_TUNE23:case FM_LIST23:case SCAN23:case BTSET23:case PHONESET23:
    case PHOTOLIST23:case PHOTOSRC23:case PHOTOSET23:case COLORS23:case PERSONALIZE_HOME23:case ONLINE23:
    case TRIPRESET23:
        if(y<42 && x<(page==BALANCE23?482:705))return panel_tap23(page,x,y); // 482: botão Centralizar
    }
    switch(page){
    case SETTINGS23:return settings_tap23(x,y);
    case DATETIME23:return datetime_tap23(x,y);
    case LANGUAGE23:return language_tap23(x,y);
    case KBLANG23:return kblang_tap23(x,y);
    case UNITS23:return units_tap23(x,y);
    case SYSINFO23:case CREDITS23:return header_back_tap23(x,y)?SETTINGS23:page;
    case RESET23:return reset_tap23(x,y);
    case MOREOPT23:return moreopt_tap23(x,y);
    case START23:return start_tap23(x,y);
    case NAME23:return name_tap23(x,y);
    case INDIVIDUAL23:return individual_tap23(x,y);
    case MODE23:return mode_tap23(x,y);
    case APPCONN23:case CONNECT23:
        if(y>=393){notify23(x<140?"Conecte o dispositivo por USB":"Indisponível nesta central");return page;}
        return appconn_tap23(x,y);
    case PROJECTION23:return projection_tap23(x,y);
    case CARPLAY23:case ANDROIDAUTO23:case MIRRORLINK23:
        if(page==CARPLAY23 && y>=120 && y<340 && carplay_offered23())return open_carplay23(CARPLAY23);
        return header_back_tap23(x,y)?APPCONN23:slot22(y)==5?SYSINFO23:page;
    case FMSET23:return fmset_tap23(x,y);
    case ERASE23:return erase_tap23(x,y);
    case BAND23:return header_back_tap23(x,y)?TUNER23:band_tap23(x,y);
    case MANUAL_TUNE23:return manualtune_tap23(x,y,now);
    case FM_LIST23:return fmlist_tap23(x,y);
    case MEDIASET23:return mediaset_tap23(x,y);
    case SPOTIFY23:return spotify_tap23(x,y);
    case MIRROR23:return mirror_tap23(x,y);
    case SOURCES23:return sources_tap23(x,y);
    case SCAN23:return scan_tap23(x,y);
    case BTSET23:return btset_tap23(x,y);
    case PHONESET23:return phoneset_tap23(x,y);
    case DIAL23:return dial_tap23(x,y);
    case TRIPRESET23:return tripreset_tap23(x,y);
    case PHOTOLIST23:return photolist_tap23(x,y,now);
    case PHOTOSRC23:return photosrc_tap23(x,y);
    case PHOTOSET23:return photoset_tap23(x,y);
    case SOUND_CFG23:return soundcfg_tap23(x,y);
    case VOLSET23:return volset_tap23(x,y);
    case VOLLEVEL23:return vollevel_tap23(x,y);
    case EQ23:return eq_tap23(x,y);
    case BALANCE23:return balance_tap23(x,y,now);
    case CLIMATE23:return climate_tap23(x,y);
    case COLORS23:
        if(y>=42 || x>=705)return colors_tap23(x,y);
        break;
    case PERSONALIZE_HOME23:
        if(y>=42 || x>=716)return personalize_home_tap23(x,y);
        break;
    case ONLINE23:                                               // Car-Net: serviços e WLAN não existem aqui
        if(header_back_tap23(x,y))return MENU23;
        if(y<62)break;
        if(slot22(y)==2)return APPCONN23;
        if(slot22(y)>=0 && slot22(y)<2)unavailable23();
        return ONLINE23;
    }
    // Só páginas com barra de status (Veículo · hora · °C) usam o canto superior
    // direito como saída para a OEM; nas de título b8 ali fica o ↩ da página.
    if(y<42)return panel_tap23(page,x,y);
    switch(page){
    case HOME23:return home_tap23(x,y);
    case LAPTIMER23:
        if(y<393)return laptimer_tap23(x,y,now);
        break;
    case PAGESEDIT23:return pagesedit_tap23(x,y);
    case MYPAGE23:return mypage_tap23(x,y);
    case PHOTOS23:return photos_tap23(x,y,now);
    case TUNER23:return radio_tap23(x,y);
    case PLAYBACK23:return playback_tap23(x,y,now);
    case PHONE23:return phone_tap23(x,y);
    case NAV23:case TRAFFIC23:return map_tap23(x,y);
    case TV23:
        if(x>=716 && y<100)return MORE23;                        // ↩ sob a barra de status
        return streaming_tap23(x,y);
    }
    if(page==AUDIO23 && y>=400 && !primary_menu)return x<400?SOUND_CFG23:handoff23(UI23_SOUND);
    if(page==AUDIO23)return volume_tap23(x,y);
    int trip=page>=TRIP_START23 && page<=TRIP_LONG23;
    if(vehicle_family23(page) &&
       y>=393)
        return vehicle_footer_tap23(x);
    if(page==VEHDIAG23){                                         // voltar ‹ + seleção de linha
        if(x<74 && y>=50 && y<98)return VEHICLE23;
        if(x<260 && y>=107 && y<389){ diag_sel23=(y-107)/47; if(diag_sel23>5)diag_sel23=5; }
        return VEHDIAG23;
    }
    if(page==VEHICLE23 && x<330 && y>=106 && y<393)return VEHDIAG23; // chip de registros -> Manutenção
    if((page==VEHICLE23 || page==TIREPRESS23) && y<105 && (x<96 || x>=704))   // setas ‹ › Estado ⇄ Pressão
        return page==VEHICLE23?TIREPRESS23:VEHICLE23;
    if(page==SPORT23 && y>=42 && y<105 && (x<96 || x>=704))return LAPTIMER23;  // ‹ › Sport e cronômetro
    if(page==SPORT23 && y>=61 && y<393) {        // toque nativo b8 (Dashboard.h bpage 3)
        int n=x/267;
        if(n>2)n=2;
        if(y>=106 && y<350 && dialset[n]!=5)facePQ[n]=(facePQ[n]+1)%3; // estilo do mostrador
        else dialset[n]=(dialset[n]+(y<106?9:1))%10;                   // ▲▼ troca o instrumento
        save_choices23();
        return SPORT23;
    }
    if(page==OFFROAD23 && y>=100 && y<393) {      // setas trocam o instrumento (b8 bpage U_OFFROAD)
        int i=x<286?0:x<515?1:2;
        offroad[i]=(offroad[i]+(y>355?4:1))%5;
        return OFFROAD23;
    }
    if(page==ECO23 && y>=42 && y<105 && (x<100 || x>=700))return x<100?TRIP_START23:VEHICLE23;
    if(trip && y<105 && (x<96 || x>=704))
        return TRIP_START23+(page-TRIP_START23+(x<96?-1:1)+3)%3;
    if((page==MENU23 || page==MORE23) && x>=55 && x<745 && (x-55)%180<150 &&
        y>=51 && y<395 && (y-51)%194<150) {
        int tile=(page==MORE23?8:0)+(y-51)/194*4+(x-55)/180;
        switch(tile) {
        case 0:return primary_menu || now<reports.radio_until?TUNER23:handoff23(UI23_RADIO);
        case 1:return primary_menu || now<reports.media_until?PLAYBACK23:handoff23(UI23_MEDIA);
        case 2:return primary_menu?ONLINE23:handoff23(UI23_ONLINE);
        case 3:return primary_menu?CONNECT23:handoff23(UI23_CONNECT);
        case 4:return primary_menu?PHONE23:handoff23(UI23_PHONE);
        case 5:return VEHICLE23;
        case 6:return primary_menu?NAV23:handoff23(UI23_NAV);
        case 7:return primary_menu?TRAFFIC23:handoff23(UI23_TRAFFIC);
        case 8:return primary_menu?TV23:handoff23(UI23_TV);
        case 9:return PHOTOS23;
        case 10:return SETTINGS23;
        case 11:return MODE23;
        case 12:return SOUND_CFG23;   // "Som" abre a lista Configurações de som (ref 51)
        case 13:return CLIMATE23;
        }
    }
    return panel_tap23(page,x,y);
}
#endif