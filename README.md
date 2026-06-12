# DNSRelay_C

这是按课程设计 PPT 重写的 C 语言 DNS 中继服务器项目，和旧的 `DNS服务` 目录平级，旧代码没有被修改。

## 功能对应

| 课设要求 | 实现位置 |
|---|---|
| 读取 `IP 地址 - 域名` 对照表 | `src/hosts_table.c` |
| `0.0.0.0` 返回域名不存在 | `src/relay.c` + `dns_build_nxdomain_response` |
| 普通 IP 地址直接返回 A 记录 | `src/relay.c` + `dns_build_a_response` |
| 表中未命中则转发外部 DNS | `src/relay.c` |
| 多客户端并发查询的 ID 转换 | `src/id_table.c` |
| UDP 超时和迟到应答处理 | `src/id_table.c` |
| DNS 缓存和 TTL | `src/cache.c` |
| `-d` / `-dd` 调试输出 | `src/config.c` + `src/logging.c` |
| 避免忙等待 | `src/relay.c` 中使用 `select` |

## 构建

Windows Visual Studio 可以直接打开本目录作为 CMake 项目。

命令行构建：

```bash
cmake -S . -B build
cmake --build build
```

## 运行

默认用 PPT 中参考实现的参数形式：

```bash
dnsrelay [-d | -dd] [dns-server-ipaddr] [filename]
```

示例：

```bash
./build/dnsrelay
./build/dnsrelay -d 8.8.8.8 dnsrelay.txt
./build/dnsrelay -dd 202.106.0.20 dnsrelay.txt
./build/dnsrelay -d -p 5353 8.8.8.8 dnsrelay.txt
```

程序默认监听 UDP 53 端口。Windows 上需要把本机 DNS 服务器改成 `127.0.0.1`；macOS/Linux 上监听 53 端口通常需要管理员权限。如果本机 53 端口被占用，可以用 `-p 5353` 做本地测试。

## 测试建议

1. 先清空系统 DNS 缓存。
2. 运行 `dnsrelay -d 8.8.8.8 dnsrelay.txt`。
3. 用 `nslookup` 查询：

```bash
nslookup 008.cn 127.0.0.1
nslookup www.bupt.edu.cn 127.0.0.1
```

如果使用测试端口：

```bash
nslookup -port=5353 008.cn 127.0.0.1
nslookup -port=5353 www.bupt.edu.cn 127.0.0.1
```

`008.cn` 在样例表里是 `0.0.0.0`，应返回域名不存在；未在表中的域名会被转发到外部 DNS。

## 模块说明

- `config`：命令行参数解析。
- `platform`：Windows/POSIX socket 差异封装。
- `dns_protocol`：DNS Header、Question、A 记录响应、NXDOMAIN 响应、A 记录提取。
- `hosts_table`：本地域名/IP 对照表。
- `cache`：外部 DNS 查询结果缓存。
- `id_table`：中继 ID 转换表，支持超时清理。
- `relay`：主事件循环，使用单 UDP socket + `select`。
- `logging`：调试输出封装。
