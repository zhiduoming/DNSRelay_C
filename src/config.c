#include "config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 设置程序默认配置；命令行参数会在此基础上覆盖。 */
void config_set_defaults(RelayConfig *config)
{
    memset(config, 0, sizeof(*config));
    config->debug_level = 0;
    strncpy(config->upstream_ip, "202.106.0.20", sizeof(config->upstream_ip) - 1);
    strncpy(config->table_path, "dnsrelay.txt", sizeof(config->table_path) - 1);
    config->listen_port = DNS_PORT;
}

/* 打印命令行使用说明。 */
void config_print_usage(const char *program)
{
    printf("Usage: %s [-d | -dd] [dns-server-ipaddr] [filename]\n", program);
    printf("  -d      print query timeline\n");
    printf("  -dd     print query timeline and packet hex dump\n");
    printf("  -p N    listen on UDP port N, useful for local tests\n");
}

/* 解析 -d/-dd/-p、上游 DNS 和配置文件路径。 */
int config_parse(RelayConfig *config, int argc, char **argv)
{
    int positional = 0;
    int i;

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            config_print_usage(argv[0]);
            return 1;
        }
        if (strcmp(argv[i], "-d") == 0) {
            config->debug_level = 1;
            continue;
        }
        if (strcmp(argv[i], "-dd") == 0) {
            config->debug_level = 2;
            continue;
        }
        if (strcmp(argv[i], "-p") == 0 || strcmp(argv[i], "--port") == 0) {
            char *end = NULL;
            long port;
            if (i + 1 >= argc) {
                fprintf(stderr, "%s requires a port number\n", argv[i]);
                config_print_usage(argv[0]);
                return -1;
            }
            port = strtol(argv[++i], &end, 10);
            if (*end != '\0' || port < 1 || port > 65535) {
                fprintf(stderr, "Invalid port: %s\n", argv[i]);
                config_print_usage(argv[0]);
                return -1;
            }
            config->listen_port = (uint16_t)port;
            continue;
        }
        if (argv[i][0] == '-') {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            config_print_usage(argv[0]);
            return -1;
        }

        if (positional == 0) {
            strncpy(config->upstream_ip, argv[i], sizeof(config->upstream_ip) - 1);
            config->upstream_ip[sizeof(config->upstream_ip) - 1] = '\0';
        } else if (positional == 1) {
            strncpy(config->table_path, argv[i], sizeof(config->table_path) - 1);
            config->table_path[sizeof(config->table_path) - 1] = '\0';
        } else {
            fprintf(stderr, "Too many arguments: %s\n", argv[i]);
            config_print_usage(argv[0]);
            return -1;
        }
        positional++;
    }

    return 0;
}
