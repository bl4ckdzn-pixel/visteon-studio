/* Narrow reader of already delivered EXLAP Dat elements. No socket,
 * request, session management or access to any credentials. */
#ifndef JETTA_EXLAP23_H
#define JETTA_EXLAP23_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "climate23_types.h"
#ifdef __arm__
// The 5532 image supplies libexpat.so.0 without its development headers.
typedef struct XML_ParserStruct *XML_Parser;
extern XML_Parser XML_ParserCreate(const char *);
extern void XML_ParserFree(XML_Parser);
extern void XML_SetUserData(XML_Parser,void *);
extern void XML_SetElementHandler(XML_Parser,void (*)(void *,const char *,const char **),
                                 void (*)(void *,const char *));
extern void XML_SetCharacterDataHandler(XML_Parser,void (*)(void *,const char *,int));
extern int XML_Parse(XML_Parser,const char *,int,int);
#else
#include <expat.h>
#endif

enum ex_item23 { EX_KW, EX_NM, EX_BAR, EX_PERCENT, EX_COOLANT, EX_REFUEL,
                 EX_LEFT, EX_RIGHT, EX_COUNT };
static const char *const ex_names23[EX_COUNT]={
    "currentOutputPower","currentTorque","absChargingAirPressure","relChargingAirPressure",
    "coolantTemperature","cycleConsumptionPrimary","seatHeater_zone1","seatHeater_zone2"
};

struct ex_sample23 {uint64_t time; double value; int seen,valid;};
struct ex_data23 {struct ex_sample23 field[EX_COUNT];};
static inline int ex_fresh23(const struct ex_sample23 *s,int field,uint64_t now) {
    unsigned ttl=field==EX_REFUEL?10000:field==EX_COOLANT?3000:field>=EX_LEFT?2500:1000;
    return s->valid && now>=s->time && now-s->time<ttl;
}
struct ex_parse23 {
    int depth,failed,unavailable,id,children;
    char value[24],state[24],unit[24];
};
static inline int ex_decimal23(const char *s,double *out) {
    // Locale-independent decimal. No whitespace, exponents, NaN or infinity.
    int sign=1;
    if(*s=='-'){sign=-1;s++;}
    // Some EXLAP units emit fractions like .9 without a leading zero.
    if((*s<'0' || *s>'9') && *s!='.')return 0;
    double v=0;
    while(*s>='0' && *s<='9') {
        v=10*v+(*s++-'0');
        if(v>10000)return 0;
    }
    if(*s=='.'){
        double scale=1;
        s++;
        if(*s<'0' || *s>'9')return 0;
        while(*s>='0' && *s<='9') {
            scale*=10;
            v+=(*s++-'0')/scale;
        }
    }
    *out=v*sign;
    return !*s;
}
static inline const char *ex_attr23(const char **a,const char *key) {
    for(;*a;a+=2)if(!strcmp(a[0],key))return a[1];
    return NULL;
}
static void ex_start23(void *ctx,const char *tag,const char **a) {
    struct ex_parse23 *p=ctx;
    if(++p->depth>2 || p->failed){p->failed=1;return;}
    if(p->depth==1){
        const char *url=ex_attr23(a,"url");
        if(strcmp(tag,"Dat") || !url || a[2]){p->failed=1;return;}
        for(int i=0;i<EX_COUNT;i++)if(!strcmp(url,ex_names23[i])){p->id=i;return;}
        p->failed=1;return;
    }
    const char *name=ex_attr23(a,"name"),*val=ex_attr23(a,"val"),*status=ex_attr23(a,"state");
    if(!name || ++p->children>3){p->failed=1;return;}
    for(const char **b=a;*b;b+=2)if(strcmp(*b,"name") && strcmp(*b,"val") &&
       strcmp(*b,"state") && strcmp(*b,"msg")){p->failed=1;return;}
    const char *key=p->id==EX_COOLANT?"temperature":p->id==EX_REFUEL?"value":
                    p->id>=EX_LEFT?"level":ex_names23[p->id];
    char *dest=NULL;
    if(!strcmp(tag,p->id==EX_PERCENT?"Rel":"Abs") && !strcmp(key,name))dest=p->value;
    if(!strcmp(tag,"Enm") && !strcmp(name,"state"))dest=p->state;
    if(!strcmp(tag,"Enm") && !strcmp(name,"unit"))dest=p->unit;
    if(!dest || *dest){p->failed=1;return;}
    if((status && strcmp(status,"valid")) || ex_attr23(a,"msg"))p->unavailable=1;
    if(!val || !*val || strlen(val)>=sizeof p->value){p->unavailable=1;return;}
    memcpy(dest,val,strlen(val)+1);
}
static void ex_end23(void *ctx,const char *tag) {
    (void)tag;
    ((struct ex_parse23 *)ctx)->depth--;
}
static void ex_space23(void *ctx,const char *s,int size) {
    for(int i=0;i<size;i++)if(!strchr(" \r\n\t",s[i]))((struct ex_parse23 *)ctx)->failed=1;
}
static inline int ex_read23(struct ex_parse23 *p,const char *xml,size_t n) {
    if(!xml || !n || n>512)return 0;
    // Only a single short element, never a document or an entity reference.
    for(size_t i=0;i<n;i++)if(!xml[i] || xml[i]=='&' || xml[i]=='!' || xml[i]=='?')return 0;
    *p=(struct ex_parse23){.id=-1};
    XML_Parser parser=XML_ParserCreate("UTF-8");
    if(!parser)return 0;
    XML_SetUserData(parser,p);
    XML_SetElementHandler(parser,ex_start23,ex_end23);
    XML_SetCharacterDataHandler(parser,ex_space23);
    int ok=XML_Parse(parser,xml,(int)n,1);
    XML_ParserFree(parser);
    return ok && !p->failed && !p->depth && p->id>=0 && p->children;
}
static inline int ex_value23(const struct ex_parse23 *p,double *v) {
    if(p->unavailable || !ex_decimal23(p->value,v))return 0;
    if(p->id>=EX_LEFT) {
        // Require decoded, per-seat calibration before displaying this code.
        return !*p->unit && (!strcmp(p->state,"off") || !strcmp(p->state,"on") ||
                !strcmp(p->state,"manual") || !strcmp(p->state,"automatic")) &&
                *v>=0 && *v<255 && *v==(int)*v;
    }
    if(p->id==EX_REFUEL || p->id==EX_COOLANT) {
        if(strcmp(p->state,"valid"))return 0;
        if(p->id==EX_COOLANT)return !strcmp(p->unit,"°C") && *v>=-40 && *v<=160;
        if(*v<0 || *v>409.3)return 0;
        if(!strcmp(p->unit,"l/100km") && *v>0)*v=100. / *v;
        else if(strcmp(p->unit,"km/l"))return 0;
        return *v<=999.9;
    }
    if((*p->state && strcmp(p->state,"valid")) || *p->unit)return 0;
    switch(p->id){
    case EX_KW:return *v>=0 && *v<=1227;
    case EX_NM:return *v>=-1527 && *v<=1527;
    case EX_BAR:return *v>0 && *v<=5.1;
    case EX_PERCENT:return *v>=0 && *v<=100;
    default:return 0;
    }
}
#endif
