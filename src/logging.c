#include "logging.h"
#include "dns_protocol.h"

#include <stdio.h>
#include <time.h>

static int g_sequence = 0;

/* 输出当前时间，用于 -d/-dd 调试日志。 */
static void print_time(void)
{
    time_t now = time(NULL);
    struct tm *tm_now = localtime(&now);
    if (tm_now == NULL) {
        printf("unknown-time");
        return;
    }
    printf("%04d/%02d/%02d %02d:%02d:%02d",
           tm_now->tm_year + 1900,
           tm_now->tm_mon + 1,
           tm_now->tm_mday,
           tm_now->tm_hour,
           tm_now->tm_min,
           tm_now->tm_sec);
}

/* 按统一格式输出一次 DNS 查询/响应事件。 */
void log_query(int debug_level, const char *source, const char *action,
               const char *domain, const char *detail)
{
    if (debug_level < 1) {
        return;
    }

    printf("%d: ", ++g_sequence);
    print_time();
    printf("  %-8s  %-9s  %s", source, action, domain);
    if (detail != NULL && detail[0] != '\0') {
        printf("  %s", detail);
    }
    printf("\n");
}

/* -dd 模式下输出 DNS 报文十六进制内容。 */
void log_packet_if_verbose(int debug_level, const char *prefix,
                           const uint8_t *packet, size_t packet_len)
{
    if (debug_level >= 2) {
        dns_dump_packet(prefix, packet, packet_len);
    }
}
