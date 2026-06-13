#ifndef DNSRELAY_ID_TABLE_H
#define DNSRELAY_ID_TABLE_H

#include "platform.h"

#include <stdint.h>

#define ID_TABLE_MAX_RECORDS 1024
#define ID_TABLE_TIMEOUT_MS 5000

/* 一条已经转发外部 DNS、正在等待响应的查询。 */
typedef struct PendingQuery {
    int used;
    uint16_t original_id;
    uint16_t relay_id;
    char domain[DNS_MAX_DOMAIN_LEN + 1];
    struct sockaddr_in client_addr;
    socklen_t client_len;
    uint64_t created_at_ms;
} PendingQuery;

/* ID 转换表。 */
typedef struct IdTable {
    PendingQuery entries[ID_TABLE_MAX_RECORDS];
    uint16_t next_relay_id;
} IdTable;

/* 初始化 ID 转换表。 */
void id_table_init(IdTable *table);

/* 新增一条待响应请求。 */
PendingQuery *id_table_add(IdTable *table, uint16_t original_id,
                           const char *domain,
                           const struct sockaddr_in *client_addr,
                           socklen_t client_len);

/* 根据 relay_id 查找待响应请求。 */
PendingQuery *id_table_find(IdTable *table, uint16_t relay_id);

/* 删除一条待响应请求。 */
void id_table_remove(PendingQuery *query);

/* 清理超时请求。 */
int id_table_expire(IdTable *table, uint64_t now_ms, int debug_level);

#endif
