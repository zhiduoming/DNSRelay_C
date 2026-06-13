#ifndef DNSRELAY_RELAY_H
#define DNSRELAY_RELAY_H

#include "config.h"

/* 启动 DNS 中继服务器主循环。 */
int relay_run(const RelayConfig *config);

#endif
