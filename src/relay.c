#include "relay.h"

#include "cache.h"
#include "dns_protocol.h"
#include "hosts_table.h"
#include "id_table.h"
#include "logging.h"

#include <stdio.h>
#include <string.h>

typedef struct RelayRuntime {
    socket_t sock;
    struct sockaddr_in upstream;
    HostsTable hosts;
    DnsCache cache;
    IdTable ids;
    RelayConfig config;
} RelayRuntime;

/* 判断收到的 UDP 包是否来自配置的外部 DNS 服务器。 */
static int sockaddr_equal_dns_server(const struct sockaddr_in *addr,
                                     const struct sockaddr_in *upstream)
{
    return addr->sin_family == upstream->sin_family &&
           addr->sin_port == upstream->sin_port &&
           addr->sin_addr.s_addr == upstream->sin_addr.s_addr;
}

/* 将客户端 IPv4 地址转换成可打印字符串，供日志使用。 */
static const char *addr_to_text(const struct sockaddr_in *addr,
                                char *buffer, size_t buffer_size)
{
    const char *text = inet_ntop(AF_INET, &addr->sin_addr, buffer, (socklen_t)buffer_size);
    return text != NULL ? text : "unknown";
}

/* 发送一个 DNS UDP 报文，并检查是否完整发送。 */
static int send_packet(socket_t sock, const uint8_t *packet, size_t packet_len,
                       const struct sockaddr_in *addr, socklen_t addr_len)
{
    int sent = sendto(sock, (const char *)packet, (int)packet_len, 0,
                      (const struct sockaddr *)addr, addr_len);
    return sent == (int)packet_len ? 0 : -1;
}

/* 处理客户端查询：本地表、缓存、外部转发三条路径都在这里分流。 */
static void handle_local_query(RelayRuntime *runtime,
                               const uint8_t *packet, size_t packet_len,
                               const struct sockaddr_in *client_addr,
                               socklen_t client_len)
{
    DnsQuestion question;
    DnsHeader header;
    HostsLookupResult lookup;
    char ip[DNS_MAX_IPV4_TEXT];
    uint8_t response[DNS_MAX_PACKET_SIZE];
    uint8_t forwarded[DNS_MAX_PACKET_SIZE];
    size_t response_len = 0;
    PendingQuery *pending;
    char client_text[64];
    //解析 DNS 请求，得到查询的域名和类型。失败则直接丢弃。
    if (dns_read_header(packet, packet_len, &header) != 0 ||
        dns_parse_question(packet, packet_len, &question) != 0) {
        return;
    }
    //将客户端地址转换成文本，供后续日志使用。
    addr_to_text(client_addr, client_text, sizeof(client_text));
    
    //如果查询类型不是 A 记录，先查表和缓存，如果都没命中再转发给外部 DNS 处理。
    if (question.qtype != DNS_TYPE_A || question.qclass != DNS_CLASS_IN) {
        pending = id_table_add(&runtime->ids, header.id, question.qname,
                               client_addr, client_len);

        //如果 ID 转换表已满，无法添加新请求，则记录日志并丢弃该查询。
        if (pending == NULL) {
            log_query(runtime->config.debug_level, client_text, "drop",
                      question.qname, "id table full");
            return;
        }
        //将客户端请求原封不动地转发给外部 DNS 服务器，但要替换 DNS 报头中的 ID 字段为中继 ID，以便后续匹配响应。
        memcpy(forwarded, packet, packet_len);
        dns_write_u16(forwarded, 0, pending->relay_id);
        if (send_packet(runtime->sock, forwarded, packet_len,
                        &runtime->upstream, sizeof(runtime->upstream)) != 0) {
            id_table_remove(pending);
            log_query(runtime->config.debug_level, client_text, "send-fail",
                      question.qname, platform_socket_error());
            return;
        }
        log_query(runtime->config.debug_level, client_text, "forward",
                  question.qname, "non-A query");
        log_packet_if_verbose(runtime->config.debug_level, "forward", forwarded, packet_len);
        return;
    }

    //对于 A 记录查询，先查本地域名表，区分未命中、0.0.0.0 拦截、普通 IP 命中。
    lookup = hosts_lookup(&runtime->hosts, question.qname, ip, sizeof(ip));

    //如果本地域名表命中但 IP 是 0.0.0.0，则返回 NXDOMAIN 响应。
    if (lookup == HOSTS_BLOCKED) {
        if (dns_build_nxdomain_response(packet, packet_len, response, &response_len) == 0 &&
            send_packet(runtime->sock, response, response_len, client_addr, client_len) == 0) {
            log_query(runtime->config.debug_level, client_text, "block",
                      question.qname, "NXDOMAIN");
            log_packet_if_verbose(runtime->config.debug_level, "blocked-response",
                                  response, response_len);
        }
        return;
    }

    //如果本地域名表命中，直接构造响应发回客户端，不用转发给外部 DNS。
    if (lookup == HOSTS_FOUND) {
        if (dns_build_a_response(packet, packet_len, ip, 120, response, &response_len) == 0 &&
            send_packet(runtime->sock, response, response_len, client_addr, client_len) == 0) {
            log_query(runtime->config.debug_level, client_text, "local-hit",
                      question.qname, ip);
            log_packet_if_verbose(runtime->config.debug_level, "local-response",
                                  response, response_len);
        }
        return;
    }

    //如果本地域名表未命中，再查缓存，命中则直接响应客户端，不用转发给外部 DNS。
    if (cache_lookup(&runtime->cache, question.qname, ip, sizeof(ip))) {
        if (dns_build_a_response(packet, packet_len, ip, 120, response, &response_len) == 0 &&
            send_packet(runtime->sock, response, response_len, client_addr, client_len) == 0) {
            log_query(runtime->config.debug_level, client_text, "cache-hit",
                      question.qname, ip);
            log_packet_if_verbose(runtime->config.debug_level, "cache-response",
                                  response, response_len);
        }
        return;
    }

    //如果本地域名表和缓存都未命中，则添加一个待响应请求到 ID 转换表，并转发查询给外部 DNS 服务器。
    pending = id_table_add(&runtime->ids, header.id, question.qname,
                           client_addr, client_len);
    if (pending == NULL) {
        log_query(runtime->config.debug_level, client_text, "drop",
                  question.qname, "id table full");
        return;
    }

    memcpy(forwarded, packet, packet_len);
    /* 关键：转发外部 DNS 前，将客户端原始 ID 替换为 relay_id。 */
    dns_write_u16(forwarded, 0, pending->relay_id);
    if (send_packet(runtime->sock, forwarded, packet_len,
                    &runtime->upstream, sizeof(runtime->upstream)) != 0) {
        id_table_remove(pending);
        log_query(runtime->config.debug_level, client_text, "send-fail",
                  question.qname, platform_socket_error());
        return;
    }

    log_query(runtime->config.debug_level, client_text, "forward",
              question.qname, runtime->config.upstream_ip);
    log_packet_if_verbose(runtime->config.debug_level, "forward", forwarded, packet_len);
}

