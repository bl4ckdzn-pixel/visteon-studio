#ifndef JETTA_PAGES_LIVE23_H
#define JETTA_PAGES_LIVE23_H
// Pages that show host state and send orders (command23.h). A value without
// a reading is "--". A tap without a service explains itself on screen.
static int list_first23;                     // primeira linha à vista
static int list_shift23;                     // pixels já rolados além dela
static int list_count23,list_visible23=6;    // da lista desenhada por último

// The b8 animations read "last". Lend them the host clock for one call only.
static double clock_push23(uint64_t now) {
    double kept=last;
    last=now/1000.;
    return kept;
}
static void clock_page23(int p,uint64_t now) {
    double kept=clock_push23(now);
    refpage23(p);
    last=kept;
}

// ---- lists ----
struct row23 { const char *title; int kind; const char *value; int on,enabled; };
static void rail23(int count) {
    if(count<=6)return;
    box(765,69,3,400,0x393939);
    box(764,69+400*(list_first23*68+list_shift23)/(68*count),5,400*6/count,dpAccent());
}
// Linhas entre os dois limites, com uma a mais quando a lista está no meio de
// uma linha. O que passa por baixo do título e do pé da página é devolvido.
static uint8_t list_head23[69][800][3],list_foot23[480][800][3];
static int list_open23(int count,int visible) {
    int last=(count>visible?count-visible:0)*68;
    if(list_first23*68+list_shift23>last){list_first23=last/68;list_shift23=0;}
    list_count23=count;
    list_visible23=visible;
    rowShift22=list_shift23;
    if(list_shift23){
        memcpy(list_head23,pixels,sizeof list_head23);
        if(visible<6)memcpy(list_foot23,pixels[69+68*visible],(411-68*visible)*2400);
    }
    int rows=visible+(list_shift23>0);
    return rows<count-list_first23?rows:count-list_first23;
}
static void list_close23(void) {
    if(list_shift23){
        memcpy(pixels,list_head23,sizeof list_head23);
        if(list_visible23<6)memcpy(pixels[69+68*list_visible23],list_foot23,(411-68*list_visible23)*2400);
    }
    rowShift22=0;
}
static void rows23(const char *title,const struct row23 *rows,int count) {
    dpBase();
    dpTitle(title);
    for(int i=0,n=list_open23(count,6);i<n;i++){
        const struct row23 *r=rows+i+list_first23;
        row22(i,r->title,r->kind,r->value,r->on,r->enabled);
    }
    list_close23();
    rail23(count);
}
enum { NO_ROW23=-1 };
static void list_page23(int first);          // leva a lista até a linha, com animação
static int row_tap23(int x,int y,int count) {
    if(count>6 && x>=750 && y>=69){
        int end=count-6;
        int first=list_first23+(y<269?-6:6);
        list_page23(first<0?0:first>end?end:first);
        return NO_ROW23;
    }
    int r=slot22(y);
    if(r<0 || r>5 || x<26 || x>=776 || r+list_first23>=count)return NO_ROW23;
    return r+list_first23;
}
// Keep the end of a long text out of the neighbouring artwork.
static const char *fit23(char *out,size_t size,const char *text,int font,int width) {
    snprintf(out,size,"%s",text);
    size_t n=strlen(out);
    while(n && measure(out,font)>width){
        do n--; while(n && ((unsigned char)out[n]&0xc0)==0x80);
        while(n && out[n-1]==' ')n--;
        if(n+4>size)continue;
        strcpy(out+n,"...");
        if(measure(out,font)<=width)break;
        out[n]=0;
    }
    return out;
}
static void unavailable23(void) {notify23("Indisponível nesta central");}

// Painéis laterais que sobem da barra inferior, no desenho da lista "Seleção".
enum side_panel23 { NO_PANEL23, VEHICLE_PANEL23, SOURCE_PANEL23, BAND_PANEL23 };

