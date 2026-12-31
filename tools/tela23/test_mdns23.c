// Checks the announcements on the loopback, with a client that only knows the protocol.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "mdns23.h"

static int query(uint8_t *q,const void *name,int n,int type,int class) {
    memset(q,0,12);q[5]=1;memcpy(q+12,name,(size_t)n);
    return put16_23(q,put16_23(q,12+n,type),class);
}
// Counts the records of a kind and checks that every name and length fits.
static int records(const uint8_t *p,int size,int want,int *data) {
    int at=12,found=0,left=p[6]<<8|p[7];
    assert(size>12 && p[2]==0x84);
    while(left--){
        uint8_t name[256];
        int n;
        assert((at=read_name23(p,size,at,name,sizeof name,&n))>0 && at+10<=size);
        const int type=p[at]<<8|p[at+1],len=p[at+8]<<8|p[at+9];
        at+=10;assert(at+len<=size);
        if(type==want){found++;*data=at;}
        at+=len;
    }
    assert(at==size);
    return found;
}
int main(void) {
    static const uint8_t instance[]="\012Jetta UI23\010_airplay\004_tcp\005local",service[]="\010_AirPlay\004_tcp\005local";
    uint8_t q[600],o[MDNS_PACKET];
    TXTRecordRef t;
    DNSServiceRef a,b,c;
    int at,n;
    TXTRecordCreate(&t,0,NULL);
    assert(!TXTRecordSetValue(&t,"sf",3,"0x4") && !TXTRecordSetValue(&t,"md",1,"1") && !TXTRecordSetValue(&t,"sf",4,"0x84"));
    assert(TXTRecordGetLength(&t)==13 && !memcmp(TXTRecordGetBytesPtr(&t),"\004md=1\007sf=0x84",13));

    mdns23.ip=htonl(INADDR_LOOPBACK);
    assert(!DNSServiceRegister(&a,0,0,"Jetta UI23","_airplay._tcp",NULL,NULL,htons(7000),TXTRecordGetLength(&t),TXTRecordGetBytesPtr(&t),NULL,NULL));
    assert(!DNSServiceRegister(&b,0,0,"0001@Jetta UI23","_raop._tcp",NULL,NULL,htons(7000),13,TXTRecordGetBytesPtr(&t),NULL,NULL));
    assert(DNSServiceRegister(&c,0,0,"x","_x._tcp",NULL,NULL,1,13,TXTRecordGetBytesPtr(&t),NULL,NULL) && !c);
    TXTRecordDeallocate(&t);

    assert(asked23(q,query(q,service,sizeof service,MDNS_PTR,1))==1);
    assert(asked23(q,query(q,service,sizeof service,MDNS_PTR,0x8001))==(1|1<<8));
    assert(asked23(q,query(q,instance,sizeof instance,MDNS_SRV,1))==1);
    assert(asked23(q,query(q,MDNS_HOST,sizeof MDNS_HOST,MDNS_A,1))==3);
    assert(asked23(q,query(q,MDNS_LIST,sizeof MDNS_LIST,MDNS_PTR,1))==3);
    assert(!asked23(q,query(q,MDNS_HOST,sizeof MDNS_HOST,28,1)) && !asked23(q,query(q,"\001x",3,MDNS_ANY,1)));
    n=query(q,service,sizeof service,MDNS_PTR,1);
    for(int cut=0;cut<n;cut++)assert(!asked23(q,cut));           // cut short
    q[2]=0x84;assert(!asked23(q,n));                              // an answer is not a question
    memset(q,0,sizeof q);q[5]=1;q[12]=0xc0;q[13]=12;assert(!asked23(q,18)); // a name that points at itself
    for(unsigned seed=1;seed<200000;seed++){                      // noise
        unsigned r=seed*2654435761u;
        for(int i=0;i<64;i++){r=r*1103515245u+12345;q[i]=(uint8_t)(r>>16);}
        q[2]=0;asked23(q,(int)(r>>20)%65);
    }

    n=announce23(a,o,120,1);
    assert(records(o,n,MDNS_PTR,&at)==2 && records(o,n,MDNS_TXT,&at)==1 && !memcmp(o+at,"\004md=1",5));
    assert(records(o,n,MDNS_A,&at)==1 && o[at]==127 && records(o,n,MDNS_SRV,&at)==1 && (o[at+4]<<8|o[at+5])==7000);

    // The same over a real socket, with a direct answer.
    struct sockaddr_in to={.sin_family=AF_INET,.sin_port=htons(5353)};
    struct pollfd p={.fd=socket(AF_INET,SOCK_DGRAM,0),.events=POLLIN};
    struct in_addr lo={.s_addr=htonl(INADDR_LOOPBACK)};
    to.sin_addr.s_addr=htonl(0xe00000fbu);
    setsockopt(p.fd,IPPROTO_IP,IP_MULTICAST_IF,&lo,sizeof lo);
    n=query(q,service,sizeof service,MDNS_PTR,0x8001);
    assert(sendto(p.fd,q,(size_t)n,0,(struct sockaddr *)&to,sizeof to)==n);
    assert(poll(&p,1,4000)==1 && (n=(int)recv(p.fd,o,sizeof o,0))>0 && records(o,n,MDNS_SRV,&at)==1);
    DNSServiceRefDeallocate(a);DNSServiceRefDeallocate(b);
    assert(mdns23.fd<0);
    puts("mdns23: names, questions and answers OK");
    return 0;
}
