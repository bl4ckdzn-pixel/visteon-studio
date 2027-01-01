// A single row table supplies label, appearance and tap destination. Hardware
// absent from the local bench stays gray, including factory online services.
enum {DP_DISABLED=-1,DP_TOGGLE=-2,DP_SLIDE=-3,DP_OPTION=-4,DP_DEVICE=-5,DP_SCAN=-6,
      DP_REMOVE=-7,DP_FOLDERS=-8,DP_RESET_TRIP=-9,DP_LANGUAGE=-10,DP_TIME=-12,DP_UNIT=-13,DP_PAIR=-14};
typedef struct {const char *title; int action,which;} DpRow;
static const DpRow dpSystem[]={
 {"Tela",DP_PAIR,U_SCREEN_SETUP},{"Data e hora",DP_PAIR,DP_CLOCK},{"Idioma",DP_LANGUAGE},
 {"Idiomas adicionais do teclado",U_KEYS},{"Unidades",24},
 {"Transferência de dados de dispositivos móveis",DP_TOGGLE,0},{"Comando de voz",DP_VOICE},
 {"Remover com segurança",DP_REMOVE},{"Configurações de fábrica",U_RESET},{"Bluetooth",U_BT},
 {"WLAN",DP_WLAN},{"Car-Net",10},{"Informações do sistema",U_SYSTEM},{"Direitos autorais",U_CREDIT},
 {"Assistente de configuração",DP_ASSIST},{"Mais opções",U_PREFS}
};
static const DpRow dpScreen[]={
 {"Desligar a tela",U_SLEEP},{"Brilho e cores da tela",13},{"Som do toque na tela",DP_TOGGLE,3},
 {"Controle por gestos",DP_TOGGLE,1},{"Som da tecla MENU",DP_DISABLED},{"Confirmação visual dos gestos",DP_TOGGLE,2},
 {"Confirmação sonora dos gestos",DP_DISABLED},{"Animação de aproximação",DP_TOGGLE,4},
 {"Relógio em espera",DP_TOGGLE,6},{"Tela de inicialização",14}
};
static const DpRow dpMediaSet[]={
 {"Som",U_SOUND_SETUP},{"Gerenciar Jukebox",DP_DISABLED},{"Mix/Repetir incluindo subpastas",DP_FOLDERS},
 {"Bluetooth",U_BT},{"WLAN",DP_WLAN},{"Configurações de vídeo (DVD)",DP_DISABLED},
 {"Remover com segurança",DP_REMOVE},{"Qualidade de gravação do CD",DP_DISABLED}
};
static const DpRow dpSoundSet[]={
 {"Volume",U_VOLUME_SETUP},{"Graves - Médios - Agudos",U_AUDIO},{"Balanço - Fader",U_BALANCE},
 {"Som do toque na tela",DP_TOGGLE,3},{"Silenciar navegação durante chamadas",DP_TOGGLE,5}
};
static const DpRow dpVolumes[]={
 {"Instruções de navegação",DP_SLIDE,0},{"Comando de voz",DP_SLIDE,1},{"Volume máximo ao ligar",DP_SLIDE,2},
 {"Aumento de volume com a velocidade",DP_SLIDE,3},{"Volume AUX",DP_OPTION,C_AUX},{"Áudio Bluetooth",DP_OPTION,C_BT},
 {"Redução do áudio ao estacionar",DP_SLIDE,4},{"Redução durante a navegação",DP_SLIDE,5}
};
static int *dpLevels[]={&dpNavVol,&dpVoiceVol,&limit22,&gala22,&dpParking,&dpSpeech};
static const DpRow dpFM[]={
 {"Som",U_SOUND_SETUP},{"Scan",DP_SCAN},{"Teclas de seta",DP_OPTION,C_SEEK},
 {"Apagar memórias",DP_OPTION,C_ERASE},{"Logotipos das emissoras",DP_LOGO},{"Configurações avançadas",DP_ADVANCED}
};
static const DpRow dpPhone[]={
 {"Selecionar telefone",DP_DEVICE},{"Bluetooth",U_BT},{"Perfil de usuário",DP_DISABLED},
 {"Chamada em grupo",DP_DISABLED},{"Chamada em espera",DP_DISABLED},{"Não esquecer o telefone.",DP_TOGGLE,7}
};
static const DpRow dpVehicle[]={
 {"Modo de condução",4},{"Luzes e cores",13},{"Configurações do sistema",22},
 {"ParkPilot",U_PARK},{"Dados de condução",2}
};
static const DpRow dpAudio[]={{"Comando de voz",DP_SLIDE,1},{"Instruções de navegação",DP_SLIDE,0},{"Reconhecimento de voz",DP_DISABLED}};
static const DpRow dpNetwork[]={{"WLAN",DP_DISABLED},{"Redes disponíveis",DP_DISABLED},{"Ponto de acesso móvel",DP_DISABLED}};
static const DpRow dpNet[]={{"Serviços online",DP_DISABLED},{"WLAN",DP_DISABLED},{"App-Connect",U_APP}};
static const DpRow dpAdvanced[]={{"Salvar logotipos automaticamente",DP_DISABLED},{"Região dos logotipos",DP_DISABLED},{"Logotipos das emissoras",DP_LOGO}};
static const DpRow dpLogos[]={{"Importar de USB",DP_DISABLED},{"Importar do cartão SD",DP_DISABLED}};
static const DpRow dpAssist[]={{"Idioma",DP_LANGUAGE},{"Data e hora",DP_CLOCK},{"Unidades",24},{"Bluetooth",U_BT},{"Rádio",19},{"Concluir",0}};
static const DpRow dpBand[]={{"FM",19},{"AM",DP_DISABLED}};
static const DpRow dpUnits[]={{"Distância",DP_UNIT,2},{"Potência",DP_UNIT,0},{"Torque",DP_UNIT,1}};
static const DpRow dpTime[]={{"Hora",DP_TIME},{"Relógio de 12 horas",DP_TOGGLE,8},{"Data",DP_DISABLED}};
static const DpRow dpTripReset[]={{"Cancelar",2},{"Zerar apenas esta memória",DP_RESET_TRIP}};
static const DpRow dpPreferences[]={{"Tela de inicialização",14},{"Tema e cores",13},{"Teclado",DP_OPTION,C_KEYS},
 {"Idiomas adicionais do teclado",U_KEYS},{"Páginas personalizadas",20},{"Mais funções",U_EXTRA}};