// ---- rádio ----
static int bank23,bank_seen23=-1,saving23;
static int live_radio23(uint64_t now,char *text,size_t size,const char **detail) {
    const struct radio23 *r=&reports.radio;
    if(now>=reports.radio_until || reports.hmi_suspended || in_standby(&reports,now)){
        snprintf(text,size,"--,- MHz");
        if(detail)*detail="FM";
        return 0;
    }
    tuning_text23(text,size,r);
    if(detail)*detail=*r->station?r->station:(r->fm?"FM":"AM");
    return 1;
}
static void show_radio23(uint64_t now) {
    // Desenho de 02-radio/01-fm (dpRadio). Única diferença pedida: o número da
    // memória fica na posição anterior, um pouco abaixo da ref.
    const struct ui23_state *state=state23();
    dpBase();
    char s[40]; const char *detail;
    int live=live_radio23(now,s,sizeof s,&detail);
    vc(400,52,s,2,0xffffff);
    for(int i=0;i<2;i++){int x=i?752:48;bBorder(x-26,48,52,49,0xc1c1c1);bArrow(x,72,i?1:-1);}
    vc(400,103,saving23?"Selecione uma memória":state->scanning==1?"Scan":detail,0,0xd2d2d3);
    for(int i=0;i<6;i++){
        int n=bank23*6+i;
        if(n>=UI23_PRESETS)break;            // a central guarda 15 por faixa
        unsigned khz=state->presets_known==1?state->presets[n]:0;
        int selected=live && khz && khz==reports.radio.khz;
        int cx=87+i*126, w=selected?124:118, x=cx-w/2, y=selected?157:162;
        dpSpriteAt(dpArtStationTile,x-10,y-10,w+20,selected?147:139,0);
        snprintf(s,sizeof s,"%d",n+1); dpRight(x+w-9,y+11,s,0,0xf5f5f6);   // posição mantida
        box(x,245,w,selected?2:1,dpAccent());
        shineColor(x,246,w,selected?214:105,dpAccent());
        if(khz>=10000)snprintf(s,sizeof s,khz%100?"%u,%02u":"%u,%u",khz/1000,khz%100?khz%1000/10:khz%1000/100);
        else if(khz)snprintf(s,sizeof s,"%u",khz);
        else snprintf(s,sizeof s,"%s",state->presets_known==1?"Livre":"--");
        vc(cx,251,s,0,khz?0xffffff:0xa8abae);
    }
    for(int i=0;i<3;i++)dpDot(379+i*21,355,5,i==bank23?0xffffff:0x55565a);
    footer_begin23();
    const char *caps[]={"Faixa","Emissoras","Manual",saving23?"Cancelar":"Memorizar"};
    B8Sprite icons[]={dpArtFM,dpArtList,dpArtManual,ui_save};
    setupIcon22();
    for(int i=0;i<4;i++){
        int x=65+130*i;
        vc(x,402,caps[i],0,0xffffff);
        if(i==3)smallIcon(icons[i],x,452,35,0,0xffffff);
        else sprite(icons[i],x-29,432,0xffffff);
        box(x+64,404,1,65,0x484848);
    }
    box(0,393,800,1,dpAccent());
    dpLight();
    footer_fold23(1);
}
static int handoff23(enum ui23_destination destination);
// Segurar uma memória grava nela a estação atual, como no rádio original.
static int radio_hold23(int x,int y) {
    int n=bank23*6+(x-24)/126;
    if(y<150 || y>=335 || x<24 || x>=780 || n>=UI23_PRESETS)return 0;
    if(!ask_if23(state23()->presets_known==1,UI23_DO_PRESET_SAVE,n,0))return 1;
    saving23=0;
    notify23("Estação memorizada");
    return 1;
}
static int radio_tap23(int x,int y) {
    const struct ui23_state *state=state23();
    if(y<105 && (x<96 || x>=704)){
        ask23(UI23_DO_SEEK,x<96?-1:1,0);
        return TUNER23;
    }
    if(y>=150 && y<335 && x>=24 && x<780){
        int i=(x-24)/126,n=bank23*6+i;
        if(n>=UI23_PRESETS)return TUNER23;
        if(saving23){
            if(ask_if23(state->presets_known==1,UI23_DO_PRESET_SAVE,n,0))saving23=0;
        }else if(state->presets_known==1 && !state->presets[n])notify23("Memória livre");
        else ask_if23(state->presets_known==1,UI23_DO_PRESET,n,0);
        return TUNER23;
    }
    if(y>=335 && y<393 && x>=330 && x<470){          // pontos: 1–6, 7–12, 13–15
        bank23=x<390?0:x<411?1:2;
        return TUNER23;
    }
    if(y>=393){                        // rodapé (colunas do dpRadio)
        if(x<130){vehicle_menu23=BAND_PANEL23;return TUNER23;}   // Faixa: FM ou AM
        if(x<260){ ask23(UI23_DO_STATIONS,0,0); return FM_LIST23; }
        if(x<390)return MANUAL_TUNE23; // Manual
        if(x<520){ saving23=!saving23; return TUNER23; }
        if(x>=665)return FMSET23;      // Ajustes -> Configurações de FM
        return primary_menu?PLAYBACK23:handoff23(UI23_RADIO); // vão livre: Mídia (menu próprio) ou rádio original
    }
    return TUNER23;
}
static void render_band23(void) {
    int source=state23()->source;
    const struct row23 rows[]={{"FM",CHECK22,NULL,source==UI23_SRC_FM,1},{"AM",CHECK22,NULL,source==UI23_SRC_AM,1}};
    rows23("Faixa de frequência",rows,2);
}
static int band_tap23(int x,int y) {
    int r=row_tap23(x,y,2);
    if(r<0)return BAND23;
    ask23(UI23_DO_SOURCE,r?UI23_SRC_AM:UI23_SRC_FM,0);
    return TUNER23;
}
// Sintonia manual (02-radio/08-sintonia, DP_MANUAL): cursor só com sintonia FM lida.
static void render_manualtune23(uint64_t now) {
    dpBase();
    dpTitle("Sintonia manual");
    char s[40];
    int live=live_radio23(now,s,sizeof s,NULL);
    vc(400,131,s,3,0xffffff);
    for(int i=0;i<=205;i++){ int x=91+i*3; box(x,297-(i%10?13:27),1,i%10?13:27,0xbebfc0); }
    unsigned khz=reports.radio.khz;
    if(live && reports.radio.fm && khz>=87500 && khz<=108000)
        box(91+((int)khz/100-875)*3,247,2,56,0xe71928);
    bArrow(49,279,-1); bArrow(751,279,1);
    vt(84,311,"87,5",0,0xffffff); vt(675,311,"108",0,0xffffff);
}
static int manualtune_tap23(int x,int y,uint64_t now) {
    if(header_back_tap23(x,y))return TUNER23;
    if(y>=225 && y<345){
        if(x<84 || x>=716)ask23(UI23_DO_STEP,x<84?-1:1,0);
        else if(now<reports.radio_until && reports.radio.fm){
            int tenth=875+(x-91+1)/3;
            ask23(UI23_DO_TUNE,(tenth<875?875:tenth>1080?1080:tenth)*10,0);
        }else notify23("Escala somente em FM");
    }
    return MANUAL_TUNE23;
}
// Emissoras (02-radio/06-emissoras-1): lista da central. Sem ela, só a sintonia.
static void render_fmlist23(uint64_t now) {
    const struct ui23_state *state=state23();
    char s[40];
    int live=live_radio23(now,s,sizeof s,NULL);
    dpBase();
    dpTitle("Emissoras FM");
    if(state->station_count<=0){
        if(live && reports.radio.fm)check22(0,s,1);
        else row22(0,"Lista de emissoras indisponível",PLAIN22,NULL,0,0);
        return;
    }
    for(int i=0,rows=list_open23(state->station_count,6);i<rows;i++){
        unsigned khz=state->stations[i+list_first23].khz;
        const char *name=state->stations[i+list_first23].name;
        char text[48];
        snprintf(s,sizeof s,khz%100?"%u,%02u MHz":"%u,%u MHz",khz/1000,khz%100?khz%1000/10:khz%1000/100);
        snprintf(text,sizeof text,*name?"%s   %s":"%s",s,name);
        check22(i,text,live && khz==reports.radio.khz);
    }
    list_close23();
    rail23(state->station_count);
}
static int fmlist_tap23(int x,int y) {
    if(header_back_tap23(x,y))return TUNER23;
    int r=row_tap23(x,y,state23()->station_count);
    if(r>=0)ask23(UI23_DO_STATION,r,0);
    return FM_LIST23;
}
static void render_fmset23(void) {
    const struct ui23_state *s=state23();
    const struct row23 rows[]={
        {"Som",PLAIN22,NULL,0,1},
        {"Scan",PLAIN22,NULL,0,1},
        {"Teclas de seta",DROP22,s->seek_mode==1?"Memórias":s->seek_mode==2?"Emissoras":"--",0,1},
        {"Apagar memórias",PLAIN22,NULL,0,1},
        {"Logotipos das emissoras",PLAIN22,NULL,0,0},
        {"Configurações avançadas",PLAIN22,NULL,0,0}};
    rows23("Configurações de FM",rows,6);
}
static int fmset_tap23(int x,int y) {
    if(header_back_tap23(x,y))return TUNER23;
    const struct ui23_state *s=state23();
    switch(row_tap23(x,y,6)){
    case 0:return SOUND_CFG23;
    case 1:ask23(UI23_DO_SCAN,s->scanning!=1,0);return TUNER23;
    case 2:ask_if23(s->seek_mode>0,UI23_DO_SEEK_MODE,s->seek_mode==1?2:1,0);break;
    case 3:return ERASE23;
    case 4:case 5:unavailable23();
    }
    return FMSET23;
}
static void render_erase23(void) {
    const struct row23 rows[]={{"Cancelar",PLAIN22,NULL,0,1},{"Apagar todas as memórias de FM",PLAIN22,NULL,0,1}};
    rows23("Apagar memórias de FM?",rows,2);
}
static int erase_tap23(int x,int y) {
    if(header_back_tap23(x,y))return FMSET23;
    int r=row_tap23(x,y,2);
    if(r==1)ask23(UI23_DO_PRESET_CLEAR,0,0);
    return r<0?ERASE23:FMSET23;
}

