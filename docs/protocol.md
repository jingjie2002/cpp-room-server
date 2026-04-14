# 协议说明

当前版本先采用简单文本行协议，每次请求一行。

## 当前支持的请求

```text
PING
HEARTBEAT
LOGIN|player_001|Alice
WHOAMI
CREATE_ROOM|room_1001
JOIN_ROOM|room_1001
LEAVE_ROOM
CHAT|hello
RECONNECT|player_001
```

## 当前支持的响应

- `PING` -> `PONG`
- `HEARTBEAT` -> `OK|HEARTBEAT`
- `LOGIN|player_001|Alice` -> `OK|LOGIN|player_001|Alice`
- `WHOAMI` -> `OK|WHOAMI|player_001|Alice|room_1001`
- `CREATE_ROOM|room_1001` -> `OK|CREATE_ROOM|room_1001`
- `JOIN_ROOM|room_1001` -> `OK|JOIN_ROOM|room_1001`
- `LEAVE_ROOM` -> `OK|LEAVE_ROOM|room_1001`
- `CHAT|hello` -> 向同房间在线成员广播 `ROOM_MSG|room_1001|player_001|Alice|hello`
- `RECONNECT|player_001` -> `OK|RECONNECT|player_001|room_1001`

## 常见错误

- `ERROR|BAD_FORMAT`
- `ERROR|NOT_LOGGED_IN`
- `ERROR|LOGIN_USAGE`
- `ERROR|PLAYER_ALREADY_ONLINE`
- `ERROR|USE_RECONNECT`
- `ERROR|RECONNECT_USAGE`
- `ERROR|RECONNECT_EXPIRED`
- `ERROR|ALREADY_IN_ROOM`
- `ERROR|ROOM_ALREADY_EXISTS`
- `ERROR|ROOM_NOT_FOUND`
- `ERROR|NOT_IN_ROOM`
- `ERROR|CHAT_USAGE`
- `ERROR|UNSUPPORTED_COMMAND`

## 当前连接规则

- 任意成功接收的消息都会刷新活跃时间
- 如果连接在 `5` 秒内没有任何消息，服务端会主动断开
- 玩家断线后会进入 `20` 秒恢复窗口
- 恢复窗口内可以通过 `RECONNECT|player_id` 恢复玩家身份和房间关系

## 当前协议为什么故意保持简单

当前阶段重点是：

- 把状态关系做清楚
- 把链路跑通
- 把日志和测试做顺

而不是一开始就在协议编码上投入太多复杂度。  
等项目进入下一阶段，再考虑更复杂的消息格式或序列化方式。
