// The 5532 setup screens use a 63 px title, six 68 px slots and no bottom dock.
// Settings are local to the display bench. Nothing here changes a vehicle or
// transmits to a phone. The system list uses the same row ids for draw and tap.
enum { C_KEYS,C_VISIBLE,C_AUX,C_BT,C_SEEK,C_ERASE,C_REMOVE,C_LIMIT,C_GALA,C_LOWER };
static int systemOrigin, soundOrigin, btOrigin, choice, choiceOrigin, deviceMode, deviceResults22;
static int limit22=40,gala22=40,lower22=70,aux22,bt22;
static int vwApps=1,keyboard22,additional22[3],visible22,reminder22=1,folders22=1,tone22;
static char name22[17]="VW Radio",draft22[17];
static const char *layouts22[]={"QWERTY","QWERTZ","AZERTY"};
static const char *visibility22[]={"Oculto","Visível","Por 5 minutos"};
static const char *levels22[]={"Mínimo","Médio","Máximo"};
static const char *seeking22[]={"Buscar emissora","Memórias"};
static const char *languages22[]={"Português (Brasil)","English","Español"};
static const char *root22[]={"Som","Tela","Idioma","Ativar transmissão de dados para apps VW",
 "Teclado","Idiomas adicionais do teclado","Bluetooth","Remover com segurança",
 "Configurações de fábrica","Informações do sistema","Direitos autorais"};
static const char *screen22[]={"Cores e brilho","Tela de inicialização","Unidades","Ajustes do veículo",
 "Climatronic","Mais opções"};
static const char *sound22[]={"Volume","Balanço - Fader","Graves - Médios - Agudos","Som do toque na tela"};
static const char *volume22[]={"Volume máximo ao ligar","Aumento de volume com a velocidade",
 "Redução de áudio","Volume AUX","Áudio Bluetooth"};