// ---- mídia ----
static const char *source_name23(int source) {
    static const char *const names[]={"","FM","AM","CD","USB","Cartão SD","iPod","Áudio Bluetooth","AUX"};
    return source>0 && source<=UI23_SRC_AUX?names[source]:"";
}
static int media_running23(uint64_t now) {
    const struct ui23_state *s=state23();
    return (now<reports.media_until && reports.media.device<4) ||
           (s->source==UI23_SRC_BT && s->playing>=0);
}
static void show_playback23(uint64_t now) {
    const struct media23 *m=&reports.media;
    const struct ui23_state *s=state23();
    static char title[100],detail[110];
    int bluetooth=s->source==UI23_SRC_BT;
    transport=(struct transport22){0};
    mediaSource=bluetooth?2:s->source==UI23_SRC_AUX?1:0;
    mediaLoaded22=0;mediaName22=mediaTitle22=mediaMessage22=NULL;
    playMode=0;
    if(media_running23(now)){
        const char *name=bluetooth?"Bluetooth":media_sources23[m->device];
        int elapsed=bluetooth?s->elapsed:(int)m->elapsed,total=bluetooth?s->total:(int)m->total;
        mediaLoaded22=1;
        transport.playing=bluetooth?s->playing==1:m->playing;
        transport.position=elapsed>0?elapsed*1000:0;
        transport.duration=total>0?total*1000:0;
        if(transport.duration && transport.position>transport.duration)transport.position=transport.duration;
        fit23(title,sizeof title,*s->title?s->title:"Faixa --",1,440);
        char line[110];
        snprintf(line,sizeof line,*s->artist?"%s   %s":"%s",name,s->artist);
        mediaTitle22=title;
        mediaName22=fit23(detail,sizeof detail,line,0,440);
        playMode=s->repeat==1?1:s->shuffle==1?2:0;
    }else if(s->source==UI23_SRC_AUX)mediaMessage22="Entrada AUX em uso.";
    else if(bluetooth && *s->phone)mediaMessage22="Nenhuma faixa em reprodução.";
    refpage23(U_MEDIA);
    transport=(struct transport22){0};
    mediaLoaded22=0;mediaName22=mediaTitle22=mediaMessage22=NULL;
}
static int playback_tap23(int x,int y,uint64_t now) {
    const struct ui23_state *s=state23();
    int running=media_running23(now),bluetooth=s->source==UI23_SRC_BT;
    if(y>=393){
        if(x<131){vehicle_menu23=SOURCE_PANEL23;return PLAYBACK23;}   // Fonte: painel lateral
        if(x<252)return SOURCES23;                     // Seleção
        if(x>=665)return MEDIASET23;                   // Ajustes
        if(x>=615)return PLAYBACK23;
        if(car_live23() && !running){notify23("Nenhuma mídia em reprodução");return PLAYBACK23;}
        if(x<373)ask23(UI23_DO_PREVIOUS,0,0);
        else if(x<494)ask23(((bluetooth?s->playing==1:reports.media.playing) && running)?UI23_DO_PAUSE:UI23_DO_PLAY,0,0);
        else ask23(UI23_DO_NEXT,0,0);
        return PLAYBACK23;
    }
    if(running){
        if(y>=270 && y<330 && x>=30 && x<175)ask23(x<101?UI23_DO_REPEAT:UI23_DO_SHUFFLE,0,0);
        else if(y>=332 && y<385 && x>=128 && x<670 && !bluetooth && reports.media.total)
            ask23(UI23_DO_POSITION,(int)((x-128)*reports.media.total/542),0);
    }else if(y>=280 && y<340 && x>=30 && x<358 && s->source!=UI23_SRC_AUX){
        if(bluetooth){ask23(UI23_DO_BT_SEARCH,0,0);return SCAN23;}
        return SOURCES23;                              // Abrir áudio
    }
    return PLAYBACK23;
}
static const int source_rows23[]={UI23_SRC_SD,UI23_SRC_USB,UI23_SRC_BT,UI23_SRC_AUX,UI23_SRC_IPOD,UI23_SRC_CD};
static int source_count23(void) {      // SD, USB, Bluetooth e AUX da ref, mais as presentes
    unsigned have=state23()->devices;
    return have&(1u<<UI23_SRC_CD)?6:have&(1u<<UI23_SRC_IPOD)?5:4;
}
static void render_sources23(void) {
    const struct ui23_state *s=state23();
    const uint8_t *icons[]={OEM_SD_LIST,OEM_USB_LIST,OEM_BT_LIST,OEM_AUX_LIST,OEM_USB_LIST,OEM_SD_LIST};
    dpBase();
    dpTitle("Fontes");
    for(int i=0;i<source_count23();i++){
        int id=source_rows23[i],y=65+68*i,ready=(s->devices>>id)&1;
        unsigned color=ready?0xffffff:0x707070;
        mediaIcon(icons[i],38,y+14,39,39,color);
        vt(92,y+11,source_name23(id),2,color);
        if(s->source==id)box(24,y+4,4,58,dpAccent());
        box(24,y+67,752,1,0x747474);
    }
}
static int choose_source23(int i,int stay) {
    const struct ui23_state *s=state23();
    int id=source_rows23[i];
    if(car_live23() && !((s->devices>>id)&1)){
        if(id==UI23_SRC_BT)return BTSET23;
        notify23("Fonte não conectada");
        return stay;
    }
    return ask23(UI23_DO_SOURCE,id,0)?PLAYBACK23:stay;
}
static int sources_tap23(int x,int y) {
    if(header_back_tap23(x,y))return PLAYBACK23;
    int i=y<65?-1:(y-65)/68;
    if(i<0 || i>=source_count23())return SOURCES23;
    return choose_source23(i,SOURCES23);
}
static int removable23(void) {
    unsigned have=state23()->devices;
    return have&(1u<<UI23_SRC_USB)?UI23_SRC_USB:have&(1u<<UI23_SRC_SD)?UI23_SRC_SD:
           have&(1u<<UI23_SRC_IPOD)?UI23_SRC_IPOD:0;
}
static void render_mediaset23(void) {
    const struct ui23_state *s=state23();
    const struct row23 rows[]={
        {"Som",PLAIN22,NULL,0,1},
        {"Gerenciar Jukebox",PLAIN22,NULL,0,0},
        {"Mix/Repetir incluindo subpastas",CHECK22,NULL,s->folders==1,s->folders>=0},
        {"Bluetooth",PLAIN22,NULL,0,1},
        {"WLAN",PLAIN22,NULL,0,0},
        {"Configurações de vídeo (DVD)",PLAIN22,NULL,0,0},
        {"Remover com segurança",DROP22,removable23()?source_name23(removable23()):"Selecionar",0,removable23()!=0},
        {"Qualidade de gravação do CD",PLAIN22,NULL,0,0}};
    rows23("Configurações de mídia",rows,8);
}
static int mediaset_tap23(int x,int y) {
    if(header_back_tap23(x,y))return PLAYBACK23;
    const struct ui23_state *s=state23();
    switch(row_tap23(x,y,8)){
    case NO_ROW23:break;
    case 0:return SOUND_CFG23;
    case 2:ask_if23(s->folders>=0,UI23_DO_FOLDERS,s->folders!=1,0);break;
    case 3:return BTSET23;
    case 6:ask_if23(removable23(),UI23_DO_EJECT,removable23(),0);break;
    default:unavailable23();
    }
    return MEDIASET23;
}

