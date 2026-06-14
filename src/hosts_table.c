#include "hosts_table.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* 域名统一转小写，方便做大小写不敏感的比较。 */
static void to_lower_ascii(char *text)
{
    while (*text != '\0') {
        *text = (char)tolower((unsigned char)*text);
        text++;
    }
}

/* 启动时读取 dnsrelay.txt，将 IP-域名记录加载到内存表。 */
int hosts_load(HostsTable *table, const char *path, int debug_level)
{
    FILE *fp;
    char ip[DNS_MAX_IPV4_TEXT];
    char domain[DNS_MAX_DOMAIN_LEN + 1];
    char line[512];
    int line_no = 0;

    memset(table, 0, sizeof(*table));
    fp = fopen(path, "r");
    if (fp == NULL) {
        perror(path);
        return -1;
    }
    //逐行读取文件，跳过注释和空行，解析 IP 和域名。记录超过表容量时报错退出。成功加载后打印记录数。
    while (fgets(line, sizeof(line), fp) != NULL) {
        line_no++;
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') {
            continue;
        }
        if (sscanf(line, "%15s %255s", ip, domain) != 2) {
            fprintf(stderr, "Skip invalid table line %d: %s", line_no, line);
            continue;
        }
        if (table->count >= HOSTS_MAX_RECORDS) {
            fprintf(stderr, "Host table is full, max=%d\n", HOSTS_MAX_RECORDS);
            fclose(fp);
            return -1;
        }

        strncpy(table->records[table->count].ipv4, ip,
                sizeof(table->records[table->count].ipv4) - 1);
        strncpy(table->records[table->count].domain, domain,
                sizeof(table->records[table->count].domain) - 1);
        to_lower_ascii(table->records[table->count].domain);
        if (debug_level >= 2) {
            printf("table: %s -> %s\n",
                   table->records[table->count].domain,
                   table->records[table->count].ipv4);
        }
        table->count++;
    }

    fclose(fp);
    printf("Loaded %zu records from %s\n", table->count, path);
    return 0;
}

/* 查询本地域名表，区分未命中、0.0.0.0 拦截、普通 IP 命中。 */
HostsLookupResult hosts_lookup(const HostsTable *table, const char *domain,
                               char *ipv4, size_t ipv4_size)
{
    char query[DNS_MAX_DOMAIN_LEN + 1];
    size_t i;

    strncpy(query, domain, sizeof(query) - 1);
    query[sizeof(query) - 1] = '\0';
    to_lower_ascii(query);

    for (i = 0; i < table->count; ++i) {
        if (strcmp(query, table->records[i].domain) == 0) {
            strncpy(ipv4, table->records[i].ipv4, ipv4_size - 1);
            ipv4[ipv4_size - 1] = '\0';
            if (strcmp(ipv4, "0.0.0.0") == 0) {
                return HOSTS_BLOCKED;
            }
            return HOSTS_FOUND;
        }
    }

    return HOSTS_NOT_FOUND;
}
