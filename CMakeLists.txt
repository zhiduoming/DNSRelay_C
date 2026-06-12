cmake_minimum_required(VERSION 3.16)

project(DNSRelay_C C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(dnsrelay
    src/main.c
    src/cache.c
    src/config.c
    src/dns_protocol.c
    src/hosts_table.c
    src/id_table.c
    src/logging.c
    src/platform.c
    src/relay.c
)

target_include_directories(dnsrelay PRIVATE include)

if(WIN32)
    target_link_libraries(dnsrelay PRIVATE ws2_32)
endif()

if(MSVC)
    target_compile_options(dnsrelay PRIVATE /W4)
else()
    target_compile_options(dnsrelay PRIVATE -Wall -Wextra -Wpedantic)
endif()