// ---- telefone e Bluetooth ----
static char dial23[24];
static void button23(int x,int y,int w,const char *text,unsigned color) {
    box(x,y,w,44,0);
    bBorder(x,y,w,44,0xd5d5d7);
    vc(x+w/2,y+4,text,1,color);
}
// O nome só aparece quando o serviço de Bluetooth informa o viva-voz conectado.
static void show_phone23(void) {
    const struct ui23_state *s=state23();
    btEnabled=s->bt_power!=0;
    refpage23(U_PHONE);
    if(!*s->phone && s->call<=0)return;
    char text[60];
    box(26,57,411,48,0);
    bBorder(27,58,409,46,0xd5d5d7);
    vt(42,62,fit23(text,sizeof text,*s->phone?s->phone:"Telefone",1,376),1,0xffffff);
    box(26,115,420,40,0);
    vt(28,124,s->call==1?"Chamada recebida":s->call==2?"Em chamada":"Telefone conectado.",1,0xe4e4e4);
    if(s->call>0 && *s->caller)vt(28,170,fit23(text,sizeof text,s->caller,2,470),2,0xffffff);
    if(s->call>0){
        box(26,311,411,46,0);
        if(s->call==1)button23(27,312,196,"Atender",0x33c759);
        button23(s->call==1?240:27,312,196,"Encerrar",0xff5a50);
    }else{
        box(26,311,411,46,0);
        button23(27,312,196,"Discar",0xffffff);
        button23(240,312,196,"Aparelhos",0xffffff);
    }
}
static int phone_tap23(int x,int y) {
    const struct ui23_state *s=state23();
    if(y>=393)return x>=665?PHONESET23:PHONE23;
    if(y<305 || y>=362 || x<27 || x>=440)return PHONE23;
    if(s->call>0){
        ask23(s->call==1 && x<232?UI23_DO_ANSWER:UI23_DO_HANG_UP,0,0);
        return PHONE23;
    }
    if(*s->phone)return x<232?DIAL23:SCAN23;
    if(s->bt_power==0){ask23(UI23_DO_BT_POWER,1,0);return PHONE23;}
    return ask23(UI23_DO_BT_SEARCH,0,0)?SCAN23:PHONE23;
}
static void render_dial23(void) {
    static const char *const keys[]={"1","2","3","4","5","6","7","8","9","*","0","#"};
    dpBase();
    dpTitle("Discar");
    bBorder(24,76,752,52,0xc2c3c5);
    vt(40,84,*dial23?dial23:"Digite o número",1,*dial23?0xffffff:0x85878a);
    for(int i=0;i<12;i++)dpKey(24+i%3*170,142+i/3*66,170,keys[i]);
    dpKey(560,142,216,"Apagar");
    dpKey(560,208,216,"+");
    dpKey(560,340,216,jLang?"Chamar":"Ligar");
}
static int dial_tap23(int x,int y) {
    size_t n=strlen(dial23);
    char key=0;
    if(header_back_tap23(x,y))return PHONE23;
    if(y<142 || y>=406)return DIAL23;
    if(x>=24 && x<534)key="123456789*0#"[(y-142)/66*3+(x-24)/170];
    else if(x>=560 && x<776){
        if(y<207){ if(n)dial23[n-1]=0; }
        else if(y<273){ if(!n)key='+'; }
        else if(y>=340){
            if(!n)notify23("Digite o número");
            else if(!*state23()->phone && car_live23())notify23("Nenhum telefone conectado");
            else if(order23(UI23_DO_DIAL,0,0,dial23)){dial23[0]=0;return PHONE23;}
        }
    }
    if(key && n+1<sizeof dial23){dial23[n]=key;dial23[n+1]=0;}
    return DIAL23;
}
static const struct ui23_name *device23(int i,int *found) {
    const struct ui23_state *s=state23();
    *found=i>=s->paired_count;
    if(!*found)return s->paired+i;
    i-=s->paired_count;
    return i<s->found_count?s->found+i:NULL;
}
static void render_scan23(void) {
    const struct ui23_state *s=state23();
    int count=s->paired_count+s->found_count,found;
    dpBase();
    dpTitle("Aparelhos Bluetooth");
    for(int i=0,rows=list_open23(count,5);i<rows;i++){
        const struct ui23_name *d=device23(i+list_first23,&found);
        row22(i,*d->text?d->text:"Aparelho sem nome",VALUE22,d->connected==1?"Conectado":found?"Encontrado":"Pareado",0,1);
    }
    list_close23();
    if(!count)vt(32,99,s->bt_searching==1?"Buscando aparelhos...":"Nenhum aparelho disponível.",1,0xeeeeee);
    dpGray(26,409,748);
    vc(400,421,s->bt_searching==1?"Buscando...":"Buscar aparelhos",1,0x151515);
}
static int scan_tap23(int x,int y) {
    const struct ui23_state *s=state23();
    if(header_back_tap23(x,y))return PHONE23;
    if(y>=405){
        if(s->bt_searching!=1)ask23(UI23_DO_BT_SEARCH,0,0);
        return SCAN23;
    }
    int r=row_tap23(x,y,s->paired_count+s->found_count),found;
    if(r<0)return SCAN23;
    const struct ui23_name *d=device23(r,&found);
    if(d->connected==1)notify23("Já conectado");
    else if(ask23(UI23_DO_BT_CONNECT,d->id,found))notify23("Conectando...");
    return SCAN23;
}
static void render_btset23(void) {
    const struct ui23_state *s=state23();
    int on=s->bt_power==1;
    dpBase();
    dpTitle("Configurações de Bluetooth");
    row22(0,"Bluetooth",CHECK22,NULL,on,s->bt_power>=0);
    row22(1,"Visibilidade",DROP22,s->bt_visible==1?"Visível":s->bt_visible==0?"Oculto":"--",0,on);
    row22(2,"Nome",VALUE22,*s->bt_name?s->bt_name:"--",0,on);
    for(int i=0;i<2;i++){
        dpGray(26+362*i,273,357);
        text22(44+362*i,273,326,i?"Buscar aparelhos":"Aparelhos pareados",on?0x191919:0x646464);
    }
    row22(4,"Áudio Bluetooth (A2DP/AVRCP)",CHECK22,NULL,(s->devices>>UI23_SRC_BT)&1,on);
}
static int btset_tap23(int x,int y) {
    const struct ui23_state *s=state23();
    if(header_back_tap23(x,y))return RETURN_OEM23;
    switch(row_tap23(x,y,5)){
    case 0:ask_if23(s->bt_power>=0,UI23_DO_BT_POWER,s->bt_power!=1,0);break;
    case 1:ask_if23(s->bt_power==1 && s->bt_visible>=0,UI23_DO_BT_VISIBLE,s->bt_visible!=1,0);break;
    case 3:
        if(s->bt_power!=1){ask_if23(0,UI23_DO_NONE,0,0);break;}
        if(x>=388)ask23(UI23_DO_BT_SEARCH,0,0);
        return SCAN23;
    case 2:case 4:unavailable23();
    }
    return BTSET23;
}
static void render_phoneset23(void) {
    static const struct row23 rows[]={
        {"Selecionar telefone",PLAIN22,NULL,0,1},{"Bluetooth",PLAIN22,NULL,0,1},
        {"Perfil de usuário",PLAIN22,NULL,0,0},{"Chamada em grupo",PLAIN22,NULL,0,0},
        {"Chamada em espera",PLAIN22,NULL,0,0},{"Não esquecer o telefone.",CHECK22,NULL,0,0}};
    rows23("Configurações do telefone",rows,6);
}
static int phoneset_tap23(int x,int y) {
    if(header_back_tap23(x,y))return PHONE23;
    int r=row_tap23(x,y,6);
    if(r==0)return SCAN23;
    if(r==1)return BTSET23;
    if(r>1)unavailable23();
    return PHONESET23;
}

