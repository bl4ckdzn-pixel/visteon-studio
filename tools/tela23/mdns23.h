// Announces the receiver on the bridge's network (multicast DNS, IPv4 only).
// The unit's mdnsd leaves at once on a kernel without IPv6, and 5532's has none.
#pragma once
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>
#include "names/dns_sd.h"

enum { MDNS_NAMES=2, MDNS_PACKET=1400, MDNS_A=1, MDNS_PTR=12, MDNS_TXT=16, MDNS_SRV=33, MDNS_ANY=255 };
#define MDNS_HOST "\012jetta-ui23\005local"
#define MDNS_LIST "\011_services\007_dns-sd\004_udp\005local"
typedef struct { uint8_t *data; uint16_t len; } txt23;
struct mdns_name23 {
    int used;
    uint8_t type[64],full[128];   // names in wire form, with the final zero
    int type_len,full_len;
    uint8_t txt[600];
    uint16_t txt_len,port;        // port in network order
};
static struct {
    struct mdns_name23 name[MDNS_NAMES];
    uint32_t ip;                  // network order
    int fd,running;
    pthread_t thread;
    pthread_mutex_t lock;
} mdns23={.fd=-1,.lock=PTHREAD_MUTEX_INITIALIZER};

static int label23(uint8_t *out,int at,int room,const char *s,int n) {
    if(n<1 || n>63 || at<0 || at+n+2>room)return -1;
    out[at]=(uint8_t)n;memcpy(out+at+1,s,(size_t)n);out[at+n+1]=0;
    return at+n+1;
}
// "_airplay._tcp" becomes labels, followed by "local".
static int type_name23(uint8_t *out,int at,int room,const char *type) {
    while(*type){
        const char *dot=strchr(type,'.');
        const int n=dot?(int)(dot-type):(int)strlen(type);
        if((at=label23(out,at,room,type,n))<0)return -1;
        type+=n+(dot!=NULL);
    }
    return label23(out,at,room,"local",5);
}
static int same_name23(const uint8_t *a,int n,const void *b,int m) {
    if(n!=m)return 0;
    for(int i=0;i<n;i++)if(a[i]!=((const uint8_t *)b)[i] && ((a[i]|32)!=(((const uint8_t *)b)[i]|32) || (a[i]|32)<'a' || (a[i]|32)>'z'))return 0;
    return 1;
}
// Expands a possibly compressed name. Returns where the next field starts, or -1.
static int read_name23(const uint8_t *p,int size,int at,uint8_t *out,int room,int *len) {
    int end=-1,n=0;
    for(int hops=0;hops<40;hops++){
        if(at>=size)return -1;
        const int c=p[at];
        if((c&0xc0)==0xc0){
            if(at+1>=size)return -1;
            if(end<0)end=at+2;
            at=(c&0x3f)<<8|p[at+1];
        }else if(c&0xc0)return -1;
        else{
            if(at+1+c>size || n+1+c>room)return -1;
            memcpy(out+n,p+at,(size_t)c+1);n+=c+1;at+=c+1;
            if(!c){*len=n;return end<0?at:end;}
        }
    }
    return -1;
}
static int put16_23(uint8_t *o,int at,int v) { o[at]=(uint8_t)(v>>8);o[at+1]=(uint8_t)v;return at+2; }
static int record23(uint8_t *o,int at,const void *name,int n,int type,int own,uint32_t ttl,const void *data,int size) {
    if(at<0 || at+n+10+size>MDNS_PACKET)return -1;
    memcpy(o+at,name,(size_t)n);at+=n;
    at=put16_23(o,at,type);at=put16_23(o,at,own?0x8001:1);
    at=put16_23(o,at,(int)(ttl>>16));at=put16_23(o,at,(int)(ttl&0xffff));at=put16_23(o,at,size);
    memcpy(o+at,data,(size_t)size);
    return at+size;
}
// Everything a telephone needs about one service. The unasked-for part saves it a second question.
static int announce23(const struct mdns_name23 *s,uint8_t *o,uint32_t ttl,int list) {
    uint8_t srv[6+sizeof MDNS_HOST]={0};
    int at=12,n=0;
    memset(o,0,12);
    memcpy(srv+4,&s->port,2);memcpy(srv+6,MDNS_HOST,sizeof MDNS_HOST);
    if(list){at=record23(o,at,MDNS_LIST,sizeof MDNS_LIST,MDNS_PTR,0,ttl,s->type,s->type_len);n++;}
    at=record23(o,at,s->type,s->type_len,MDNS_PTR,0,ttl,s->full,s->full_len);
    at=record23(o,at,s->full,s->full_len,MDNS_SRV,1,ttl,srv,sizeof srv);
    at=record23(o,at,s->full,s->full_len,MDNS_TXT,1,ttl,s->txt,s->txt_len);
    at=record23(o,at,MDNS_HOST,sizeof MDNS_HOST,MDNS_A,1,ttl,&mdns23.ip,4);
    o[2]=0x84;o[7]=(uint8_t)(n+4);
    return at;
}
// Which services a query asks about, one bit each; bit 8 asks for a direct answer.
static int asked23(const uint8_t *p,int size) {
    int hit=0,at=12;
    if(size<12 || p[2]&0x80)return 0;
    for(int q=p[4]<<8|p[5];q>0;q--){
        uint8_t name[256];
        int n;
        if((at=read_name23(p,size,at,name,sizeof name,&n))<0 || at+4>size)break;
        const int type=p[at]<<8|p[at+1],direct=p[at+2]&0x80;
        int here=0;
        at+=4;
        for(int i=0;i<MDNS_NAMES;i++){
            const struct mdns_name23 *s=&mdns23.name[i];
            if(!s->used)continue;
            const int any=type==MDNS_ANY;
            if((any || type==MDNS_PTR) && (same_name23(name,n,s->type,s->type_len) || same_name23(name,n,MDNS_LIST,sizeof MDNS_LIST)))here|=1<<i;
            if((any || type==MDNS_SRV || type==MDNS_TXT) && same_name23(name,n,s->full,s->full_len))here|=1<<i;
            if((any || type==MDNS_A) && same_name23(name,n,MDNS_HOST,sizeof MDNS_HOST))here|=1<<i;
        }
        if(here && direct)here|=1<<8;
        hit|=here;
    }
    return hit;
}
static void send_names23(int which,uint32_t ttl,const struct sockaddr_in *to) {
    struct sockaddr_in all={.sin_family=AF_INET,.sin_port=htons(5353)};
    uint8_t o[MDNS_PACKET];
    all.sin_addr.s_addr=htonl(0xe00000fbu);
    for(int i=0;i<MDNS_NAMES;i++)if(which>>i&1 && mdns23.name[i].used){
        const int n=announce23(&mdns23.name[i],o,ttl,1);
        if(n>0)sendto(mdns23.fd,o,(size_t)n,0,(const struct sockaddr *)(to?to:&all),sizeof all);
    }
}
static void *mdns_loop23(void *unused) {
    int greet=3;
    (void)unused;
    while(__atomic_load_n(&mdns23.running,__ATOMIC_ACQUIRE)){
        struct pollfd p={.fd=mdns23.fd,.events=POLLIN};
        const int ready=poll(&p,1,1000);
        pthread_mutex_lock(&mdns23.lock);
        if(greet>0 && ready<=0){greet--;send_names23(3,120,NULL);}
        if(ready>0){
            uint8_t in[2048];
            struct sockaddr_in from;
            socklen_t len=sizeof from;
            const int n=(int)recvfrom(mdns23.fd,in,sizeof in,0,(struct sockaddr *)&from,&len);
            const int hit=n>0?asked23(in,n):0;
            if(hit&0xff){
                send_names23(hit&0xff,120,NULL);
                if(hit>>8)send_names23(hit&0xff,120,&from);
            }
        }
        pthread_mutex_unlock(&mdns23.lock);
    }
    return NULL;
}
static int mdns_open23(void) {
    struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(5353)};
    struct ip_mreq m;
    const int on=1;
    const uint8_t ttl=255,loop=1;
    if(mdns23.fd>=0)return 0;
    const int fd=socket(AF_INET,SOCK_DGRAM,0);
    if(fd<0)return -1;
    m.imr_multiaddr.s_addr=htonl(0xe00000fbu);m.imr_interface.s_addr=mdns23.ip;
    setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&on,sizeof on);
