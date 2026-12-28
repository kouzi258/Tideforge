# 铸潮 0.11.8 · Linux 双人对战服务器

使用随这个版本提供的 Windows 客户端。服务端独立运行，负责房间、匹配内的战况、命令校验、玩家视野和聊天。主机无需图形桌面、SDL、模型、Bot、权重或训练环境。每间房两人，双方可以选择同一阵营。

## 1　选包和试运行

在 Linux 上运行 `uname -m`。显示 `x86_64` 就用 x86_64 包，显示 `aarch64` 就用 arm64 包。解压对应的 `.tar.gz` 文件，进入解压出的目录。包内的 `TideforgeServer` 已静态链接。若使用其他架构，可从完整源码构建。

```sh
./TideforgeServer --help
./TideforgeServer --bind 127.0.0.1 --port 39711 --rooms 8
```

看到 `TIDEFORGE_READY 39711 rooms=8` 表示监听成功。另开终端执行 `curl -fsS http://127.0.0.1:39711/health`，预期返回 `{"ok":true}`。按 Ctrl+C 结束试运行，再启动下面的常驻服务，避免端口冲突。此时游戏只监听本机，公网入口由反向代理提供。

## 2　用 systemd 常驻

以下命令在解压目录中运行，适合首次安装。示例使用 [systemd 动态服务用户](https://www.freedesktop.org/software/systemd/man/latest/systemd.exec.html#DynamicUser=)，服务器不写入游戏目录。

```sh
sudo install -d -m 0755 /opt/tideforge
sudo install -m 0755 ./TideforgeServer /opt/tideforge/TideforgeServer
sudo install -m 0644 deploy/tideforge.service /etc/systemd/system/tideforge.service
sudo systemctl daemon-reload
sudo systemctl enable --now tideforge.service
systemctl status tideforge.service --no-pager
curl -fsS http://127.0.0.1:39711/health
```

如需调整端口或并发房间数，修改服务文件中的 `ExecStart`，然后运行 `sudo systemctl daemon-reload` 和 `sudo systemctl restart tideforge`。同时更新代理的上游端口。房间只保存在内存，更新程序和重启前请等所有对局结束。用 `journalctl -u tideforge -n 60 --no-pager` 查看启动情况。

## 3　给公网配加密入口

把 `pvp.example.com` 替换为你实际的域名，确认 DNS 指向该机器。下面两种代理选一种即可。示例让代理与游戏服务运行在同一台主机。公网只需给代理放行所需端口，游戏的 39711 保持回环监听。

### 使用 Caddy

已安装 Caddy 时，将 `deploy/Caddyfile` 的站点块合并到现有配置，保留其他站点。为域名的自动 HTTPS 准备可达的 TCP 80 和 443。Caddy 能直接转发 WebSocket 升级请求。参考 [Caddy 自动 HTTPS](https://caddyserver.com/docs/automatic-https) 和 [反向代理文档](https://caddyserver.com/docs/caddyfile/directives/reverse_proxy)。

```caddyfile
pvp.example.com {
    reverse_proxy 127.0.0.1:39711
}
```

若使用默认配置路径，可执行 `sudo caddy validate --config /etc/caddy/Caddyfile`，校验通过后执行 `sudo systemctl reload caddy`。代理重载可能中断现有 WebSocket 连接，建议在无对局时操作。

### 已有 Nginx HTTPS 站点

将 `deploy/nginx-locations.conf` 中两个 `location` 放进目标域名已有的 HTTPS `server` 块。避免与同名路由重复。执行 `sudo nginx -t`，通过后执行 `sudo systemctl reload nginx`。升级头和超时说明见 [Nginx WebSocket 代理文档](https://nginx.org/en/docs/http/websocket.html)。

### 从另一台设备检查

1. 访问 `https://pvp.example.com/health`，确认显示 `{"ok":true}`。这个检查只验证 HTTP 转发。
2. 游戏主菜单按 **P**，填写 `pvp.example.com` 或 `wss://pvp.example.com/ws`，点击「在服务器上创建房间」。收到六位房间码说明 WebSocket 也已接通。
3. 房主点「复制邀请」，另一名玩家在联机页按 **Ctrl+V**，再点「加入房间」。双方准备后倒计时 3 秒开战。战斗中按 **O** 或 **/** 聊天。

没有域名时，可以让两端接入同一个可信私网，在服务器上用 `./TideforgeServer --bind 服务器私网IP --port 39711`，游戏里填 `私网IP:39711`。仅限临时直连测试时也可监听 `0.0.0.0` 并限制防火墙来源。裸 IP 默认为明文 WebSocket，聊天、指令、邀请码和重连凭据均会经过该连接。公网常驻请使用 **WSS**。游戏内「在这台电脑上开房」专用于局域网，Linux 公网服不要加 `--lan`。

## 4　规则和运维边界

- `--bind` 指定数字监听地址，默认 `127.0.0.1`。`--port` 默认 39711，0 表示由系统分配。`--rooms` 可设 1 到 64，默认 8，是房间数上限，实际容量取决于 CPU、带宽和对局规模。
- 服务端每秒推进 20 帧。双方开局资金、地图相同，战争迷雾常开。客户端只能给己方单位下单。摧毁对方全部正式建筑、防御塔和基地车即可获胜，同时失去最后据点算平局。每场上限 2 小时，达到时长或状态容量上限会判平。
- 非主动掉线时对局冻结，客户端留在游戏中自动重试。每人每场共享约 30 秒重连额度。超时后在线对方获胜。大厅掉线保留席位约 15 秒。若掉线时刚好结算，在保留期内自动连回就能收到胜负结果。退出程序、主动离房和重启服务器均不能靠房间码恢复对局。
- 这是邀请制的好友对战。任何能连接此服务的人都可以开房，知道有效房间码的人能进入空位。没有账号鉴权、跨服匹配、观战或持久化存档。只供固定朋友使用时可以在代理或防火墙上限制访问来源。
- 聊天经服务器转发给同房两人。昵称最长 12 个字符，单条消息最长 120 个字符。客户端保留最近 48 条，离房清空。游戏服务不将消息、重连凭据或对局写入训练库。不要将凭据、密码或隐私信息发到聊天里。

## 5　从源码构建与测试

在包含 `server/` 和 `src/` 的完整源码目录中执行。需要 CMake 3.20+、支持 C++20 的编译器、线程库和 Boost 头文件。以下以 Debian / Ubuntu 的较新版本为例。

```sh
sudo apt-get install build-essential cmake libboost-dev
cmake -S server -B build/server -DCMAKE_BUILD_TYPE=Release
cmake --build build/server --parallel 3
ctest --test-dir build/server --output-on-failure
./build/server/TideforgeServer --bind 127.0.0.1 --port 39711
```

Boost 若单独解压，可在配置时加 `-DBOOST_ROOT=/path/to/boost`。只需编译服务端时使用 `-S server`。源码根目录的 CMake 工程面向 Windows 客户端。

可选的 `smoke.py` 需要 Python 3.10+ 和 `aiohttp`。在包含脚本的目录运行 `python3 smoke.py --exe ./TideforgeServer` 启动一次性回环测试服。对已部署的服务器可运行 `python3 smoke.py --url https://pvp.example.com`。测试会占用一个房间几秒，检查聊天、满房、部署校验、断线恢复和双方结算。
