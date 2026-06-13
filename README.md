# DNSRelay_C

这是一个按计算机网络课程设计要求实现的 C 语言 DNS 中继服务器。项目和旧版 `DNS服务` 目录平级，旧代码没有被覆盖。

## 项目目的

实现一个本地 DNS relay：

1. 读取 `dnsrelay.txt` 中的 `IP 地址 - 域名` 对照表。
2. 客户端查询域名时，先查本地对照表。
3. 如果查到 `0.0.0.0`，返回 `NXDOMAIN`，实现不良网站拦截。
4. 如果查到普通 IPv4 地址，直接返回该地址。
5. 如果本地表未命中，则转发给外部 DNS 服务器，并把响应返回客户端。
6. 支持多个客户端并发查询时的 DNS ID 转换。
7. 支持 UDP 查询超时清理和迟到响应丢弃。
8. 支持简单 A 记录缓存，避免短时间重复查询外部 DNS。

## 项目结构

```text
DNSRelay_C
├── include/              # 头文件：结构体和函数声明
├── src/                  # C 源文件：具体实现
├── dnsrelay.txt          # 本地域名-IP 对照表
├── CMakeLists.txt        # CMake 构建配置
└── README.md
```

核心模块：

| 模块 | 文件 | 作用 |
|---|---|---|
| 程序入口 | `src/main.c` | 初始化配置并启动 relay |
| 参数配置 | `src/config.c` | 解析 `-d`、`-dd`、`-p`、上游 DNS 和配置文件路径 |
| 主流程 | `src/relay.c` | 监听 UDP socket，调度本地命中、缓存命中、外部转发和响应返回 |
| DNS 协议 | `src/dns_protocol.c` | 解析 DNS Header/Question，构造 A 响应和 NXDOMAIN 响应 |
| 本地域名表 | `src/hosts_table.c` | 加载并查询 `dnsrelay.txt` |
| 缓存 | `src/cache.c` | 缓存外部 DNS 返回的 IPv4 A 记录 |
| ID 转换 | `src/id_table.c` | 保存 original_id、relay_id、客户端地址和超时时间 |
| 日志 | `src/logging.c` | 输出 `block`、`local-hit`、`forward`、`reply`、`cache-hit` |
| 平台封装 | `src/platform.c` | 兼容 Windows Winsock 和 POSIX socket |

## 构建方式

命令行构建：

```bash
cd /Users/chen/Code/Computer_Network_design/DNSRelay_C
cmake -S . -B build
cmake --build build
```

构建成功后，可执行文件在：

```text
build/dnsrelay
```

Windows Visual Studio 可以直接打开 `DNSRelay_C` 作为 CMake 项目。

## 命令格式

符合课程 PPT 的参考格式：

```bash
dnsrelay [-d | -dd] [dns-server-ipaddr] [filename]
```

本项目额外支持本机测试端口：

```bash
-p N
```

参数说明：

| 参数 | 含义 |
|---|---|
| `-d` | 输出查询流程日志 |
| `-dd` | 输出查询流程日志和 DNS 报文十六进制 dump |
| `-p N` | 监听 UDP 端口 N，方便本机测试 |
| `dns-server-ipaddr` | 外部 DNS 服务器，例如 `8.8.8.8` 或 `114.114.114.114` |
| `filename` | 本地域名表，例如 `dnsrelay.txt` |

默认值：

```text
debug_level = 0
upstream DNS = 202.106.0.20
table file = dnsrelay.txt
listen port = 53
```

## 演示方式

macOS 上 `53` 和 `5353` 端口可能被系统占用，建议本机演示使用 `1053`。

终端 1：启动服务端。

```bash
cd /Users/chen/Code/Computer_Network_design/DNSRelay_C
./build/dnsrelay -d -p 1053 8.8.8.8 dnsrelay.txt
```

看到类似输出表示启动成功：

```text
Loaded 209 records from dnsrelay.txt
DNSRELAY C Version 1.00
Listening on UDP port 1053
Upstream DNS server: 8.8.8.8
Debug level: 1
```

终端 2：执行测试命令。

### 1. 黑名单拦截

`dnsrelay.txt` 中有：

```text
0.0.0.0 008.cn
```

测试：

```bash
nslookup -port=1053 008.cn 127.0.0.1
```

预期客户端结果：

```text
server can't find 008.cn: NXDOMAIN
```

预期服务端日志：

```text
block  008.cn  NXDOMAIN
```

### 2. 本地普通 IP 返回

`dnsrelay.txt` 中有：

```text
1.2.3.4 test.local
```

测试：

```bash
nslookup -port=1053 test.local 127.0.0.1
```

预期服务端日志：

```text
local-hit  test.local  1.2.3.4
```

### 3. 外部 DNS 中继

测试本地表中不存在的域名：

```bash
nslookup -port=1053 www.baidu.com 127.0.0.1
```

预期服务端日志：

```text
forward  www.baidu.com  8.8.8.8
upstream reply  www.baidu.com  client response sent
```

### 4. 缓存命中

连续查询同一个未在本地表中的域名：

```bash
nslookup -port=1053 www.baidu.com 127.0.0.1
nslookup -port=1053 www.baidu.com 127.0.0.1
```

如果外部 DNS 响应中包含可缓存的 A 记录，后续日志会出现：

```text
cache-hit  www.baidu.com  <cached-ip>
```

## 正式 53 端口运行

正式按课设监听 DNS 默认端口时：

```bash
sudo ./build/dnsrelay -d 8.8.8.8 dnsrelay.txt
```

然后使用：

```bash
nslookup 008.cn 127.0.0.1
nslookup test.local 127.0.0.1
nslookup www.baidu.com 127.0.0.1
```

注意：如果提示 `Address already in use`，说明本机 UDP 53 端口被占用。可以先用 `-p 1053` 完成功能演示。

## 答辩关注点

### 为什么要 ID 转换

DNS Header 中的 ID 用于匹配请求和响应。多个客户端并发请求时，不同客户端可能使用相同 ID。中继服务器转发前保存客户端原始 `original_id` 和客户端地址，生成自己的 `relay_id` 替换报文 ID。外部 DNS 响应回来后，根据 `relay_id` 查表，恢复 `original_id`，再发回原客户端。

### 为什么使用 `select`

主循环使用 `select` 等待 socket 可读，避免不断空转调用 `recvfrom`。这可以规避课程 PPT 中提到的忙等待问题。

### 为什么是单 socket

程序使用一个 UDP socket 同时接收客户端请求和上游 DNS 响应。收到包后根据来源地址判断：如果来源是上游 DNS，就按响应处理；否则按客户端查询处理。

### DNS 报文处理做了什么

`dns_protocol.c` 负责：

- 读取 12 字节 DNS Header。
- 解析 Question 中的 QNAME、QTYPE、QCLASS。
- 构造普通 A 记录响应。
- 构造 NXDOMAIN 响应。
- 从外部 DNS 响应中提取第一个 IPv4 A 记录用于缓存。

### 当前边界

- 本地表直接响应只处理 IPv4 A 记录。
- 非 A 查询会被转发给外部 DNS。
- 缓存按 TTL 判断过期，但缓存命中构造响应时目前使用固定 TTL。