#ifdef SO_REUSEPORT
    setsockopt(fd,SOL_SOCKET,SO_REUSEPORT,&on,sizeof on); // refused by 3.0, where SO_REUSEADDR is enough
#endif
    if(bind(fd,(struct sockaddr *)&a,sizeof a) || setsockopt(fd,IPPROTO_IP,IP_ADD_MEMBERSHIP,&m,sizeof m) ||
       setsockopt(fd,IPPROTO_IP,IP_MULTICAST_IF,&m.imr_interface,sizeof m.imr_interface)){close(fd);return -1;}
    setsockopt(fd,IPPROTO_IP,IP_MULTICAST_TTL,&ttl,sizeof ttl);
    setsockopt(fd,IPPROTO_IP,IP_MULTICAST_LOOP,&loop,sizeof loop);
    mdns23.fd=fd;mdns23.running=1;
    if(pthread_create(&mdns23.thread,NULL,mdns_loop23,NULL)){close(fd);mdns23.fd=-1;mdns23.running=0;return -1;}
    return 0;
}

// ---- the interface UxPlay calls ----
DNSServiceErrorType DNSServiceRegister(DNSServiceRef *ref,DNSServiceFlags flags,uint32_t card,const char *name,
        const char *type,const char *domain,const char *host,uint16_t port,uint16_t txt_len,const void *txt,
        DNSServiceRegisterReply reply,void *context) {
    struct mdns_name23 *s=NULL;
    int error=-65537;
    (void)flags;(void)card;(void)domain;(void)host;(void)reply;(void)context;
    pthread_mutex_lock(&mdns23.lock);
    for(int i=0;i<MDNS_NAMES && !s;i++)if(!mdns23.name[i].used)s=&mdns23.name[i];
    if(s && txt_len<=sizeof s->txt){
        int at=type_name23(s->type,0,sizeof s->type,type);
        s->type_len=at+1;
        at=at<0?-1:label23(s->full,0,sizeof s->full,name,(int)strlen(name));
        if(at>0 && at+s->type_len<=(int)sizeof s->full){
            memcpy(s->full+at,s->type,(size_t)s->type_len);s->full_len=at+s->type_len;
            memcpy(s->txt,txt,txt_len);s->txt_len=txt_len;s->port=port;
            s->used=1;error=0;
        }
    }
    if(!error && mdns_open23()){s->used=0;error=-65563;}
    pthread_mutex_unlock(&mdns23.lock);
    if(ref)*ref=error?NULL:s;
    return error;
}
void DNSServiceRefDeallocate(DNSServiceRef s) {
    int left=0;
    if(!s)return;
    pthread_mutex_lock(&mdns23.lock);
    if(mdns23.fd>=0)send_names23(1<<(s-mdns23.name),0,NULL); // says goodbye
    s->used=0;
    for(int i=0;i<MDNS_NAMES;i++)left|=mdns23.name[i].used;
    pthread_mutex_unlock(&mdns23.lock);
    if(!left && mdns23.fd>=0){
        __atomic_store_n(&mdns23.running,0,__ATOMIC_RELEASE);
        pthread_join(mdns23.thread,NULL);
        close(mdns23.fd);mdns23.fd=-1;
    }
}
void TXTRecordCreate(TXTRecordRef *r,uint16_t size,void *buffer) { (void)size;(void)buffer;memset(r,0,sizeof *r); }
void TXTRecordDeallocate(TXTRecordRef *r) { txt23 t;memcpy(&t,r,sizeof t);free(t.data);memset(r,0,sizeof *r); }
DNSServiceErrorType TXTRecordSetValue(TXTRecordRef *r,const char *key,uint8_t size,const void *value) {
    const int k=(int)strlen(key),n=k+1+size;
    txt23 t;
    memcpy(&t,r,sizeof t);
    if(k<1 || n>255)return -65540;
    for(int at=0;at<t.len;at+=t.data[at]+1){ // the same key again replaces the first
        const int old=t.data[at]+1;
        if(old>k+1 && t.data[at+1+k]=='=' && !strncasecmp((const char *)t.data+at+1,key,(size_t)k)){
            memmove(t.data+at,t.data+at+old,(size_t)(t.len-at-old));t.len=(uint16_t)(t.len-old);
            break;
        }
    }
    uint8_t *more=realloc(t.data,(size_t)t.len+n+1);
    if(!more){memcpy(r,&t,sizeof t);return -65539;}
    t.data=more;
    t.data[t.len]=(uint8_t)n;memcpy(t.data+t.len+1,key,(size_t)k);t.data[t.len+1+k]='=';
    memcpy(t.data+t.len+2+k,value,size);
    t.len=(uint16_t)(t.len+n+1);
    memcpy(r,&t,sizeof t);
    return 0;
}
uint16_t TXTRecordGetLength(const TXTRecordRef *r) { txt23 t;memcpy(&t,r,sizeof t);return t.len; }
const void *TXTRecordGetBytesPtr(const TXTRecordRef *r) { txt23 t;memcpy(&t,r,sizeof t);return t.data; }
