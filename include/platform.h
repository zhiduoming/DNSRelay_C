#ifndef DNSRELAY_PLATFORM_H
#define DNSRELAY_PLATFORM_H

#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET socket_t;
typedef int socklen_t;
#define CLOSE_SOCKET closesocket
#else
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
typedef int socket_t;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define CLOSE_SOCKET close
#endif

#include <stddef.h>
#include <stdint.h>

#define DNS_PORT 53
#define DNS_MAX_PACKET_SIZE 512
#define DNS_MAX_DOMAIN_LEN 255
#define DNS_MAX_LABEL_LEN 63
#define DNS_MAX_IPV4_TEXT 16

/* 初始化平台 socket 环境。 */
int platform_init(void);

/* 清理平台 socket 环境。 */
void platform_cleanup(void);

/* 获取当前毫秒时间。 */
uint64_t platform_now_ms(void);

/* 获取最近一次 socket 错误信息。 */
const char *platform_socket_error(void);

#endif
