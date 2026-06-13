#include "id_table.h"

#include <stdio.h>
#include <string.h>

/* 初始化 ID 转换表。 */
void id_table_init(IdTable *table)
{
    memset(table, 0, sizeof(*table));
    table->next_relay_id = 1;
}

/* 分配一个新的中继 ID，给发往外部 DNS 的请求使用。 */
static uint16_t next_id(IdTable *table)
{
    uint16_t value = table->next_relay_id++;
    if (table->next_relay_id == 0) {
        table->next_relay_id = 1;
    }
    return value;
}

/* 新增待响应请求，保存原 ID、新 ID、客户端地址和创建时间。 */
PendingQuery *id_table_add(IdTable *table, uint16_t original_id,
                           const char *domain,
                           const struct sockaddr_in *client_addr,
                           socklen_t client_len)
{
    size_t i;
    uint64_t now = platform_now_ms();

    for (i = 0; i < ID_TABLE_MAX_RECORDS; ++i) {
        if (!table->entries[i].used) {
            PendingQuery *entry = &table->entries[i];
            memset(entry, 0, sizeof(*entry));
            entry->used = 1;
            entry->original_id = original_id;
            entry->relay_id = next_id(table);
            strncpy(entry->domain, domain, sizeof(entry->domain) - 1);
            entry->client_addr = *client_addr;
            entry->client_len = client_len;
            entry->created_at_ms = now;
            return entry;
        }
    }
    return NULL;
}

/* 外部 DNS 响应回来时，根据 relay_id 找到原请求。 */
PendingQuery *id_table_find(IdTable *table, uint16_t relay_id)
{
    size_t i;

    for (i = 0; i < ID_TABLE_MAX_RECORDS; ++i) {
        if (table->entries[i].used && table->entries[i].relay_id == relay_id) {
            return &table->entries[i];
        }
    }
    return NULL;
}

/* 清除已完成或超时的待响应请求。 */
void id_table_remove(PendingQuery *query)
{
    if (query != NULL) {
        memset(query, 0, sizeof(*query));
    }
}

/* 清理等待超过 ID_TABLE_TIMEOUT_MS 的请求，处理 UDP 丢包/无响应。 */
int id_table_expire(IdTable *table, uint64_t now_ms, int debug_level)
{
    int expired = 0;
    size_t i;

    for (i = 0; i < ID_TABLE_MAX_RECORDS; ++i) {
        PendingQuery *entry = &table->entries[i];
        if (!entry->used) {
            continue;
        }
        //如果当前时间与请求创建时间的差值超过了预设的超时时间，则认为该请求已过期，需要从 ID 转换表中移除。
        if (now_ms - entry->created_at_ms >= ID_TABLE_TIMEOUT_MS) {
            if (debug_level >= 1) {
                printf("timeout: relay-id=%u domain=%s\n",
                       (unsigned int)entry->relay_id, entry->domain);
            }
            id_table_remove(entry);
            expired++;
        }
    }
    return expired;
}
