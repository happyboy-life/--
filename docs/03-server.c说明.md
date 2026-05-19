# server.c —— HTTP服务器说明

> **对应文件**: `server.c`  
> **角色**: HTTP服务器 + 路由分发——前端页面与后端数据库之间的桥梁

---

## 一、请求处理流程

```
浏览器发起请求
      │
      ▼
┌──────────────┐
│  主循环      │  accept() 接收TCP连接
│  for(;;)    │
└──────┬───────┘
       │
       ▼
    recv() 读取HTTP原始文本
       │
       ▼
┌──────────────────────────────────────┐
│  parse_first_line()                  │
│  从 "GET /api/books HTTP/1.1"        │
│  提取 → method="GET", path="/api/books"│
└──────────┬───────────────────────────┘
           │
           ▼
┌──────────────────────────────────┐
│  handle_client()  路由分发      │
│                                  │
│  1. OPTIONS → CORS预检响应       │
│  2. GET特殊路由 → 带userId参数   │
│  3. 路由表匹配 → 调用对应handler │
│  4. 404 → 接口不存在             │
└──────────┬───────────────────────┘
           │
           ▼
       send_json() 返回JSON响应
           │
           ▼
      closesocket() 断开连接
```

---

## 二、核心知识点详解

### 2.1 Winsock 编程模型（Windows Socket API）

```c
WSADATA wsa;
WSAStartup(MAKEWORD(2,2), &wsa);   // 1. 初始化
socket(AF_INET, SOCK_STREAM, 0);    // 2. 创建socket
bind(server_sock, ...);              // 3. 绑定端口
listen(server_sock, 10);            // 4. 开始监听
client_sock = accept(...);           // 5. 接受连接（阻塞）
recv(client_sock, buf, ...);        // 6. 接收数据
send(client_sock, ...);             // 7. 发送响应
closesocket(client_sock);           // 8. 关闭连接
closesocket(server_sock);
WSACleanup();                        // 9. 清理
```

这是经典的 **TCP 服务器生命周期**。Linux 下用 `socket()`/`bind()`/`listen()`/`accept()`（不需要 `WSAStartup`），逻辑完全一致。

**`AF_INET` vs `SOCK_STREAM`**：
- `AF_INET` = IPv4 地址族
- `SOCK_STREAM` = TCP 协议（可靠、有序、面向连接）

### 2.2 路由分发表 —— 函数指针的核心应用

```c
static const Route g_routes[] = {
    { "/api/users/register", "POST", handle_register },
    { "/api/users/login",    "POST", handle_login    },
    { "/api/books",          "GET",  handle_books_get },
    { "/api/books",          "POST", handle_books_post },
    // ...
};

// 分发时只需遍历数组：
for (size_t i = 0; i < g_route_count; i++) {
    if (strcmp(path, g_routes[i].path) == 0 &&
        strcmp(method, g_routes[i].method) == 0) {
        char *json = g_routes[i].handler(body);  // ← 通过函数指针调用
        send_json(sock, json);
        free(json);
        return;
    }
}
```

**对比旧代码**——冗长的 if-else 链：
```c
// 旧方式（每加一个接口都要改 dispatch 函数）
if (strcmp(path, "/api/users/register") == 0) {
    handle_register(body);
} else if (strcmp(path, "/api/users/login") == 0) {
    handle_login(body);
} else if (strcmp(path, "/api/books") == 0) {
    if (strcmp(method, "GET") == 0) handle_books_get(body);
    else handle_books_post(body);
}
// ... 30+ 行 ...
```

**新方式的优势**：
1. **添加接口只需加一行** — 在 `g_routes[]` 数组中添加一条记录即可
2. **查找 O(n)** — 但 n 很小（<10），足够快
3. **职责分离** — 路由表只管"哪个路径调哪个函数"，处理函数只管业务逻辑

这是一种 **策略模式** 的C语言实现——每个路由处理函数就是一个策略，路由表就是策略注册中心。

### 2.3 函数指针作为参数传递

```c
static void do_book_list_for_user(SOCKET sock, const char *request,
                                  const char *path,
                                  int (*getter)(int, Book**, int*))
```

`getter` 是一个**函数指针参数**，可以传入不同函数：
```c
do_book_list_for_user(sock, request, path, get_collect_books);   // 收藏
do_book_list_for_user(sock, request, path, get_published_books);  // 已发布
do_book_list_for_user(sock, request, path, get_purchased_books);  // 已购买
```

三行调用共享同一套"取userId→调getter→转JSON→返回"流程，避免了重复代码。这就是 **高阶函数** 的思想——函数可以像数据一样传递。

