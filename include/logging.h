#ifndef DNSRELAY_LOGGING_H
#define DNSRELAY_LOGGING_H

#include "platform.h"

#include <stdint.h>

/* 输出一条查询流程日志。 */
void log_query(int debug_level, const char *source, const char *action,
               const char *domain, const char *detail);

/* -dd 模式下输出报文内容。 */
void log_packet_if_verbose(int debug_level, const char *prefix,
                           const uint8_t *packet, size_t packet_len);

#endif
