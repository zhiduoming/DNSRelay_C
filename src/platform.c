#include "platform.h"

#include <stdio.h>
#include <string.h>

int platform_init(void)
{
#ifdef _WIN32
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data);
#else
    return 0;
#endif
}

void platform_cleanup(void)
{
#ifdef _WIN32
    WSACleanup();
#endif
}

uint64_t platform_now_ms(void)
{
#ifdef _WIN32
    return (uint64_t)GetTickCount64();
#else
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000u + (uint64_t)tv.tv_usec / 1000u;
#endif
}

const char *platform_socket_error(void)
{
    static char message[128];
#ifdef _WIN32
    snprintf(message, sizeof(message), "WSA error %d", WSAGetLastError());
#else
    snprintf(message, sizeof(message), "%s", strerror(errno));
#endif
    return message;
}