// ---- som ----
static int eq_known23(void) {
    return audio_value23(0x0e)>=0 && audio_value23(0x0f)>=0 && audio_value23(0x10)>=0;
}
static void render_eq23(void) {
    if(eq_known23()){
        for(int i=0;i<3;i++)bands[i]=audio_value23(14+i)-9;
        refpage23(U_AUDIO);
        return;
    }
    // Mesma página (15-som/15) sem cursor nem número: não há leitura.
    bpage=U_AUDIO;
    dpTitle("Graves - Médios - Agudos");
    static const char *const name[]={"Graves","Médios","Agudos"};
    for(int i=0;i<3;i++){
        int cx=154+246*i;
        vc(cx,75,name[i],1,0xffffff);
        box(cx-3,126,6,214,0x545454);
        for(int k=-10;k<=10;k+=2)box(cx-32,233+k*10,k?14:24,1,0xaaaaaa);
        vc(cx,342,"--",1,0x999999);
        bButton(cx+48,123,49,50,"+",0);bButton(cx+48,292,49,50,"-",0);
    }
    dpGray(26,409,748);vc(400,422,"Restaurar padrão",1,0x151515);
    dpFinish();
}
static int eq_tap23(int x,int y) {
    if(header_back_tap23(x,y))return SOUND_CFG23;
    if(y>=408 && y<462){
        for(int i=0;i<3;i++)set_audio23(14+i,9,0,18);
        return EQ23;
    }
    if(y<110 || y>350 || x<31 || x>=769)return EQ23;
    int i=(x-31)/246,dx=x-(154+246*i),selector=14+i;
    if(dx<44)set_audio23(selector,9+(int)lround((233-y)/10.),0,18);
    else if(y<185 || y>275)set_audio23(selector,audio_value23(selector)+(y<185?1:-1),0,18);
    return EQ23;
}
static int balance_now23(uint64_t now,int *side,int *fade) {
    if(audio_value23(0x0b)>=0 && audio_value23(0x0c)>=0){
        *side=audio_value23(0x0b)-9;*fade=audio_value23(0x0c)-9;
        return 1;
    }
    if(!available(&reports,BAL_RIGHT,now) || !available(&reports,BAL_REAR,now))return 0;
    *side=(int)reports.field[BAL_RIGHT].value;*fade=(int)reports.field[BAL_REAR].value;
    return 1;
}
static void show_balance23(uint64_t now) {
    // Layout de 15-som/16-balanco-e-fader (dpBalance). O cursor só aparece com
    // a posição reportada pela central; sem leitura não há cursor nem valor.
    int side,rear;
    if(balance_now23(now,&side,&rear)){
        bands[3]=(int)lround(side*10/9.);
        bands[4]=(int)lround(rear*10/9.);
        refpage23(U_BALANCE);
        return;
    }
    dpBase();
    dpTitle("Balanço - Fader");
    bBorder(490,6,210,49,0xc2c3c5);
    vc(595,13,"Centralizar",1,0xffffff);
    grad(0,62,800,208,0x050507,0x212224);
    grad(0,270,800,210,0x212224,0x050507);
    dpBalanceCabin();
    for(int j=-10;j<=10;j+=2){
        int a=j?23:72;
        for(int y=80;y<=460;y++)alpha_px(DP_BAL_X+j*DP_BAL_DX,y,0xffffff,a);
        for(int x=100;x<=700;x++)alpha_px(x,DP_BAL_Y+j*DP_BAL_DY,0xffffff,a);
    }
    bArrow(48,DP_BAL_Y,-1);bArrow(752,DP_BAL_Y,1);
}
// Volume geral: o toque na régua pede o nível, e o cursor só anda quando a
// central informa o novo valor. "Restaurar padrão" é a restauração de fábrica do
// som inteiro (volumes, equalizador, balanço): pede um segundo toque em 5 s.
static uint64_t sound_armed23;
static int volume_tap23(int x,int y) {
    int armed=sound_armed23 && frame_now23>=sound_armed23 && frame_now23-sound_armed23<5000;
    sound_armed23=0;
    if(y>=228 && y<300 && x>=100 && x<700){
        int level=(int)lround((x-124)*30/552.);
        set_audio23(0,level,0,30);
    }else if(y>=100 && y<200 && x>=280 && x<520){                // o número liga e desliga o mudo
        int mute=audio_value23(4);
        if(ask_if23(mute>=0,UI23_DO_MUTE,mute!=1,0))notify23(mute==1?"Som ligado":"Mudo");
    }else if(y>=400){
        if(!armed){
            if(!car_live23())unavailable23();
            else{sound_armed23=frame_now23;notify23("Todo o som volta ao padrão. Toque de novo");}
        }else if(ask23(UI23_DO_SOUND_RESET,0,0))notify23("Som restaurado");
    }
    return AUDIO23;
}
static int balance_tap23(int x,int y,uint64_t now) {
    if(header_back_tap23(x,y))return SOUND_CFG23;
    int side=0,rear=0,known=balance_now23(now,&side,&rear);
    if(y<62){
        if(x<482 || x>=708)return BALANCE23;
        side=rear=0;
    }else if((x<96 || x>=704) && abs(y-DP_BAL_Y)<=36){
        if(!known){ask_if23(0,UI23_DO_NONE,0,0);return BALANCE23;}
        set_audio23(0x0b,side+9+(x<96?-1:1),0,18);              // a seta só muda o balanço
        return BALANCE23;
    }else{
        side=(int)lround((x-DP_BAL_X)*.9/DP_BAL_DX);
        rear=(int)lround((y-DP_BAL_Y)*.9/DP_BAL_DY);
    }
    set_audio23(0x0b,side+9,0,18);
    set_audio23(0x0c,rear+9,0,18);
    return BALANCE23;
}
// Configurações de som (ref p27): lista-índice.
static void render_soundcfg23(void) {
    int tone=state23()->touch_tone;
    dpBase();
    header23("Configurações de som");
    row22(0,"Volume",PLAIN22,NULL,0,1);
    row22(1,"Graves - Médios - Agudos",PLAIN22,NULL,0,1);
    row22(2,"Balanço - Fader",PLAIN22,NULL,0,1);
    row22(3,"Som do toque na tela",CHECK22,NULL,tone==1,tone>=0 || !car_live23());
    row22(4,"Silenciar navegação durante chamadas",CHECK22,NULL,0,0); // sem serviço na central
}
static int vol_scroll23,vol_row23;
static int soundcfg_tap23(int x,int y) {
    if(header_back_tap23(x,y))return primary_menu?MORE23:AUDIO23; // aberta pelo bloco Som da grade
    if(y<69 || y>=69+5*68 || (y-69)%68>=60)return -1;
    int tone=state23()->touch_tone;
    switch((y-69)/68){
    case 0:vol_scroll23=0;return VOLSET23;
    case 1:return EQ23;         // Graves - Médios - Agudos
    case 2:return BALANCE23;    // Balanço - Fader
    case 3:ask_if23(tone>=0,UI23_DO_TOUCH_TONE,tone!=1,0);break;
    case 4:unavailable23();
    }
    return SOUND_CFG23;
}
// Linhas da UI23 e os seletores de áudio com o mesmo rótulo na tela original
// da 5532 (vsoundvolumesetup). Orientação da navegação não existe nesta central.
static const struct { int selector,low,high; } volume_rows23[]={
    {0,0,0},{0x1c,5,20},{2,5,30},{6,0,7},{7,0,2},{8,0,2},{3,0,3},{0,0,0}};
