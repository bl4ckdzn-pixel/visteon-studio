// The part of the name-service interface that UxPlay uses, served by mdns23.h.
#pragma once
#include <stdint.h>
typedef struct mdns_name23 *DNSServiceRef;
typedef union { char PrivateData[16]; char *ForceNaturalAlignment; } TXTRecordRef;
typedef uint32_t DNSServiceFlags;
typedef int32_t DNSServiceErrorType;
typedef void (*DNSServiceRegisterReply)(DNSServiceRef,DNSServiceFlags,DNSServiceErrorType,const char *,
    const char *,const char *,void *);
DNSServiceErrorType DNSServiceRegister(DNSServiceRef *,DNSServiceFlags,uint32_t,const char *name,const char *type,
    const char *domain,const char *host,uint16_t port,uint16_t txt_len,const void *txt,DNSServiceRegisterReply,void *);
void DNSServiceRefDeallocate(DNSServiceRef);
void TXTRecordCreate(TXTRecordRef *,uint16_t,void *);
void TXTRecordDeallocate(TXTRecordRef *);
DNSServiceErrorType TXTRecordSetValue(TXTRecordRef *,const char *key,uint8_t,const void *value);
uint16_t TXTRecordGetLength(const TXTRecordRef *);
const void *TXTRecordGetBytesPtr(const TXTRecordRef *);