static const DpRow dpStyle[]={{"Discover Pro",3,3},{"Clássico",3,0},{"Esportivo",3,1},{"Compacto",3,2},{"Selecionar instrumento",U_READINGS}};
#ifdef VST_IN_PROCESS23
// Na central não há emulador nem simulação: só a identificação da interface.
static const DpRow dpBuild[]={{"Visteon Studio    UI23.1",DP_DISABLED},{"Discover Pro    800 x 480",DP_DISABLED},
 {"Companion somente leitura",DP_DISABLED}};
#else
static const DpRow dpBuild[]={{"Visteon Studio    UI23.1",DP_DISABLED},{"Discover Pro    800 x 480",DP_DISABLED},
 {"Emulador ARM / QEMU",DP_DISABLED},{"Simulação do veículo",8}};
#endif
typedef struct {int page;const char *title;const DpRow *rows;int count;} DpList;
#define DP_LIST(p,t,r) {p,t,r,sizeof(r)/sizeof(*r)}
static const DpList dpLists[]={
 DP_LIST(22,"Configurações do sistema",dpSystem),DP_LIST(6,"Configurações do veículo",dpVehicle),
 DP_LIST(U_SCREEN_SETUP,"Tela",dpScreen),DP_LIST(U_MEDIA_SETUP,"Configurações de mídia",dpMediaSet),
 DP_LIST(U_SOUND_SETUP,"Configurações de som",dpSoundSet),DP_LIST(U_VOLUME_SETUP,"Configurações de volume",dpVolumes),
 DP_LIST(U_FM_SETUP,"Configurações de FM",dpFM),DP_LIST(U_PHONE_SETUP,"Configurações do telefone",dpPhone),
 DP_LIST(10,"Car-Net",dpNet),DP_LIST(DP_WLAN,"WLAN",dpNetwork),DP_LIST(DP_VOICE,"Comando de voz",dpAudio),
 DP_LIST(DP_LOGO,"Logotipos das emissoras",dpLogos),DP_LIST(DP_ADVANCED,"Configurações avançadas",dpAdvanced),
 DP_LIST(DP_ASSIST,"Assistente de configuração",dpAssist),DP_LIST(DP_BAND,"Faixa de frequência",dpBand),
 DP_LIST(24,"Unidades",dpUnits),DP_LIST(DP_CLOCK,"Data e hora",dpTime),DP_LIST(DP_UNITS,"Zerar os dados de condução?",dpTripReset),
 DP_LIST(U_PREFS,"Mais opções",dpPreferences),DP_LIST(U_FACES,"Mostrador",dpStyle),DP_LIST(U_SYSTEM,"Informações do sistema",dpBuild)
};
#undef DP_LIST
static const DpList *dpList(void){
 for(unsigned i=0;i<sizeof dpLists/sizeof *dpLists;i++)if(dpLists[i].page==bpage)return dpLists+i;
 return NULL;
}
static void dpRows(const DpList *list){
 dpTitle(list->title);
 for(int i=0;i<6&&i+dpFirst()<list->count;i++){
  const DpRow *row=list->rows+i+dpFirst();const char *s=row->title;int id=row->which;
  switch(row->action){
  case DP_DISABLED:row22(i,s,PLAIN22,NULL,0,0);break;
  case DP_PAIR:{
   int y=rowY22(i);
   dpGray(26,y,356);text22(46,y,316,s,0x171717);
   dpGray(389,y,356);text22(409,y,316,id==U_SCREEN_SETUP?"Personalizar HOME":"Tela de inicialização",0x171717);
   break;}
  case DP_TOGGLE:check22(i,s,dpOpts[id]);break;
  case DP_REMOVE:remove22(i);break;
  case DP_FOLDERS:check22(i,s,folders22);break;
  case DP_LANGUAGE:row22(i,s,FLAG22,NULL,jLang,1);break;
  case DP_SLIDE:row22(i,s,SLIDE22,NULL,*dpLevels[id],1);break;
  case DP_OPTION:
   if(id==C_ERASE)plain22(i,s);
   else drop22(i,s,id==C_KEYS?layouts22[keyboard22]:id==C_SEEK?seeking22[seek22]:levels22[id==C_AUX?aux22:bt22]);
   break;
  case DP_UNIT:drop22(i,s,id==2?distanceUnit():id==1?torqueUnit():powerUnit());break;
  case DP_TIME:{
   int m=((uiTime+(int)last+dpClockOffset)/60+1440)%1440;
   char buf[48];snprintf(buf,sizeof buf,"-       %02d:%02d       +",m/60,m%60);
   row22(i,s,VALUE22,buf,0,1);break;}
  default:if(bpage==U_FACES&&i<4)check22(i,s,facePQ[slot16]==id);else plain22(i,s);
  }
 }
 dpRail();
}
static void dpRowTap(const DpList *list,int r,int x){
 if(r<0||r+dpFirst()>=list->count)return;
 const DpRow *row=list->rows+r+dpFirst();int id=row->which;
 switch(row->action){
 case DP_DISABLED:return;
 case DP_PAIR:
   if(x<382)page16(id);
   else if(x>=389){
    if(id==U_SCREEN_SETUP){editSlot=DP_HOME_OVERVIEW;bShow(U_HOME_EDIT);}
    else bShow(14);
   }
   return;
 case DP_TOGGLE:
   dpOpts[id]=!dpOpts[id];dpClock12=dpOpts[8];tone22=dpOpts[3];vwApps=dpOpts[0];reminder22=dpOpts[7];
   if(id==1||id==4||id==2)fprintf(stderr,"VST-B8: DISPLAY %d%d%d\n",dpOpts[1],dpOpts[4],dpOpts[2]);
   break;
 case DP_UNIT:unitMask^=1u<<id;fprintf(stderr,"VST-B8: UNITS %u\n",unitMask);break;
 case DP_TIME:dpClockOffset=(dpClockOffset+(x<540?86340:60))%86400;break;
 case DP_SLIDE:dpSelector=id;bShow(DP_VOLUME);return;
 case DP_LANGUAGE:bShow(U_LANG);return;
 case DP_FOLDERS:folders22=!folders22;music16("folders",folders22);break;
 case DP_REMOVE:if(transport.duration)openChoice22(C_REMOVE);return;
 case DP_DEVICE:devices22(1);return;
 case DP_OPTION:openChoice22(id);return;
 case DP_SCAN:scan22=!scan22;scanTime22=last;if(scan22)tune22(1);bShow(19);return;
 case DP_RESET_TRIP:dpOrigin[journey]=(DpTrip){dist,fuel,driveSeconds};bShow(2);return;
 default:
  if(bpage==U_FACES&&row->action==3)facePQ[slot16]=id;
  page16(row->action);return;
 }
 bShow(bpage);
}
static void dpLevelPage(void){
 int n=*dpLevels[dpSelector];
 int idx=dpSelector>=4?dpSelector+2:dpSelector;
 dpTitle(dpVolumes[idx].title);
 char s[24];snprintf(s,sizeof s,"%d",n);vc(400,139,s,3,0xffffff);
 bButton(26,232,84,62,"-",0);bButton(690,232,84,62,"+",0);
 box(135,259,530,8,0x5c5c5c);box(135,259,n*530/100,8,line22());
 grad(122+n*530/100,244,26,39,0xeeeeee,0x777777);
}
