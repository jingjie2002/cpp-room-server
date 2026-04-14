# cpp-room-server

`cpp-room-server` 是一个面向游戏服务端方向的 C++ 主项目，当前阶段聚焦“房间服核心链路”。

当前已完成里程碑：

- `M0`：工程初始化
- `M1`：最小 TCP 服务
- `M2`：登录与 `Session` / `Player` 状态绑定
- `M3`：房间创建、加入、离开、广播
- `M4`：心跳超时、断线重连恢复
- `Linux epoll`：Linux / WSL 网络层升级为 `epoll` 事件驱动

## 项目定位

这个项目不是为了做完整商业游戏，而是为了做出一个：

- 可运行
- 可解释
- 可验证
- 可承接 4399 游戏服务端高频追问

的 C++ 主项目。

当前版本已经具备：

- `C++17 + CMake` 工程结构
- Windows 线程版 + Linux `epoll` 版网络层
- `Session / Player / Room` 状态模型
- 登录与身份绑定
- 房间广播
- `HEARTBEAT` 保活
- 空闲超时踢线
- 恢复窗口内 `RECONNECT`
- Python 演示脚本

## 目录结构

```text
cpp-room-server/
  CMakeLists.txt
  README.md
  docs/
  include/
  scripts/
  src/
  build/
  build-wsl/
```

说明：

- `build/`：Windows / MSVC 构建目录
- `build-wsl/`：WSL / Linux 构建目录

## 源码管理规则

当前固定采用“只保留一份源码”的方式。

- Windows 主路径：`F:\Cppdev\Cppwork8\cpp-room-server`
- WSL 访问路径：`/mnt/f/Cppdev/Cppwork8/cpp-room-server`

这两个路径访问的是同一份文件，不额外维护 Linux 副本。

## 构建方式

### Windows / Visual Studio 2022

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
```

运行：

```powershell
.\build\Debug\cpp-room-server.exe 9000
```

### WSL / Linux

先进入项目：

```bash
cd /mnt/f/Cppdev/Cppwork8/cpp-room-server
```

再构建：

```bash
cmake -S . -B build-wsl -G Ninja
cmake --build build-wsl
```

运行：

```bash
./build-wsl/cpp-room-server 9000
```

## 演示脚本

### 1. 基础交互

```bash
python3 scripts/demo_client.py 127.0.0.1 9000
```

### 2. 登录演示

```bash
python3 scripts/login_demo.py 127.0.0.1 9000
```

### 3. 房间广播演示

```bash
python3 scripts/room_demo.py 127.0.0.1 9000
```

### 4. 心跳超时与重连演示

```bash
python3 scripts/reconnect_demo.py 127.0.0.1 9000
```

说明：

- 这三个演示脚本都支持显式传入 `host` 和 `port`
- 如果连续运行多个脚本，建议每次都重启一次服务端，避免前一个脚本留下在线状态或重连窗口

## 当前协议

- `PING` -> `PONG`
- `HEARTBEAT` -> `OK|HEARTBEAT`
- `LOGIN|player_001|Alice` -> `OK|LOGIN|player_001|Alice`
- `WHOAMI` -> `OK|WHOAMI|player_001|Alice|room_id_or_NONE`
- `CREATE_ROOM|room_1001` -> `OK|CREATE_ROOM|room_1001`
- `JOIN_ROOM|room_1001` -> `OK|JOIN_ROOM|room_1001`
- `LEAVE_ROOM` -> `OK|LEAVE_ROOM|room_id`
- `CHAT|hello` -> 广播 `ROOM_MSG|room_id|player_id|nickname|hello`
- `RECONNECT|player_001` -> `OK|RECONNECT|player_001|room_id`

## 当前超时参数

为了便于演示，当前使用固定参数：

- 空闲超时：`5` 秒
- 重连恢复窗口：`20` 秒

后续可以再改造成配置项。

## 当前设计说明

虽然当前版本仍然属于轻量实现，但已经具备这些关键模块：

- `NetServer`
- `Session / SessionManager`
- `Player / PlayerManager`
- `Room / RoomManager`
- `MessageDispatcher`
- `HeartbeatChecker`（轻量心跳超时扫描辅助工具）

它已经不再是纯 TCP demo，而是具备以下核心服务端能力的项目：

- 连接状态
- 玩家状态
- 房间关系
- 消息广播
- 超时踢线
- 断线重连
- Linux `epoll` 事件循环

## 下一步

当前下一阶段重点不是新增业务模块，而是继续补厚 Linux / 服务端表达：

- 补充更多 Linux 运行与排障记录
- 总结 `epoll` 版设计取舍与面试表达
- 再决定是否继续扩展匹配、排行榜、Redis 等第 4 层内容