### 2.4 HTTP 协议基础

```c
"HTTP/1.1 200 OK\r\n"
"Content-Type: application/json; charset=utf-8\r\n"
"Access-Control-Allow-Origin: *\r\n"
"Access-Control-Allow-Methods: GET, POST\r\n"
"Access-Control-Allow-Headers: Content-Type\r\n"
"\r\n"
"{json body}"
```

HTTP 响应格式：
1. **状态行** — `HTTP/1.1 200 OK`
2. **头部** — 一行一个 `Key: Value`，以 `\r\n` 换行
3. **空行** — 单独的 `\r\n`，分隔头部和体
4. **响应体** — JSON 数据

**CORS 头部** 是关键——没有这些头部，浏览器会阻止前端页面（file:// 或 localhost:不同的端口）访问后端 API。`Access-Control-Allow-Origin: *` 表示允许任何来源。

### 2.5 OPTIONS 预检请求

```c
if (strcmp(method, "OPTIONS") == 0) {
    // 返回空响应体 + CORS头部
}
```

浏览器在发送某些跨域 POST 请求前，会先发一个 `OPTIONS` 请求询问服务器"你允不允许我发这个请求"。如果服务器正确响应了 `OPTIONS`，浏览器才会发出真正的 POST。

### 2.6 Book 链表转 JSON

```c
static char* book_list_to_json(Book *head, int count) {
    char *buf = malloc(BUFFER_SIZE);
    strcat(buf, "{\"code\": 200, \"data\": [");
    for (Book *p = head; p; p = p->next) {
        // 逐节点拼接 JSON
    }
    strcat(buf, "]}");
    return buf;
}
```

**用 `for` 循环遍历链表**：
```c
for (Book *p = head; p; p = p->next)  // C99 风格：循环变量声明在for内
```

这是最简洁的链表遍历方式：
1. 声明指针 `p` 指向头节点
2. 每次循环 `p = p->next` 推进到下一节点
3. 当 `p == NULL` 时循环结束（到达链表尾部）

---

## 三、前后端对接说明

### 3.1 前端如何调用后端

前端 HTML 页面（如 `login.html`）通过 JavaScript 的 `fetch()` API 发请求：

```javascript
// 前端代码示例
fetch('http://localhost:8080/api/users/login', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ username: 'test', password: '123' })
})
.then(res => res.json())
.then(data => {
    if (data.code === 200) {
        // 登录成功，跳转
        localStorage.setItem('userId', data.data.id);
        window.location.href = 'goods.html';
    }
});
```

### 3.2 完整 API 列表

| 方法 | 路径 | 说明 | body / 参数 |
|------|------|------|-------------|
| POST | `/api/users/register` | 注册 | `{"username":"...","password":"..."}` |
| POST | `/api/users/login` | 登录 | 同上 |
| POST | `/api/users/profile` | 更新资料 | `{"userId":1,"name":"...","class":"...","studentId":"...","avatar":"..."}` |
| GET | `/api/users/profile?userId=1` | 获取资料 | URL参数 |
| POST | `/api/books` | 发布图书 | `{"name":"...","author":"...",...}` |
| GET | `/api/books` | 图书列表 | 无 |
| GET | `/api/books/1` | 图书详情 | 路径参数 |
| GET | `/api/collect?userId=1` | 收藏列表 | URL参数 |
| POST | `/api/collect` | 收藏 | `{"userId":1,"bookId":1}` |
| GET | `/api/published?userId=1` | 已发布 | URL参数 |
| GET | `/api/purchased?userId=1` | 已购买 | URL参数 |
| POST | `/api/purchase` | 购买 | `{"userId":1,"bookId":1}` |

### 3.3 数据流向完整链路

```
用户输入 → HTML表单 → JS fetch() → HTTP POST →
  server.c recv() → 路由分发 → handle_xxx() →
    simple_database.c add_book() → SQLite3 INSERT →
      bookstore.db 文件写入 → 返回新ID →
        simple_database.c 返回状态码 →
          handle_xxx() 构建JSON →
            send_json() 发送HTTP响应 →
              浏览器 JS then() → 更新DOM显示结果
```

---

## 四、编译与依赖

```
gcc server.c simple_database.c -o server.exe -lsqlite3 -lws2_32 -O2
```

| 编译选项 | 含义 |
|----------|------|
| `-lsqlite3` | 链接 SQLite3 库 |
| `-lws2_32` | 链接 Windows Socket 库（WinSock2） |
| `-O2` | 优化级别2（平衡编译速度和运行性能） |