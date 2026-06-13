#ifndef DNSRELAY_CONFIG_H
#define DNSRELAY_CONFIG_H

#include "platform.h"

/* 程序运行配置，由默认值和命令行参数共同决定。 */
typedef struct RelayConfig {
    int debug_level;
    char upstream_ip[DNS_MAX_IPV4_TEXT];
    char table_path[260];
    uint16_t listen_port;
} RelayConfig;

/* 设置默认配置。 */
void config_set_defaults(RelayConfig *config);

/* 解析命令行参数并覆盖默认配置。 */
int config_parse(RelayConfig *config, int argc, char **argv);

/* 打印命令行用法。 */
void config_print_usage(const char *program);

#endif
