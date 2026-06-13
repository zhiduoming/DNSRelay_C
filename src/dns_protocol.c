#include "dns_protocol.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* 按网络字节序读取 32 位字段。 */
static uint32_t dns_read_u32(const uint8_t *packet, size_t offset)
{
    return ((uint32_t)packet[offset] << 24) |
           ((uint32_t)packet[offset + 1] << 16) |
           ((uint32_t)packet[offset + 2] << 8) |
           (uint32_t)packet[offset + 3];
}

/* 按网络字节序写入 32 位字段。 */
static void dns_write_u32(uint8_t *packet, size_t offset, uint32_t value)
{
    packet[offset] = (uint8_t)((value >> 24) & 0xff);
    packet[offset + 1] = (uint8_t)((value >> 16) & 0xff);
    packet[offset + 2] = (uint8_t)((value >> 8) & 0xff);
    packet[offset + 3] = (uint8_t)(value & 0xff);
}

/* 按网络字节序读取 16 位字段。 */
uint16_t dns_read_u16(const uint8_t *packet, size_t offset)
{
    return (uint16_t)(((uint16_t)packet[offset] << 8) | packet[offset + 1]);
}

/* 按网络字节序写入 16 位字段。 */
void dns_write_u16(uint8_t *packet, size_t offset, uint16_t value)
{
    packet[offset] = (uint8_t)((value >> 8) & 0xff);
    packet[offset + 1] = (uint8_t)(value & 0xff);
}

/* 解析固定 12 字节 DNS Header。 */
int dns_read_header(const uint8_t *packet, size_t packet_len, DnsHeader *header)
{
    if (packet_len < 12) {
        return -1;
    }
    header->id = dns_read_u16(packet, 0);
    header->flags = dns_read_u16(packet, 2);
    header->qdcount = dns_read_u16(packet, 4);
    header->ancount = dns_read_u16(packet, 6);
    header->nscount = dns_read_u16(packet, 8);
    header->arcount = dns_read_u16(packet, 10);
    return 0;
}

/* 构造响应 flags：QR=1，保留 RD，设置 RA 和 RCODE。 */
uint16_t dns_make_response_flags(uint16_t request_flags, uint8_t rcode)
{
    uint16_t flags = 0x8000u;

    flags |= request_flags & 0x0100u; /* RD */
    flags |= 0x0080u;                 /* RA */
    flags |= (uint16_t)(rcode & 0x0f);
    return flags;
}

/* 解析 DNS 域名 label，并支持资源记录中的压缩指针。 */
static int parse_name(const uint8_t *packet, size_t packet_len, size_t *offset,
                      char *name, size_t name_size, int allow_pointer)
{
    size_t pos = *offset;
    size_t out = 0;
    int jumped = 0;
    size_t jump_end = 0;
    int pointer_depth = 0;

    if (name_size == 0) {
        return -1;
    }

    while (pos < packet_len) {
        uint8_t len = packet[pos];
        if (len == 0) {
            pos++;
            if (!jumped) {
                *offset = pos;
            } else {
                *offset = jump_end;
            }
            if (out == 0) {
                name[out++] = '.';
            }
            name[out] = '\0';
            return 0;
        }

        if ((len & 0xc0u) == 0xc0u) {
            uint16_t pointer;
            if (!allow_pointer || pos + 1 >= packet_len) {
                return -1;
            }
            pointer = (uint16_t)(((len & 0x3fu) << 8) | packet[pos + 1]);
            if (pointer >= packet_len || ++pointer_depth > 16) {
                return -1;
            }
            if (!jumped) {
                jump_end = pos + 2;
                jumped = 1;
            }
            pos = pointer;
            continue;
        }

        if ((len & 0xc0u) != 0 || len > DNS_MAX_LABEL_LEN || pos + 1 + len > packet_len) {
            return -1;
        }
        if (out != 0) {
            if (out + 1 >= name_size) {
                return -1;
            }
            name[out++] = '.';
        }
        if (out + len >= name_size) {
            return -1;
        }
        memcpy(name + out, packet + pos + 1, len);
        out += len;
        pos += 1 + len;
    }

    return -1;
}

/* 域名统一转小写，方便后续查表/缓存。 */
static void lower_domain(char *domain)
{
    while (*domain != '\0') {
        *domain = (char)tolower((unsigned char)*domain);
        domain++;
    }
}

/* 解析 DNS Question，得到 qname、qtype、qclass 和问题区结束位置。 */
int dns_parse_question(const uint8_t *packet, size_t packet_len, DnsQuestion *question)
{
    DnsHeader header;
    size_t offset = 12;

    memset(question, 0, sizeof(*question));
    if (dns_read_header(packet, packet_len, &header) != 0 || header.qdcount < 1) {
        return -1;
    }
    if (parse_name(packet, packet_len, &offset, question->qname,
                   sizeof(question->qname), 0) != 0) {
        return -1;
    }
    if (offset + 4 > packet_len) {
        return -1;
    }
    question->qtype = dns_read_u16(packet, offset);
    question->qclass = dns_read_u16(packet, offset + 2);
    question->question_end = offset + 4;
    lower_domain(question->qname);
    return 0;
}

