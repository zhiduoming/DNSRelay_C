#ifndef DNSRELAY_CACHE_H
#define DNSRELAY_CACHE_H

#include "platform.h"

#include <stddef.h>
#include <stdint.h>

#define CACHE_MAX_RECORDS 256
#define CACHE_MIN_TTL_SECONDS 60u
#define CACHE_MAX_TTL_SECONDS 86400u

/* 一条 DNS A 记录缓存。 */
typedef struct CacheRecord {
    char domain[DNS_MAX_DOMAIN_LEN + 1];
    char ipv4[DNS_MAX_IPV4_TEXT];
    uint64_t expires_at_ms;
} CacheRecord;

/* DNS 缓存表。 */
typedef struct DnsCache {
    CacheRecord records[CACHE_MAX_RECORDS];
    size_t next_replace;
} DnsCache;

/* 初始化缓存表。 */
void cache_init(DnsCache *cache);

/* 查询缓存；命中返回 1，未命中返回 0。 */
int cache_lookup(DnsCache *cache, const char *domain, char *ipv4, size_t ipv4_size);

/* 写入一条带 TTL 的 A 记录缓存。 */
void cache_put(DnsCache *cache, const char *domain, const char *ipv4, uint32_t ttl);

#endif