/* 处理外部 DNS 响应：查 ID 表、恢复原 ID、发回原客户端。 */
static void handle_upstream_response(RelayRuntime *runtime,
                                     uint8_t *packet, size_t packet_len)
{
    DnsHeader header;
    PendingQuery *pending;
    char domain[DNS_MAX_DOMAIN_LEN + 1];
    char ip[DNS_MAX_IPV4_TEXT];
    uint32_t ttl = 0;
    //
    if (dns_read_header(packet, packet_len, &header) != 0) {
        return;
    }
    //根据响应报文中的 ID 字段，在 ID 转换表中找到对应的原请求，获取原客户端地址和查询域名等信息。如果找不到，说明可能是过期的响应或未记录的请求，直接丢弃并记录日志。
    pending = id_table_find(&runtime->ids, header.id);
    if (pending == NULL) {
        log_query(runtime->config.debug_level, "upstream", "late-drop",
                  "-", "unknown or timed-out id");
        return;
    }

    /* 关键：回客户端前恢复 original_id，否则客户端无法匹配响应。 */
    dns_write_u16(packet, 0, pending->original_id);
    if (send_packet(runtime->sock, packet, packet_len,
                    &pending->client_addr, pending->client_len) != 0) {
        log_query(runtime->config.debug_level, "upstream", "send-fail",
                  pending->domain, platform_socket_error());
        id_table_remove(pending);
        return;
    }
    //如果响应中包含 A 记录，则将该记录添加到缓存中，供后续查询使用。
    if (dns_extract_first_a_record(packet, packet_len, domain, sizeof(domain),
                                   ip, sizeof(ip), &ttl) == 0) {
        cache_put(&runtime->cache, domain, ip, ttl);
    }

    log_query(runtime->config.debug_level, "upstream", "reply",
              pending->domain, "client response sent");
    log_packet_if_verbose(runtime->config.debug_level, "upstream-response",
                          packet, packet_len);
    id_table_remove(pending);
}

