# cpp-room-server

`cpp-room-server` 是一个 C++17 房间服务器示例项目，聚焦 TCP 连接、玩家会话、房间关系、消息广播、心跳检测和断线重连。项目包含 Windows 线程版网络层和 Linux `epoll` 事件驱动版本。

它不是完整游戏服务器，而是一个用于演示房间服基础链路的小型服务。

## 功能

- TCP 服务启动与客户端连接管理。
- `Session`、`Player`、`Room` 状态绑定。
- 玩家登录和身份绑定。
- 房间创建、加入、离开。
- 房间内聊天广播。
- `HEARTBEAT` 保活。
- 空闲连接超时踢线。
- 恢复窗口内 `RECONNECT`。
- Linux / WSL 下的 `epoll` 事件驱动网络层。
- Python 演示脚本。

## 技术栈

- C++17
- CMake
- Windows Winsock
- Linux epoll
- Python demo scripts

## 目录结构

```text
include/                 头文件
src/                     C++ 源码
scripts/                 本地演示脚本
docs/                    协议、架构和 Linux 运行说明
CMakeLists.txt           构建配置
```

核心模块：

| 模块 | 说明 |
|---|---|
| `NetServer` | TCP 监听、连接接收和消息循环 |
| `SessionManager` | 维护连接会话 |
| `PlayerManager` | 维护玩家在线状态 |
| `RoomManager` | 维护房间和成员关系 |
| `MessageDispatcher` | 分发文本协议命令 |
| `HeartbeatChecker` | 扫描空闲会话和重连窗口 |

## 构建

### Windows / Visual Studio 2022

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
```

运行：

```powershell
.\build\Debug\cpp-room-server.exe 9000
```

### Linux / WSL

```bash
cmake -S . -B build-wsl -G Ninja
cmake --build build-wsl
./build-wsl/cpp-room-server 9000
```

## Demo

启动服务端后，可以运行以下脚本：

```bash
python3 scripts/demo_client.py 127.0.0.1 9000
python3 scripts/login_demo.py 127.0.0.1 9000
python3 scripts/room_demo.py 127.0.0.1 9000
python3 scripts/reconnect_demo.py 127.0.0.1 9000
```

如果连续运行多个脚本，建议每次重启服务端，避免前一个脚本留下在线状态或重连窗口。

## 协议示例

```text
PING -> PONG
HEARTBEAT -> OK|HEARTBEAT
LOGIN|player_001|Alice -> OK|LOGIN|player_001|Alice
WHOAMI -> OK|WHOAMI|player_001|Alice|room_id_or_NONE
CREATE_ROOM|room_1001 -> OK|CREATE_ROOM|room_1001
JOIN_ROOM|room_1001 -> OK|JOIN_ROOM|room_1001
LEAVE_ROOM -> OK|LEAVE_ROOM|room_id
CHAT|hello -> ROOM_MSG|room_id|player_id|nickname|hello
RECONNECT|player_001 -> OK|RECONNECT|player_001|room_id
```

## 超时参数

当前演示参数：

- 空闲超时：`5` 秒
- 重连恢复窗口：`20` 秒

## 文档

- [协议说明](docs/protocol.md)
- [架构说明](docs/architecture.md)
- [Linux 运行说明](docs/linux-runbook.md)

## 当前限制

- 不包含账号系统。
- 不包含加密、鉴权和反作弊。
- 不包含完整战斗逻辑或帧同步。
- 不包含排行榜、匹配和运营后台。
- 超时参数目前是固定演示配置。

## License

未指定。
