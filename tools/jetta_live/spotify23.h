#ifndef JETTA_SPOTIFY23_H
#define JETTA_SPOTIFY23_H
// The Spotify page: what plays, the lists and the account. The app and the
// account stay on the phone. Over Bluetooth the radio gets the sound, title,
// artist and position, sends the commands of the player and reads the lists
// that the app offers. Bluetooth does not say which app plays, so the page
// never claims that a phone track comes from Spotify.
// With tools/spotify23 installed, Spotify on the radio itself comes first.
enum { SP_PLAYING23, SP_LIBRARY23, SP_ACCOUNT23, SP_TABS23, SP_ROW23=68, SP_TOP23=65, SP_FOOT23=412 };
static int sp_tab23,sp_open23;         // sp_open23: the host was asked for the lists

static int stream_bluetooth23(void) {return state23()->source==UI23_SRC_BT;}
static int spotify_here23(void) {
    const int s=state23()->spotify;
    return s==UI23_SP_PLAYING || s==UI23_SP_PAUSED;
}
static const char *spotify_note23(void) {
    static const char *const notes[]={NULL,"Escolha Jetta UI23 no app","Spotify na central","Spotify na central",
        NULL,"Sem internet na ponte","Acerte a data da central","Reiniciando o Spotify"};
    const int s=state23()->spotify;
    return s>0 && s<=UI23_SP_RESTARTING?notes[s]:NULL;
}
// The media output is only heard with a media source selected.
static int spotify_unheard23(void) {
    const int s=state23()->source;
    return spotify_here23() && (s==UI23_SRC_FM || s==UI23_SRC_AM || s==UI23_SRC_BT || s==UI23_SRC_AUX);
}
static int phone_plays23(void) {return stream_bluetooth23() && state23()->playing>=0;}
static const char *phone_name23(void) {
    const struct ui23_state *s=state23();
    for(int i=0;i<s->paired_count && i<UI23_NAMES;i++)
        if(s->paired[i].connected)return *s->paired[i].text?s->paired[i].text:"Telefone";
    return NULL;
}
// The lists stay open on the phone only while this page shows them.
static void follow_library23(uint64_t now) {
    if(page!=SPOTIFY23 && !sp_open23)return;
    frame_now23=now;                   // the state just received is newer than the last frame
    const int want=page==SPOTIFY23 && sp_tab23==SP_LIBRARY23 && phone_name23();
    if(want==sp_open23)return;
    if(ask23(UI23_DO_LIBRARY,want?UI23_LIB_OPEN:UI23_LIB_CLOSE,0))sp_open23=want;
}
static const char *spotify_action23(void) {
    if(spotify_here23())return spotify_unheard23()?"Escolher Mídia":NULL;
    if(phone_plays23())return NULL;
    return phone_name23()?"Ouvir por Bluetooth":"Conectar telefone";
}
static void sp_button23(const char *text) {
    grad(250,330,300,56,0x1d232b,0x070a0e);box(250,330,300,2,mediaColor());
    vc(400,344,text,1,mediaColor());
}
static void sp_playing23(void) {
    const struct ui23_state *s=state23();
    const int own=spotify_here23(),live=own || phone_plays23();
    const int playing=own?s->spotify==UI23_SP_PLAYING:s->playing==1;
    const char *title=own?s->spotify_title:s->title,*artist=own?s->spotify_artist:s->artist;
    const char *note=own?"Tocando na central":live?"Tocando no telefone":spotify_note23();
    char line[100];
    if(!live){
        dpAppIcon(0,400,140,mediaColor());
        vc(400,196,note?note:phone_name23()?"Telefone conectado":"Nenhum telefone conectado",1,0xffffff);
        vc(400,240,phone_name23()?"Toque uma música no Spotify do telefone":"Conecte por Bluetooth para ouvir e controlar",0,0xbdbdbd);
        sp_button23(spotify_action23());
        return;
    }
    dpAppIcon(0,86,128,mediaColor());
    vt(146,84,note,0,0xbdbdbd);
    vt(146,112,fit23(line,sizeof line,*title?title:"--",2,610),2,0xffffff);
    vt(146,158,fit23(line,sizeof line,artist,1,610),1,0xd0d0d0);
    if(!own){
        vt(146,196,fit23(line,sizeof line,s->album,0,610),0,0xbdbdbd);
        box(60,246,680,4,0x3a3d42);
        if(s->total>0 && s->elapsed>=0){
            const int at=s->elapsed<s->total?s->elapsed:s->total;
            box(60,246,(int)(680ll*at/s->total),4,mediaColor());
            snprintf(line,sizeof line,"%d:%02d",at/60,at%60);vt(60,260,line,0,0xbdbdbd);
            snprintf(line,sizeof line,"%d:%02d",s->total/60,s->total%60);vt(740-measure(line,0),260,line,0,0xbdbdbd);
        }
        if(s->shuffle>=0)vc(110,332,"Misturar",0,s->shuffle?mediaColor():0xbdbdbd);
        if(s->repeat>=0)vc(690,332,"Repetir",0,s->repeat?mediaColor():0xbdbdbd);
    }
    bArrow(280,344,-1);bArrow(520,344,1);
    if(playing){box(388,326,9,36,0xffffff);box(404,326,9,36,0xffffff);}
    else for(int i=0;i<32;i++)box(386+i,344-(32-i)*18/32,1,2*((32-i)*18/32)+1,0xffffff);
    if(spotify_unheard23())vc(400,378,spotify_action23(),1,mediaColor());
}
static void sp_library23(void) {
    const struct ui23_state *s=state23();
    char line[120];
    if(s->library!=UI23_LIB_READY || s->library_total<=0){
        const int wait=s->library==UI23_LIB_LOADING || (s->library==UI23_LIB_CLOSED && phone_name23() && car_live23());
        vc(400,170,!phone_name23()?"Nenhum telefone conectado":wait?"Lendo as listas do telefone":
           s->library==UI23_LIB_READY?"Esta pasta está vazia":"O telefone não oferece listas por Bluetooth",1,0xffffff);
        if(!wait && phone_name23() && s->library!=UI23_LIB_READY)
            vc(400,214,"Escolha a playlist no Spotify do telefone",0,0xbdbdbd);
        if(!phone_name23())sp_button23("Conectar telefone");
    } else for(int i=0;i<UI23_LIBRARY_ROWS;i++){
        const int y=SP_TOP23+SP_ROW23*i,kind=s->library_rows[i].kind;
        if(kind==UI23_ROW_EMPTY)continue;
        const unsigned color=kind==UI23_ROW_PLAYING?(unsigned)mediaColor():0xffffff;
        if(kind==UI23_ROW_FOLDER){box(38,y+20,14,5,color);box(38,y+24,36,24,color);}
        else sprite(dpArtNote,38,y+18,(int)color);
        vt(98,y+18,fit23(line,sizeof line,s->library_rows[i].text,1,640),1,color);
        box(24,y+SP_ROW23-1,752,1,0x4a4a4a);
    }
    if(s->library!=UI23_LIB_READY)return;
    if(s->library_depth>0)vt(40,356,"Pasta acima",0,mediaColor());
    if(s->library_total>UI23_LIBRARY_ROWS){
        const int last=s->library_first+UI23_LIBRARY_ROWS;
        snprintf(line,sizeof line,"%d a %d de %d",s->library_first+1,last<s->library_total?last:s->library_total,s->library_total);
        vc(400,356,line,0,0xbdbdbd);
        if(s->library_first>0)bArrow(620,368,-1);
        if(last<s->library_total)bArrow(730,368,1);
    }
}
static void sp_account23(void) {
    const char *own=spotify_note23(),*phone=phone_name23();
    char line[100];
    const char *const names[]={"Telefone","Conta","Trocar de conta","Spotify na central"};
    const char *const values[]={phone?phone:"Conectar","A do Spotify no telefone","No app: Configurações, Sair",
        own?own:"Não instalado"};
    for(int i=0;i<4;i++){
        const int y=SP_TOP23+SP_ROW23*i;
        vt(40,y+18,names[i],1,0xffffff);
        fit23(line,sizeof line,values[i],0,400);
        vt(760-measure(line,0),y+22,line,0,i==0?(unsigned)mediaColor():0xbdbdbd);
        box(24,y+SP_ROW23-1,752,1,0x4a4a4a);
    }
    vc(400,356,"O Bluetooth não leva senha: a entrada é feita no telefone",0,0x9399a1);
}
static void render_spotify23(void) {
    static const char *const tabs[]={"Tocando","Biblioteca","Conta"};
    dpBase();
    dpTitle("Spotify");
    if(sp_tab23==SP_PLAYING23)sp_playing23();
    else if(sp_tab23==SP_LIBRARY23)sp_library23();
    else sp_account23();
    box(0,SP_FOOT23,800,1,0x4a4a4a);
    for(int i=0;i<SP_TABS23;i++){
        const int cx=133+267*i,on=i==sp_tab23;
        vc(cx,432,tabs[i],1,on?mediaColor():0xd0d0d0);
        if(on)box(cx-110,SP_FOOT23,220,3,mediaColor());
    }
}
static int spotify_action_tap23(void) {
    if(spotify_unheard23())return SOURCES23;
    if(spotify_here23() || phone_plays23())return SPOTIFY23;
    if(!phone_name23())return CONNECT23;
    // The phone resumes the app that played last.
    if(ask23(UI23_DO_SOURCE,UI23_SRC_BT,0))notify23("Toque uma música no Spotify do telefone");
    return SPOTIFY23;
}
static int spotify_tap23(int x,int y) {
    const struct ui23_state *s=state23();
    if(header_back_tap23(x,y))return TV23;
    if(y>=SP_FOOT23){sp_tab23=x*SP_TABS23/800;return SPOTIFY23;}
    if(y<SP_TOP23)return SPOTIFY23;
    if(sp_tab23==SP_ACCOUNT23)return y<SP_TOP23+SP_ROW23?CONNECT23:SPOTIFY23;
    if(sp_tab23==SP_LIBRARY23){
        if(!phone_name23())return y>=330 && y<386 && x>=250 && x<550?CONNECT23:SPOTIFY23;
        if(s->library!=UI23_LIB_READY)return SPOTIFY23;
        const int row=(y-SP_TOP23)/SP_ROW23,first=s->library_first;
        if(row<UI23_LIBRARY_ROWS){
            if(s->library_total>0 && s->library_rows[row].kind!=UI23_ROW_EMPTY)
                ask23(UI23_DO_LIBRARY,UI23_LIB_CHOOSE,first+row);
        } else if(x<250){
            if(s->library_depth>0)ask23(UI23_DO_LIBRARY,UI23_LIB_UP,0);
        } else if(x>=570 && x<675){
            if(first>0)ask23(UI23_DO_LIBRARY,UI23_LIB_ROWS,first>UI23_LIBRARY_ROWS?first-UI23_LIBRARY_ROWS:0);
        } else if(x>=675 && first+UI23_LIBRARY_ROWS<s->library_total)
            ask23(UI23_DO_LIBRARY,UI23_LIB_ROWS,first+UI23_LIBRARY_ROWS);
        return SPOTIFY23;
    }
    const int own=spotify_here23();
    if(!own && !phone_plays23())return y>=330 && y<386 && x>=250 && x<550?spotify_action_tap23():SPOTIFY23;
    if(y>=376 && spotify_unheard23())return SOURCES23;
    if(y<305 || y>=376)return SPOTIFY23;
    if(x>=220 && x<340)ask23(own?UI23_DO_SPOTIFY:UI23_DO_PREVIOUS,own?-1:0,0);
    else if(x>=340 && x<460)ask23(own?UI23_DO_SPOTIFY:s->playing==1?UI23_DO_PAUSE:UI23_DO_PLAY,0,0);
    else if(x>=460 && x<580)ask23(own?UI23_DO_SPOTIFY:UI23_DO_NEXT,own?1:0,0);
    else if(!own && x<220 && s->shuffle>=0)ask23(UI23_DO_SHUFFLE,0,0);
    else if(!own && x>=580 && s->repeat>=0)ask23(UI23_DO_REPEAT,0,0);
    return SPOTIFY23;
}
#endif