static int full22(int page){
 return page==22||page==U_INFO||page==U_SOURCES||page==U_BT||page==U_LANG||
        (page>=U_MEDIA_SETUP&&page<=U_CHOICES);
}
static void enter22(int page){
 mediaPicker=0;
 if(page==U_BT&&bpage!=U_CHOICES&&bpage!=U_NAME&&bpage!=U_SCAN)btOrigin=bpage;
 if(page==U_SOUND_SETUP&&bpage!=U_VOLUME_SETUP&&bpage!=U_AUDIO&&bpage!=U_BALANCE)
   soundOrigin=(bpage==22||bpage==U_MEDIA_SETUP||bpage==U_FM_SETUP)?bpage:0;
 if(page==22&&(bpage==0||bpage==9||bpage==1||bpage==2||bpage==3||bpage==11||bpage==16)){
   systemOrigin=bpage;settingsOffset=0;
 }
}
static void devices22(int mode){
 if(!btEnabled){bShow(U_BT);return;}
 deviceMode=mode;deviceResults22=0;parentPanel[U_SCAN]=bpage;
 bShow(U_SCAN);
 fprintf(stderr,"VST-B8: DEVICES %d\n",mode);
}
static int line22(void){
#ifdef VST_UI23
 return dpAccent();
#endif
 if(menuTone!=-1)return accents[bstyle];
 if(bpage==U_BT||bpage==U_PHONE_SETUP||bpage==U_SCAN||bpage==U_NAME)return 0x198046;
 if(bpage==22||bpage==U_SCREEN_SETUP||bpage==U_LANG||bpage==U_KEYS||
    bpage==U_CREDIT||bpage==U_RESET||bpage==U_SYSTEM)return 0xd28c00;
 return 0xcd0021;
}
static void title22(const char *title){
#ifdef VST_UI23
 dpTitle(title);return;
#endif
 box(0,0,800,480,0);box(0,62,800,1,line22());
 int x=24;
 if(bpage==U_SOURCES){mediaIcon(OEM_NOTE,24,12,58,39,-1);x=91;}
 if(bpage==U_SCAN&&deviceMode==0){
   x=87;
   if(!deviceResults22)mediaIcon(OEM_SPINNER+54*54*4*((int)(last*10)%12),16,4,54,54,0x21914c);
 }
 vt(x,10,title,2,0xffffff);
 bBorder(724,6,51,51,0x797979);
 mediaIcon(bpage==U_SOURCES?OEM_CLOSE:OEM_BACK,730,12,39,39,-1);
}
static int slot22(int y){return y>=69&&y<469&&(y-69)%68<60?(y-69)/68:-1;}
static int rowShift22;   // rolagem da lista em pixels
static int rowY22(int row){return 69+68*row-rowShift22;}
static void gray22(int x,int y,int w){
#ifdef VST_UI23
 dpGray(x,y,w);return;
#endif
 for(int j=0;j<60;j++){
   const uint8_t *p=OEM_ROW+(28*(6+j*73/60)+14)*4;
   box(x,y+j,w,1,p[0]*0x010101);
 }
 bBorder(x,y,w,60,0xb7b7b7);
}
static void text22(int x,int y,int width,const char *s,int color){
#ifdef VST_UI23
 int size=measure(jText(s),1)<=width?1:0;
 vt(x,y+(size?11:16),s,size,color);
#else
 int size=measure(jText(s),2)<=width?2:measure(jText(s),1)<=width?1:0;
 vt(x,y+(size==2?8:size==1?14:18),s,size,color);
#endif
}
enum {PLAIN22,CHECK22,FLAG22,VALUE22,DROP22,SLIDE22};
static void row22(int row,const char *label,int kind,const char *value,int n,int enabled){
 int y=rowY22(row),w=bpage==22?676:748,x=46,color=enabled?0x191919:0x646464;
#ifdef VST_UI23
 w=719;
#endif
 gray22(26,y,w);
 if(kind==FLAG22){sprite(ui_flag19[n],35,y+13,-1);x=92;}
 if(kind==CHECK22){
   bBorder(47,y+20,20,20,color);bBorder(48,y+21,18,18,color);
   if(n){
#ifdef VST_UI23
    for(int j=20;j<25;j++)box(60,y+j,9,1,get(75,y+j));
#else
    box(60,y+20,9,5,0x929292);
#endif
    mediaIcon(OEM_TICK,43,y+10,39,39,color);
   }
   x=92;
 }
 int end=26+w-15;
 if(kind==DROP22||kind==VALUE22){
   end=26+w/2;
   box(end,y+8,1,44,0x292929);box(end+1,y+8,1,44,0xd4d4d4);
   text22(end+24,y,w/2-80,value,color);
   if(kind==DROP22)mediaIcon(OEM_ARROW,w-9,y+11,39,39,color);
 }else if(kind==SLIDE22){
   end=644;
#ifdef VST_UI23
   end=608;
   int u=620+78*n/100;
   grad(620,y+23,100,13,0x696969,0xa5a5a5);bBorder(620,y+23,100,13,0x555555);
   if(n>=0){ // negative: no reading, no thumb
   grad(u,y+23,22,13,0xeeeeee,0xaaaaaa);bBorder(u,y+23,22,13,0x555555);
   box(u+10,y+24,1,11,0xd0001d);
   }
#else
   grad(659,y+23,100,13,0x6e6e6e,0xa6a6a6);
   bBorder(659,y+23,100,13,0x585858);box(660,y+36,98,1,0xc7c7c7);
   int u=659+78*n/100;
   grad(u,y+23,22,13,0xeeeeee,0xaaaaaa);bBorder(u,y+23,22,13,0x555555);
   box(u+10,y+24,1,11,line22());
#endif
 }
 text22(x,y,end-x-4,label,color);
}
static void plain22(int row,const char *label){row22(row,label,PLAIN22,NULL,0,1);}
static void check22(int row,const char *label,int on){row22(row,label,CHECK22,NULL,on,1);}
static void drop22(int row,const char *label,const char *value){row22(row,label,DROP22,value,0,1);}
static void remove22(int row){row22(row,"Remover com segurança",DROP22,"Selecionar",0,transport.duration>0);}
static void scroll22(int distance){
 settingsOffset+=distance;
 if(settingsOffset<0)settingsOffset=0;
 if(settingsOffset>340)settingsOffset=340;
}
static int firstRow22(void){return (settingsOffset+34)/68;}
static void systemPage22(void){
 title22("Configurações do sistema");
 int start=firstRow22();
 for(int i=0;i<6;i++){
   int k=start+i;const char *label=root22[k];
   if(k==2)row22(i,label,FLAG22,NULL,jLang,1);
   else if(k==3)check22(i,label,vwApps);
   else if(k==4)drop22(i,label,layouts22[keyboard22]);
   else if(k==7)remove22(i);
   else plain22(i,label);
 }
 bBorder(723,69,53,400,0x808080);
 for(int i=0;i<2;i++){
   int y=i?419:72;
   bBorder(726,y,47,47,0x777777);
   mediaIcon(i?OEM_DOWN:OEM_UP,730,y+4,39,39,-1);
 }
 int y=121+249*start/5;
 bBorder(726,y,47,47,0x808080);
 for(int i=0;i<5;i++)box(735,y+13+i*5,29,1,0x979797);
}
static void phone22(void){
#ifdef VST_UI23
 dpBase();
 mediaIcon(OEM_SPOT,0,98,800,299,0x98989a);
 sprite(dpArtHandset,526,118,-1);
 bBorder(27,58,409,46,0xd5d5d7);text22(42,51,380,"Nenhum telefone conectado.",0xffffff);
 vt(28,124,"Procure e conecte um telefone.",1,0xe4e4e4);
 box(27,312,409,44,0);bBorder(27,312,409,44,0xd5d5d7);
 mediaIcon(OEM_SEARCH,36,314,39,39,-1);vt(87,316,btEnabled?"Buscar telefone":"Ativar Bluetooth",1,0xffffff);
 setupIcon22();return;
#endif
 bBase();box(0,42,800,438,0);
 mediaIcon(OEM_SPOT,0,142,800,299,-1);
 mediaIcon(OEM_PHONE,535,132,226,256,-1);
 bBorder(27,55,429,44,0x868686);text22(42,47,404,"Nenhum telefone conectado.",0xffffff);
 vt(27,116,"Procure e conecte um telefone.",1,0xe4e4e4);
 box(27,312,429,44,0);bBorder(27,312,429,44,0x868686);
 mediaIcon(OEM_SEARCH,32,314,39,39,-1);vt(78,312,btEnabled?"Buscar telefone":"Ativar Bluetooth",2,0xffffff);
 box(0,395,800,1,menuTone==-1?0x198046:accents[bstyle]);setupIcon22();
}
static void sources22(void){
 title22("Fontes");
 const uint8_t *icons[]={OEM_SD_LIST,OEM_USB_LIST,OEM_BT_LIST,OEM_AUX_LIST};
 for(int i=0;i<4;i++){
   int y=65+68*i,color=(!i||(i==2&&(!btEnabled||!btAudio)))?0x707070:0xffffff;
   mediaIcon(icons[i],38,y+14,39,39,color);
   vt(92,y+11,i==2?"Áudio Bluetooth":quickLabels[i],2,color);
   box(24,y+67,752,1,0x747474);
 }
}
static void choices22(void){
 const char *titles[]={"Teclado","Visibilidade","Volume AUX","Áudio Bluetooth","Teclas de seta",
 "Apagar memórias de FM?","Remover com segurança","Volume máximo ao ligar",
 "Aumento com a velocidade","Redução de áudio"};
 title22(titles[choice]);
 if(choice>=C_LIMIT){
   int n=choice==C_LIMIT?limit22:choice==C_GALA?gala22:lower22;
   char v[12];snprintf(v,sizeof v,"%d",n);vc(400,142,v,3,0xffffff);
   bButton(26,232,84,62,"-",0);bButton(690,232,84,62,"+",0);
   box(135,259,530,8,0x5c5c5c);box(135,259,n*530/100,8,line22());
   grad(122+n*530/100,244,26,39,0xeeeeee,0x777777);return;
 }
 if(choice==C_ERASE){plain22(0,"Cancelar");plain22(1,"Apagar todas as memórias de FM");return;}
 if(choice==C_REMOVE){plain22(0,"USB");return;}
 const char **options=choice==C_KEYS?layouts22:choice==C_VISIBLE?visibility22:choice==C_SEEK?seeking22:levels22;
 int selected=choice==C_KEYS?keyboard22:choice==C_VISIBLE?visible22:choice==C_SEEK?seek22:choice==C_AUX?aux22:bt22;
 for(int i=0;i<(choice==C_SEEK?2:3);i++)check22(i,options[i],i==selected);
}
static const char *keys22(int row){
 const char *keys[][3]={{"QWERTYUIOP","ASDFGHJKL","ZXCVBNM"},{"QWERTZUIOP","ASDFGHJKL","YXCVBNM"},{"AZERTYUIOP","QSDFGHJKLM","WXCVBN"}};
 return keys[keyboard22][row];
}
#ifdef VST_UI23
// Painting and input share the row layout, including AZERTY's longer second row.
static const char *dpKeyRow(int row){
 return row==0?"1234567890":row==3?(keyboard22==2?"WXCVBN-":keyboard22==1?"YXCVBNM-":"ZXCVBNM-"):keys22(row-1);
}
static int dpKeyLeft(int row){return 400-37*(int)strlen(dpKeyRow(row));}
static const int dpKeyBar[]={30,215,585,770};
static void dpKey(int x,int y,int width,const char *label){
 grad(x+1,y+1,width-1,63,0x17181a,0x050506);
 bBorder(x,y,width+1,65,0xbcbec0);
 vc(x+width/2,y+13,label,1,0xffffff);
}
#endif
static void editName22(void){
#ifdef VST_UI23
 title22(dpEditingGreeting?"Nome do perfil":"Nome Bluetooth");
 if(dpEditingGreeting&&!*draft22)vt(55,77,"Digite seu nome",1,0x85878a);
 vt(42,75,draft22,1,0xffffff);
 box(45+measure(draft22,1),77,2,33,dpAccent());
 for(int row=0;row<4;row++){
  const char *keys=dpKeyRow(row);
  int left=dpKeyLeft(row);
  for(int i=0;keys[i];i++){
   char cap[]={keys[i],0};
   dpKey(left+i*74,130+row*65,74,cap);
  }
 }
 const char *labels[]={"Apagar","Espaço","OK"};
 for(int i=0;i<3;i++)dpKey(dpKeyBar[i],398,dpKeyBar[i+1]-dpKeyBar[i],labels[i]);
 return;
#endif
 title22("Nome Bluetooth");plain22(0,draft22);
 for(int j=0;j<3;j++)for(int i=0;keys22(j)[i];i++){
   char c[]={keys22(j)[i],0};bButton(26+i*75,149+j*70,72,62,c,0);
 }
 bButton(26,375,194,62,"Apagar",0);bButton(227,375,339,62,"Espaço",0);
 bButton(573,375,201,62,"OK",0);
}
static int page22(void){
 switch(bpage){
 case U_MEDIA:mediaPage22();break;
 case U_PHONE:phone22();break;
 case U_SOURCES:sources22();break;
 case 22:systemPage22();break;
 case U_SOUND_SETUP:
   title22("Configurações de som");
   for(int i=0;i<3;i++)plain22(i,sound22[i]);
   check22(3,sound22[3],tone22);break;
 case U_VOLUME_SETUP:
   title22("Configurações de volume");
   for(int i=0;i<3;i++)row22(i,volume22[i],SLIDE22,NULL,i==0?limit22:i==1?gala22:lower22,1);
   drop22(3,volume22[3],levels22[aux22]);drop22(4,volume22[4],levels22[bt22]);break;
 case U_MEDIA_SETUP:
   title22("Configurações de mídia");plain22(0,"Som");
   check22(1,"Mix/Repetir incluindo subpastas",folders22);plain22(2,"Bluetooth");remove22(3);break;
 case U_FM_SETUP:
   title22("Configurações de FM");plain22(0,scan22?"Parar busca":"Scan");plain22(1,"Som");
   drop22(2,"Teclas de seta",seeking22[seek22]);plain22(3,"Apagar memórias");break;
 case U_PHONE_SETUP:
   title22("Configurações do telefone");plain22(0,"Selecionar telefone");plain22(1,"Bluetooth");
   row22(2,"Perfil de usuário",PLAIN22,NULL,0,0);check22(3,"Não esquecer o telefone.",reminder22);break;
 case U_BT:
   title22("Configurações de Bluetooth");check22(0,"Bluetooth",btEnabled);
   row22(1,"Visibilidade",DROP22,visibility22[visible22],0,btEnabled);
   row22(2,"Nome",VALUE22,name22,0,btEnabled);
   for(int i=0;i<2;i++){
     #ifdef VST_UI23
     int x=26+362*i;gray22(x,273,357);
#else
     int x=26+379*i;gray22(x,273,370);
#endif
     text22(x+18,273,340,i?"Buscar aparelhos":"Aparelhos pareados",btEnabled?0x191919:0x646464);
   }
   row22(4,"Áudio Bluetooth (A2DP/AVRCP)",CHECK22,NULL,btAudio,btEnabled);
   break;
 case U_SCAN:
   title22(deviceMode==0?"Aparelhos Bluetooth":deviceMode==1?"Aparelhos pareados":"Histórico de conexões");
   box(26,69,748,332,0x969696);box(36,79,728,312,0xb5b5b5);bBorder(36,79,728,312,0x222222);
   if(deviceMode==0&&!deviceResults22){
     vt(60,85,"Buscando aparelhos...",2,0x121212);
     vt(60,131,"Áudio Bluetooth interrompido.",1,0x181818);
     vt(60,195,"Verifique se o Bluetooth e a visibilidade estão",1,0x181818);
     vt(60,228,"ativados no telefone ou reprodutor de áudio.",1,0x181818);
   }else vt(60,94,"Nenhum aparelho disponível.",1,0x181818);
   gray22(26,409,748);vc(400,417,"Resultados",2,0x191919);break;
 case U_INFO:
   title22("Informações do App-Connect");
   mediaIcon(OEM_QR,46,87,180,180,-1);
   vt(250,86,"Veja outros aplicativos em",1,0xffffff);
   vt(250,126,"www.volkswagen.com/apps",1,0xffffff);
   vt(250,166,"ou leia o código QR com",1,0xffffff);
   vt(250,206,"seu dispositivo móvel.",1,0xffffff);break;
 case U_SCREEN_SETUP:
   title22("Tela");for(int i=0;i<6;i++)plain22(i,screen22[i]);break;
 case U_LANG:case U_KEYS:
   title22(bpage==U_LANG?"Idioma":"Idiomas adicionais do teclado");
   for(int i=0;i<3;i++){
     row22(i,languages22[i],FLAG22,NULL,i,1);
     if(bpage==U_LANG?jLang==i:additional22[i])mediaIcon(OEM_TICK,700,rowY22(i)+10,39,39,0x151515);
   }break;
 case U_SYSTEM:
#ifdef VST_IN_PROCESS23
   // Na central: nada de emulador nem versão presumida (a unidade pode ser 5516).
   title22("Informações do sistema");plain22(0,"Visteon Studio   UI23.1");
   plain22(1,"Referência de interface   5532 LS");plain22(2,"Companion somente leitura");break;
#else
   title22("Informações do sistema");plain22(0,"Visteon Studio   UI22 · ARM / QEMU");
   plain22(1,"Referência de interface   5532 LS");plain22(2,"Versão no veículo   5532 (informada)");
   plain22(3,"Bancada para testes");break;
#endif
 case U_CREDIT:
   title22("Direitos autorais");vt(30,94,"Volkswagen AG",2,0xffffff);
   vt(30,160,"Recursos da cópia local 5532.",1,0xdddddd);
   vt(30,211,"Visteon Studio · interface experimental",1,0xdddddd);break;
 case U_RESET:
   title22("Configurações de fábrica");plain22(0,"Cancelar");
   plain22(1,"Restaurar preferências desta bancada");break;
 case U_NAME:editName22();break;
 case U_CHOICES:choices22();break;
 default:return 0;
 }
 return 1;
}
static void fmSetup22(void){bShow(U_FM_SETUP);}
static void openChoice22(int id){choice=id;choiceOrigin=bpage;bShow(U_CHOICES);}
static int back22(void){
 switch(bpage){
 case 22:return systemOrigin;
 case U_INFO:return U_APP;
 case U_SOURCES:case U_MEDIA_SETUP:return U_MEDIA;
 case U_PHONE_SETUP:return U_PHONE;
 case U_FM_SETUP:return 19;
 case U_SOUND_SETUP:return soundOrigin;
 case U_VOLUME_SETUP:return U_SOUND_SETUP;
 case U_BT:return btOrigin;
 case U_SCAN:return parentPanel[U_SCAN];
 case U_NAME:return U_BT;
 case U_CHOICES:return choiceOrigin;
 default:return 22;
 }
}
static void choose22(int x,int y,int row){
 if(choice>=C_LIMIT){
   if(y<232||y>=294)return;
   int *v=choice==C_LIMIT?&limit22:choice==C_GALA?&gala22:&lower22;
   int n=x<110?*v-5:x>=690?*v+5:(x-135)*100/530;
   *v=n<0?0:n>100?100:n;bShow(U_CHOICES);return;
 }
 if(row<0||row>2)return;
 switch(choice){
 case C_KEYS:keyboard22=row;break;
 case C_VISIBLE:visible22=row;break;
 case C_AUX:aux22=row;break;
 case C_BT:bt22=row;break;
 case C_SEEK:if(row>1)return;seek22=row;break;
 case C_ERASE:if(row>1)return;if(row)memset(stations,0,sizeof stations);break;
 case C_REMOVE:
   if(row)return;
   music16("eject",0);transport=(struct transport22){0};break;
 }
 bShow(choiceOrigin);
}
static void type22(int x,int y){
 int n=strlen(draft22);
#ifdef VST_UI23
 if(y>=130&&y<390&&n<16){
  int row=(y-130)/65,offset=x-dpKeyLeft(row);
  const char *keys=dpKeyRow(row);
  if(offset>=0&&offset/74<(int)strlen(keys)){
   draft22[n]=keys[offset/74];draft22[n+1]=0;
  }
 }else if(y>=398&&y<463&&x>=dpKeyBar[0]&&x<dpKeyBar[3]){
  if(x<dpKeyBar[1]){if(n)draft22[n-1]=0;}
  else if(x<dpKeyBar[2]){if(n&&n<16){draft22[n]=' ';draft22[n+1]=0;}}
  else if(dpEditingGreeting){
   while(n&&draft22[n-1]==' ')draft22[--n]=0;
   strcpy(dpDriver,draft22);
   dpPersonalSave();bShow(14);return;
  }else if(n){strcpy(name22,draft22);bShow(U_BT);return;}
 }
#else
 if(y>=149&&y<359&&(y-149)%70<62&&n<16){
   const char *letters=keys22((y-149)/70);
   int i=(x-26)/75;
   if(i<(int)strlen(letters)){draft22[n]=letters[i];draft22[n+1]=0;}
 }else if(y>=375&&y<437){
   if(x<220){if(n)draft22[n-1]=0;}
   else if(x<566){if(n&&n<16){draft22[n]=' ';draft22[n+1]=0;}}
   else if(n){strcpy(name22,draft22);bShow(U_BT);return;}
 }
#endif
 bShow(U_NAME);
}
static void resetSetup22(void){
 vwApps=reminder22=folders22=btEnabled=btAudio=1;
 keyboard22=visible22=tone22=aux22=bt22=seek22=scan22=jLang=0;
 limit22=gala22=40;lower22=70;settingsOffset=0;
 memset(additional22,0,sizeof additional22);strcpy(name22,"VW Radio");
 music16("folders",1);fprintf(stderr,"VST-B8: LANG 0\n");
}
static int touch22(int x,int y){
 if(bpage==U_MEDIA){mediaTouch22(x,y);return 1;}
 if(bpage==U_PHONE){
   if(y>=393&&x>=680)bShow(U_PHONE_SETUP);
   else if(x>=27&&x<456&&y>=312&&y<356)devices22(0);
   else if(y<42&&x<200)bShow(0);
   return 1;
 }
 if(bpage==U_AUDIO&&y<104&&x<100){bShow(U_SOUND_SETUP);return 1;}
 if(!full22(bpage))return 0;
 if(y<63&&x>=704){bShow(back22());return 1;}
 if(bpage==U_SOURCES){
   if(y>=65&&y<337&&x>=24&&x<776)selectSource22((y-65)/68,1);
   return 1;
 }
 if(bpage==22&&x>=718&&y>=69&&y<469){
   if(y<120)scroll22(-68);
   else if(y>=416)scroll22(68);
   else{settingsOffset=0;scroll22((y-144)*340/249);}
   bShow(22);return 1;
 }
 if(x<26||x>=774||(bpage==22&&x>=702))return 1;
 int r=slot22(y);
 if(bpage==U_CHOICES){choose22(x,y,r);return 1;}
 if(bpage==U_NAME){type22(x,y);return 1;}
 if(r<0)return 1;
 switch(bpage){
 case 22:
   switch(firstRow22()+r){
   case 0:bShow(U_SOUND_SETUP);break;
   case 1:bShow(U_SCREEN_SETUP);break;
   case 2:bShow(U_LANG);break;
   case 3:vwApps=!vwApps;bShow(22);break;
   case 4:openChoice22(C_KEYS);break;
   case 5:bShow(U_KEYS);break;
   case 6:bShow(U_BT);break;
   case 7:if(transport.duration)openChoice22(C_REMOVE);break;
   case 8:bShow(U_RESET);break;
   case 9:developerTaps=0;bShow(U_SYSTEM);break;
   case 10:bShow(U_CREDIT);break;
   }break;
 case U_SCREEN_SETUP:{
   int ids[]={13,14,24,6,18,U_PREFS};bShow(ids[r]);break;}
 case U_SOUND_SETUP:
   if(r<3)bShow(r==0?U_VOLUME_SETUP:r==1?U_BALANCE:U_AUDIO);
   else if(r==3){tone22=!tone22;bShow(bpage);}break;
 case U_VOLUME_SETUP:
   if(r<5)openChoice22(r<3?C_LIMIT+r:r==3?C_AUX:C_BT);break;
 case U_MEDIA_SETUP:
   if(!r)bShow(U_SOUND_SETUP);
   else if(r==1){folders22=!folders22;music16("folders",folders22);bShow(bpage);}
   else if(r==2)bShow(U_BT);
   else if(r==3&&transport.duration)openChoice22(C_REMOVE);
   break;
 case U_FM_SETUP:
   if(!r){scan22=!scan22;scanTime22=last;if(scan22)tune22(1);bShow(19);}
   else if(r==1)bShow(U_SOUND_SETUP);
   else if(r==2)openChoice22(C_SEEK);
   else if(r==3)openChoice22(C_ERASE);
   break;
 case U_PHONE_SETUP:
   if(!r)devices22(1);
   else if(r==1)bShow(U_BT);
   else if(r==3){reminder22=!reminder22;bShow(bpage);}
   break;
 case U_BT:
   if(!r){btEnabled=!btEnabled;bShow(bpage);}
   else if(btEnabled){
     if(r==1)openChoice22(C_VISIBLE);
     else if(r==2){strcpy(draft22,name22);bShow(U_NAME);}
     else if(r==3)devices22(x<400?1:0);
     else if(r==4){btAudio=!btAudio;bShow(bpage);}
   }break;
 case U_SCAN:if(r==5){deviceResults22=1;bShow(U_SCAN);}break;
 case U_LANG:if(r<3){jLang=r;fprintf(stderr,"VST-B8: LANG %d\n",jLang);bShow(22);}break;
 case U_KEYS:if(r<3){additional22[r]=!additional22[r];bShow(bpage);}break;
 case U_SYSTEM:if(r==3&&++developerTaps==7){developerTaps=0;bShow(8);}break;
 case U_RESET:if(r<2){if(r)resetSetup22();bShow(22);}break;
 }
 return 1;
}