/* 基于客户端请求构造一条 IPv4 A 记录响应。 */
int dns_build_a_response(const uint8_t *request, size_t request_len,
                         const char *ipv4, uint32_t ttl,
                         uint8_t *response, size_t *response_len)
{
    DnsHeader header;
    DnsQuestion question;
    struct in_addr address;
    size_t offset;

    if (dns_read_header(request, request_len, &header) != 0 ||
        dns_parse_question(request, request_len, &question) != 0) {
        return -1;
    }
    if (question.qtype != DNS_TYPE_A || question.qclass != DNS_CLASS_IN) {
        return -1;
    }
    if (inet_pton(AF_INET, ipv4, &address) != 1) {
        return -1;
    }
    if (question.question_end + 16 > DNS_MAX_PACKET_SIZE) {
        return -1;
    }

    memcpy(response, request, question.question_end);
    dns_write_u16(response, 2, dns_make_response_flags(header.flags, DNS_RCODE_NOERROR));
    dns_write_u16(response, 4, 1);
    dns_write_u16(response, 6, 1);
    dns_write_u16(response, 8, 0);
    dns_write_u16(response, 10, 0);

    offset = question.question_end;
    /* 关键：0xc00c 表示答案 NAME 指回请求中的 QNAME。 */
    dns_write_u16(response, offset, 0xc00c);
    offset += 2;
    dns_write_u16(response, offset, DNS_TYPE_A);
    offset += 2;
    dns_write_u16(response, offset, DNS_CLASS_IN);
    offset += 2;
    dns_write_u32(response, offset, ttl);
    offset += 4;
    dns_write_u16(response, offset, 4);
    offset += 2;
    memcpy(response + offset, &address.s_addr, 4);
    offset += 4;

    *response_len = offset;
    return 0;
}

/* 基于客户端请求构造 NXDOMAIN 响应，用于 0.0.0.0 拦截。 */
int dns_build_nxdomain_response(const uint8_t *request, size_t request_len,
                                uint8_t *response, size_t *response_len)
{
    DnsHeader header;
    DnsQuestion question;

    if (dns_read_header(request, request_len, &header) != 0 ||
        dns_parse_question(request, request_len, &question) != 0) {
        return -1;
    }

    memcpy(response, request, question.question_end);
    dns_write_u16(response, 2, dns_make_response_flags(header.flags, DNS_RCODE_NXDOMAIN));
    dns_write_u16(response, 4, 1);
    dns_write_u16(response, 6, 0);
    dns_write_u16(response, 8, 0);
    dns_write_u16(response, 10, 0);
    *response_len = question.question_end;
    return 0;
}

/* 从外部 DNS 响应中提取第一条 IPv4 A 记录，供缓存使用。 */
int dns_extract_first_a_record(const uint8_t *packet, size_t packet_len,
                               char *domain, size_t domain_size,
                               char *ipv4, size_t ipv4_size,
                               uint32_t *ttl)
{
    DnsHeader header;
    DnsQuestion question;
    size_t offset;
    uint16_t i;

    if (dns_read_header(packet, packet_len, &header) != 0 ||
        dns_parse_question(packet, packet_len, &question) != 0) {
        return -1;
    }

    strncpy(domain, question.qname, domain_size - 1);
    domain[domain_size - 1] = '\0';
    offset = question.question_end;

    for (i = 0; i < header.ancount; ++i) {
        char rr_name[DNS_MAX_DOMAIN_LEN + 1];
        uint16_t type;
        uint16_t class_code;
        uint32_t rr_ttl;
        uint16_t rdlength;

        if (parse_name(packet, packet_len, &offset, rr_name, sizeof(rr_name), 1) != 0 ||
            offset + 10 > packet_len) {
            return -1;
        }
        type = dns_read_u16(packet, offset);
        class_code = dns_read_u16(packet, offset + 2);
        rr_ttl = dns_read_u32(packet, offset + 4);
        rdlength = dns_read_u16(packet, offset + 8);
        offset += 10;
        if (offset + rdlength > packet_len) {
            return -1;
        }

        if (type == DNS_TYPE_A && class_code == DNS_CLASS_IN && rdlength == 4) {
            snprintf(ipv4, ipv4_size, "%u.%u.%u.%u",
                     packet[offset],
                     packet[offset + 1],
                     packet[offset + 2],
                     packet[offset + 3]);
            *ttl = rr_ttl;
            return 0;
        }
        offset += rdlength;
    }

    return -1;
}

/* -dd 调试模式下打印完整 DNS 报文。 */
void dns_dump_packet(const char *prefix, const uint8_t *packet, size_t packet_len)
{
    size_t i;

    printf("%s (%zu bytes):", prefix, packet_len);
    for (i = 0; i < packet_len; ++i) {
        if (i % 16 == 0) {
            printf("\n  ");
        }
        printf("%02x ", packet[i]);
    }
    printf("\n");
}
