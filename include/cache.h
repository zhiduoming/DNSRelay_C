#ifndef DNSRELAY_CACHE_H
#define DNSRELAY_CACHE_H

#include "platform.h"

#include <stddef.h>
#include <stdint.h>

#define CACHE_MAX_RECORDS 256

typedef struct CacheRecord {
    char domain[DNS_MAX_DOMAIN_LEN + 1];
    char ipv4[DNS_MAX_IPV4_TEXT];
    uint64_t expires_at_ms;
} CacheRecord;

typedef struct DnsCache {
    CacheRecord records[CACHE_MAX_RECORDS];
    size_t next_replace;
} DnsCache;

void cache_init(DnsCache *cache);
int cache_lookup(DnsCache *cache, const char *domain, char *ipv4, size_t ipv4_size);
void cache_put(DnsCache *cache, const char *domain, const char *ipv4, uint32_t ttl);

#endif
