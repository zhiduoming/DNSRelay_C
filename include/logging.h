#ifndef DNSRELAY_LOGGING_H
#define DNSRELAY_LOGGING_H

#include "platform.h"

#include <stdint.h>

void log_query(int debug_level, const char *source, const char *action,
               const char *domain, const char *detail);
void log_packet_if_verbose(int debug_level, const char *prefix,
                           const uint8_t *packet, size_t packet_len);

#endif