static void render_volset23(void) {
    const int count=sizeof dpVolumes/sizeof *dpVolumes;
    _Static_assert(sizeof volume_rows23/sizeof *volume_rows23==sizeof dpVolumes/sizeof *dpVolumes,"volume rows");
    bpage=U_VOLUME_SETUP;
    dpScroll[bpage]=vol_scroll23*68;
    dpTitle("Configurações de volume");
    for(int i=0;i<6 && i+vol_scroll23<count;i++) {
        int n=i+vol_scroll23,selector=volume_rows23[n].selector,range=volume_rows23[n].high-volume_rows23[n].low;
        int value=selector?audio_value23(selector):-1,enabled=selector || !car_live23();
        const DpRow *row=dpVolumes+n;
        if(row->action==DP_OPTION)row22(i,row->title,DROP22,value>=0 && value<3?levels22[value]:"--",0,enabled);
        else row22(i,row->title,SLIDE22,NULL,value<0?-1:100*(value-volume_rows23[n].low)/range,enabled);
    }
    dpRail();
}
static int volset_tap23(int x,int y) {
    if(header_back_tap23(x,y))return SOUND_CFG23;
    if(x>=752 && y>=69) {                    // trilho de rolagem
        vol_scroll23=y<274?0:2;
        return VOLSET23;
    }
    int r=slot22(y);
    if(r<0 || r>5)return VOLSET23;
    if(!volume_rows23[r+vol_scroll23].selector && car_live23()){unavailable23();return VOLSET23;}
    vol_row23=r+vol_scroll23;
    return VOLLEVEL23;
}
static void render_vollevel23(void) {
    const DpRow *row=dpVolumes+vol_row23;
    int selector=volume_rows23[vol_row23].selector,low=volume_rows23[vol_row23].low,range=volume_rows23[vol_row23].high-low;
    int value=selector?audio_value23(selector):-1;
    dpTitle(row->title);
    if(row->action==DP_OPTION) {
        for(int i=0;i<3;i++)check22(i,levels22[i],i==value);
        return;
    }
    char s[12]="--";
    if(value>=0)snprintf(s,sizeof s,"%d",value);
    vc(400,139,s,3,value<0?0x999999:0xffffff);
    bButton(26,232,84,62,"-",0);bButton(690,232,84,62,"+",0);
    box(135,259,530,8,0x5c5c5c);
    if(value>=0 && range){
        int n=(value-low)*530/range;
        if(n<0)n=0;
        if(n>530)n=530;
        box(135,259,n,8,dpAccent());
        grad(122+n,244,26,39,0xeeeeee,0x777777);
    }
}
static int vollevel_tap23(int x,int y) {
    if(header_back_tap23(x,y))return VOLSET23;
    int selector=volume_rows23[vol_row23].selector,low=volume_rows23[vol_row23].low,high=volume_rows23[vol_row23].high;
    if(!selector){ask_if23(0,UI23_DO_NONE,0,0);return VOLLEVEL23;}
    int value=audio_value23(selector);
    if(dpVolumes[vol_row23].action==DP_OPTION){
        int r=slot22(y);
        if(r>=0 && r<3)set_audio23(selector,r,low,high);
        return VOLLEVEL23;
    }
    if(y<225 || y>=300)return VOLLEVEL23;
    if(x<115)value--;
    else if(x>=685)value++;
    else if(x>=125 && x<675)value=low+(int)lround((x-135)*(double)(high-low)/530);
    else return VOLLEVEL23;
    set_audio23(selector,value,low,high);
    return VOLLEVEL23;
}
#endif
