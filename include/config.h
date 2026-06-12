#ifndef DNSRELAY_CONFIG_H
#define DNSRELAY_CONFIG_H

#include "platform.h"

typedef struct RelayConfig {
    int debug_level;
    char upstream_ip[DNS_MAX_IPV4_TEXT];
    char table_path[260];
    uint16_t listen_port;
} RelayConfig;

void config_set_defaults(RelayConfig *config);
int config_parse(RelayConfig *config, int argc, char **argv);
void config_print_usage(const char *program);

#endif
