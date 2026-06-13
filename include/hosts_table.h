#ifndef DNSRELAY_HOSTS_TABLE_H
#define DNSRELAY_HOSTS_TABLE_H

#include "platform.h"

#include <stddef.h>

#define HOSTS_MAX_RECORDS 4096

/* 本地域名表查询结果。 */
typedef enum HostsLookupResult {
    HOSTS_NOT_FOUND = 0,
    HOSTS_BLOCKED,
    HOSTS_FOUND
} HostsLookupResult;

/* dnsrelay.txt 中的一条 IP-域名记录。 */
typedef struct HostsRecord {
    char domain[DNS_MAX_DOMAIN_LEN + 1];
    char ipv4[DNS_MAX_IPV4_TEXT];
} HostsRecord;

/* 已加载到内存的本地域名表。 */
typedef struct HostsTable {
    HostsRecord records[HOSTS_MAX_RECORDS];
    size_t count;
} HostsTable;

/* 从文件加载本地域名表。 */
int hosts_load(HostsTable *table, const char *path, int debug_level);

/* 查询本地域名表。 */
HostsLookupResult hosts_lookup(const HostsTable *table, const char *domain,
                               char *ipv4, size_t ipv4_size);

#endif
