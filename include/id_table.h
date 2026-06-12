#ifndef DNSRELAY_ID_TABLE_H
#define DNSRELAY_ID_TABLE_H

#include "platform.h"

#include <stdint.h>

#define ID_TABLE_MAX_RECORDS 1024
#define ID_TABLE_TIMEOUT_MS 5000

typedef struct PendingQuery {
    int used;
    uint16_t original_id;
    uint16_t relay_id;
    char domain[DNS_MAX_DOMAIN_LEN + 1];
    struct sockaddr_in client_addr;
    socklen_t client_len;
    uint64_t created_at_ms;
} PendingQuery;

typedef struct IdTable {
    PendingQuery entries[ID_TABLE_MAX_RECORDS];
    uint16_t next_relay_id;
} IdTable;

void id_table_init(IdTable *table);
PendingQuery *id_table_add(IdTable *table, uint16_t original_id,
                           const char *domain,
                           const struct sockaddr_in *client_addr,
                           socklen_t client_len);
PendingQuery *id_table_find(IdTable *table, uint16_t relay_id);
void id_table_remove(PendingQuery *query);
int id_table_expire(IdTable *table, uint64_t now_ms, int debug_level);

#endif