/* 初始化运行时状态：加载表、创建 socket、绑定本地端口、设置上游 DNS。 */
static int init_runtime(RelayRuntime *runtime, const RelayConfig *config)
{
    int reuse = 1;
    struct sockaddr_in local_addr;

    memset(runtime, 0, sizeof(*runtime));
    runtime->config = *config;
    cache_init(&runtime->cache);
    id_table_init(&runtime->ids);

    if (hosts_load(&runtime->hosts, config->table_path, config->debug_level) != 0) {
        return -1;
    }

    runtime->sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (runtime->sock == INVALID_SOCKET) {
        fprintf(stderr, "socket failed: %s\n", platform_socket_error());
        return -1;
    }

    setsockopt(runtime->sock, SOL_SOCKET, SO_REUSEADDR,
               (const char *)&reuse, sizeof(reuse));

    memset(&local_addr, 0, sizeof(local_addr));
    local_addr.sin_family = AF_INET;
    local_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    local_addr.sin_port = htons(config->listen_port);
    if (bind(runtime->sock, (const struct sockaddr *)&local_addr,
             sizeof(local_addr)) == SOCKET_ERROR) {
        fprintf(stderr, "bind 0.0.0.0:%u failed: %s\n",
                (unsigned int)config->listen_port, platform_socket_error());
        CLOSE_SOCKET(runtime->sock);
        return -1;
    }
    //设置上游 DNS 服务器地址结构，后续转发查询时使用。inet_pton 解析文本 IP，失败则报错退出。
    memset(&runtime->upstream, 0, sizeof(runtime->upstream));
    runtime->upstream.sin_family = AF_INET;
    runtime->upstream.sin_port = htons(DNS_PORT);
    if (inet_pton(AF_INET, config->upstream_ip, &runtime->upstream.sin_addr) != 1) {
        fprintf(stderr, "invalid upstream DNS server: %s\n", config->upstream_ip);
        CLOSE_SOCKET(runtime->sock);
        return -1;
    }

    return 0;
}

/* DNS 中继主循环：select 等待报文，并按来源分派给客户端/上游处理函数。 */
int relay_run(const RelayConfig *config)
{
    //运行时状态结构，包含 socket、上游地址、表和缓存等。初始化失败则退出。
    RelayRuntime runtime;

    if (platform_init() != 0) {
        fprintf(stderr, "socket library init failed\n");
        return 1;
    }

    if (init_runtime(&runtime, config) != 0) {
        platform_cleanup();
        return 1;
    }

    printf("DNSRELAY C Version 1.00\n");
    printf("Listening on UDP port %u\n", (unsigned int)config->listen_port);
    printf("Upstream DNS server: %s\n", config->upstream_ip);
    printf("Debug level: %d\n", config->debug_level);

    for (;;) {
        fd_set readfds;
        struct timeval timeout;
        int ready;

        FD_ZERO(&readfds);
        FD_SET(runtime.sock, &readfds);
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        /* 关键：select 阻塞等待，避免忙等待。 */
        ready = select((int)runtime.sock + 1, &readfds, NULL, NULL, &timeout);
        id_table_expire(&runtime.ids, platform_now_ms(), runtime.config.debug_level);

        //如果 select 返回 SOCKET_ERROR，说明发生了错误，记录日志并退出循环。返回 0 则表示超时，继续等待。否则说明有数据可读，进入下一步处理。
        if (ready == SOCKET_ERROR) {
            fprintf(stderr, "select failed: %s\n", platform_socket_error());
            break;
        }
        if (ready == 0) {
            continue;
        }
        //如果 runtime.sock 可读，说明有 UDP 报文到达。调用 recvfrom 接收报文，并获取发送方地址。失败则继续等待。
        if (FD_ISSET(runtime.sock, &readfds)) {
            uint8_t packet[DNS_MAX_PACKET_SIZE];
            struct sockaddr_in from;
            socklen_t from_len = sizeof(from);
            int received;

            memset(&from, 0, sizeof(from));
            //如果 recvfrom 成功接收到了数据，检查发送方地址是否是配置的上游 DNS 服务器。
            received = recvfrom(runtime.sock, (char *)packet, sizeof(packet), 0,
                                (struct sockaddr *)&from, &from_len);
            if (received <= 0) {
                continue;
            }
            //如果发送方是上游 DNS 服务器，说明这是一个响应报文，调用 handle_upstream_response 处理。否则说明这是一个客户端查询，调用 handle_local_query 处理。
            if (sockaddr_equal_dns_server(&from, &runtime.upstream)) {
                handle_upstream_response(&runtime, packet, (size_t)received);
            } else {
                handle_local_query(&runtime, packet, (size_t)received, &from, from_len);
            }
        }
    }

    CLOSE_SOCKET(runtime.sock);
    platform_cleanup();
    return 1;
}
