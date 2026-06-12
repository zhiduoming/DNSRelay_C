#ifndef DNSRELAY_DNS_PROTOCOL_H
#define DNSRELAY_DNS_PROTOCOL_H

#include "platform.h"

#include <stdint.h>

#define DNS_TYPE_A 1
#define DNS_CLASS_IN 1
#define DNS_RCODE_NOERROR 0
#define DNS_RCODE_NXDOMAIN 3

typedef struct DnsHeader {
    uint16_t id;
    uint16_t flags;
    uint16_t qdcount;
    uint16_t ancount;
    uint16_t nscount;
    uint16_t arcount;
} DnsHeader;

typedef struct DnsQuestion {
    char qname[DNS_MAX_DOMAIN_LEN + 1];
    uint16_t qtype;
    uint16_t qclass;
    size_t question_end;
} DnsQuestion;

int dns_read_header(const uint8_t *packet, size_t packet_len, DnsHeader *header);
void dns_write_u16(uint8_t *packet, size_t offset, uint16_t value);
uint16_t dns_read_u16(const uint8_t *packet, size_t offset);
uint16_t dns_make_response_flags(uint16_t request_flags, uint8_t rcode);
int dns_parse_question(const uint8_t *packet, size_t packet_len, DnsQuestion *question);
int dns_build_a_response(const uint8_t *request, size_t request_len,
                         const char *ipv4, uint32_t ttl,
                         uint8_t *response, size_t *response_len);
int dns_build_nxdomain_response(const uint8_t *request, size_t request_len,
                                uint8_t *response, size_t *response_len);
int dns_extract_first_a_record(const uint8_t *packet, size_t packet_len,
                               char *domain, size_t domain_size,
                               char *ipv4, size_t ipv4_size,
                               uint32_t *ttl);
void dns_dump_packet(const char *prefix, const uint8_t *packet, size_t packet_len);

#endif
