#include "cache.h"

#include <ctype.h>
#include <string.h>

/* 域名统一转小写，避免大小写导致缓存不命中。 */
static void normalize_domain(const char *input, char *output, size_t output_size)
{
    size_t i;

    if (output_size == 0) {
        return;
    }
    for (i = 0; input[i] != '\0' && i + 1 < output_size; ++i) {
        output[i] = (char)tolower((unsigned char)input[i]);
    }
    output[i] = '\0';
}

/* 初始化缓存表。 */
void cache_init(DnsCache *cache)
{
    memset(cache, 0, sizeof(*cache));
}

/* 查询缓存；命中且未过期时返回 1，并写出 IPv4。 */
int cache_lookup(DnsCache *cache, const char *domain, char *ipv4, size_t ipv4_size)
{
    char query[DNS_MAX_DOMAIN_LEN + 1];
    uint64_t now = platform_now_ms();
    size_t i;

    normalize_domain(domain, query, sizeof(query));
    for (i = 0; i < CACHE_MAX_RECORDS; ++i) {
        if (cache->records[i].domain[0] == '\0') {
            continue;
        }
        if (cache->records[i].expires_at_ms <= now) {
            cache->records[i].domain[0] = '\0';
            continue;
        }
        if (strcmp(cache->records[i].domain, query) == 0) {
            strncpy(ipv4, cache->records[i].ipv4, ipv4_size - 1);
            ipv4[ipv4_size - 1] = '\0';
            return 1;
        }
    }
    return 0;
}

/* 写入外部 DNS 返回的 A 记录缓存，并按 TTL 设置过期时间。 */
void cache_put(DnsCache *cache, const char *domain, const char *ipv4, uint32_t ttl)
{
    char normalized[DNS_MAX_DOMAIN_LEN + 1];
    size_t i;
    size_t target = CACHE_MAX_RECORDS;
    uint64_t now = platform_now_ms();

    if (ttl == 0 || ipv4[0] == '\0') {
        return;
    }
    /* 有些测试网络会返回 1 秒 TTL，过短会导致缓存演示刚写入就过期。 */
    if (ttl < CACHE_MIN_TTL_SECONDS) {
        ttl = CACHE_MIN_TTL_SECONDS;
    }
    if (ttl > CACHE_MAX_TTL_SECONDS) {
        ttl = CACHE_MAX_TTL_SECONDS;
    }

    normalize_domain(domain, normalized, sizeof(normalized));
    for (i = 0; i < CACHE_MAX_RECORDS; ++i) {
        if (strcmp(cache->records[i].domain, normalized) == 0) {
            target = i;
            break;
        }
        if (target == CACHE_MAX_RECORDS && cache->records[i].domain[0] == '\0') {
            target = i;
        }
    }

    if (target == CACHE_MAX_RECORDS) {
        target = cache->next_replace;
        cache->next_replace = (cache->next_replace + 1) % CACHE_MAX_RECORDS;
    }

    strncpy(cache->records[target].domain, normalized,
            sizeof(cache->records[target].domain) - 1);
    cache->records[target].domain[sizeof(cache->records[target].domain) - 1] = '\0';
    strncpy(cache->records[target].ipv4, ipv4,
            sizeof(cache->records[target].ipv4) - 1);
    cache->records[target].ipv4[sizeof(cache->records[target].ipv4) - 1] = '\0';
    cache->records[target].expires_at_ms = now + (uint64_t)ttl * 1000u;
}
