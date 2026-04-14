# Linux 运行说明

这份文档记录 `cpp-room-server` 在 WSL / Linux 下的推荐使用方式。

当前 Linux 网络层已经使用：

- 非阻塞 `socket`
- `epoll_wait` 事件循环
- 事件循环中的心跳超时扫描

## 当前路径约定

只保留一份源码：

- Windows 路径：`F:\Cppdev\Cppwork8\cpp-room-server`
- 当前机器 WSL 实测路径：`/mnt/host/f/Cppdev/Cppwork8/cpp-room-server`

说明：

- 这台机器当前不是传统的 `/mnt/f/...` 挂载方式，而是 `/mnt/host/f/...`
- 后续在 Linux 里不要再额外复制一份 `/root/workspace/cpp-room-server` 副本

## 工具链

推荐具备：

- `g++`
- `cmake`
- `ninja-build`
- `gdb`
- `python3`

如果新环境缺工具，可安装：

```bash
sudo apt update
sudo apt install -y cmake ninja-build gdb build-essential
```

## 进入项目

```bash
cd /mnt/host/f/Cppdev/Cppwork8/cpp-room-server
```

建议先确认路径：

```bash
pwd
ls
```

## 构建

为了不和 Windows 的 `build/` 目录冲突，Linux 下统一使用 `build-wsl/`：

```bash
cmake -S . -B build-wsl -G Ninja
cmake --build build-wsl
```

## 启动服务

```bash
./build-wsl/cpp-room-server 9000
```

## 客户端验证

### 基础交互

```bash
python3 scripts/demo_client.py 127.0.0.1 9000
```

### 登录链路

```bash
python3 scripts/login_demo.py 127.0.0.1 9000
```

### 房间广播

```bash
python3 scripts/room_demo.py 127.0.0.1 9000
```

### 心跳超时与重连

```bash
python3 scripts/reconnect_demo.py 127.0.0.1 9000
```

说明：

- 这些 demo 脚本都支持显式传入 `host` 和 `port`
- 如果连续跑多个 demo，建议每次配一轮全新的服务端进程

## 当前验证状态

历史状态：

- `build-wsl/` 目录已存在，说明项目曾在 WSL / Linux 下完成过构建
- 目录内保留了 `cpp-room-server` 可执行文件和 `build.ninja`

本轮复验结果：

- 已确认当前机器 WSL 的真实挂载路径应为 `/mnt/host/f/...`
- 已确认在当前 `Ubuntu-F` 环境下执行到项目目录没有问题
- 但当前环境缺少 `cmake`，因此本轮没有完整重跑 Linux 构建

## 常用排查命令

### 看当前目录

```bash
pwd
ls
```

### 看服务是否在监听 9000 端口

```bash
ss -ltn '( sport = :9000 )'
```

### 看进程

```bash
ps -ef | grep cpp-room-server
```

### 强制结束进程

```bash
pkill -f cpp-room-server
```

## 当前排障顺序

建议至少按下面顺序排：

1. 是否进入了正确目录 `/mnt/host/f/Cppdev/Cppwork8/cpp-room-server`
2. 当前环境是否装了 `cmake` 和 `ninja-build`
3. `build-wsl/` 是否成功生成
4. 服务端是否成功启动并监听 `9000`
5. 客户端是否连到了正确主机和端口
6. 日志里是否出现 `client connected`
7. 消息是否按换行发送
8. 是否因为心跳超时被服务端主动断开

## 后续补强方向

后续还可以继续补：

- 后台运行方式
- 日志重定向
- 端口冲突排查
- `gdb` 基础调试
- `epoll` 版更细的运行与压测说明
