// The same compact preference record works in the WebAssembly simulator and
// in the QEMU command line. Never interpret a display name as a format string.
static int dpMainPanel,dpSlots[2]={0,3},dpEditingGreeting;
static char dpDriver[17];
static const char *dpPersonalData(void){
 static char value[21];
 value[0]='0'+dpMainPanel;value[1]='0'+dpSlots[0];value[2]='0'+dpSlots[1];value[3]='0'+splash;
 int i=0;
 for(;dpDriver[i];i++)value[i+4]=dpDriver[i]==' '?'_':dpDriver[i];
 value[i+4]=0;
 return value;
}
static int dpPersonalRead(const char *s){
 if(!s)return 0;
 size_t n=strlen(s);
 if(n<4||n>20||s[0]<'0'||s[0]>'3'||s[1]<'0'||s[1]>'6'||s[2]<'0'||s[2]>'6'||
    s[1]==s[2]||s[3]<'0'||s[3]>'6'||strspn(s+4,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=n-4)return 0;
 dpMainPanel=s[0]-'0';dpSlots[0]=s[1]-'0';dpSlots[1]=s[2]-'0';splash=s[3]-'0';
 for(size_t i=4;i<n;i++)dpDriver[i-4]=s[i]=='_'?' ':s[i];
 dpDriver[n-4]=0;
 return 1;
}
static void dpPersonalSave(void){
 fprintf(stderr,"VST-B8: PERSONAL %s\n",dpPersonalData());
}
