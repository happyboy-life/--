# database.h —— 头文件说明

> **对应文件**: `database.h`  
> **角色**: 整个C语言后端的"蓝图"——定义数据结构、状态码、接口契约

---

## 一、文件概览

| 区块 | 内容 | 用途 |
|------|------|------|
| 状态码枚举 | `StatusCode` | 统一管理所有操作的返回值语义 |
| 数据结构 | `User`, `UserProfile`, `Book` | 链表节点定义 |
| 函数指针类型 | `RouteHandler`, `RouteHandlerWithID` | 为路由分发表提供类型基础 |
| 路由条目 | `Route` | 将 HTTP 路径、方法、处理函数绑定在一起 |
| 辅助宏 | `FREE_LIST` | 安全释放链表内存 |
| 接口声明 | 12个数据库操作函数 | 对外暴露的 API |

---

## 二、核心知识点详解

### 2.1 枚举（enum）—— `StatusCode`

```c
typedef enum {
    STATUS_OK              =  0,
    STATUS_EXISTS          =  1,
    STATUS_OUT_OF_STOCK    =  2,
    STATUS_NOT_FOUND       = -1,
    STATUS_DB_ERROR        = -2,
    STATUS_INVALID_PARAM   = -3
} StatusCode;
```

**设计意图**:
- 旧代码中杂乱的 `return 0` / `return -1` / `return 1` 没有语义
- 现在：`return STATUS_OK` 一看就知道成功，`return STATUS_OUT_OF_STOCK` 一看就知道是库存不足
- 正值 = 成功（但非标准成功），负值 = 错误——这是 UNIX 系统调用的经典约定

**为什么不用 `#define`？**
- `#define` 没有类型检查，编译器不会警告你"把 STATUS_OK 赋值给了 float"
- 枚举在调试器中能显示名称（如 `STATUS_OK`），而宏只能显示数值 `0`

---

### 2.2 链表结构体 —— `User`, `UserProfile`, `Book`

```c
typedef struct Book {
    int    id;
    char   name[128];
    // ... 其他字段 ...
    struct Book *next;    // ← 关键：自引用指针
} Book;
```

**为什么用链表而非数组？**

原代码使用固定大小的数组：
```c
Book books[10];          // 旧代码：最多10本
get_all_books(books, 10);
```

问题：
1. **上限硬编码** — 超过10本就溢出
2. **内存浪费** — 只有2本书也占10本书的内存
3. **删除困难** — 数组中间删一个元素需要移动后续所有元素

链表的优势：
1. **动态增长** — 有多少数据分配多少节点
2. **插入/删除 O(1)** — 改指针即可
3. **无预留空间** — 不浪费内存

**`struct Book *next`** 是链表的精髓——每个节点"指向下一个"，就像一列火车，每个车厢勾着下一节。

---

### 2.3 函数指针类型 —— `RouteHandler`

```c
typedef char* (*RouteHandler)(const char *body);
```

**拆解这个声明**（C语言右左法则）：
1. `RouteHandler` — 这是一个类型名
2. `(*RouteHandler)` — 首先它是一个**指针**
3. `(*RouteHandler)(const char *body)` — 指向一个**函数**，该函数接收 `const char*` 参数
4. `char* (*RouteHandler)(const char *body)` — 该函数**返回 `char*`**

**为什么需要函数指针？**

在 `server.c` 中，我们用路由分发表替代冗长的 if-else：
```c
static const Route g_routes[] = {
    { "/api/users/register", "POST", handle_register },
    { "/api/users/login",    "POST", handle_login    },
    // ... 新增接口只需加一行！
};
```

这就是策略模式的C语言实现——把"行为"当作数据存储，运行时动态选择执行哪个函数。

---

### 2.4 链表宏 —— `FREE_LIST`

```c
#define FREE_LIST(head, type)  do {           \
    type *_p = (head), *_tmp;                 \
    while (_p) { _tmp = _p->next; free(_p); _p = _tmp; } \
    (head) = NULL;                            \
} while(0)
```

**为什么用 `do { ... } while(0)` 包裹？**

这是一个经典C语言技巧。考虑：
```c
if (condition)
    FREE_LIST(head, Book);   // 展开后有两条语句！
else
    other_code();
```

如果不用 `do-while(0)` 包裹，宏展开后 `if` 只能控制第一条语句，导致编译错误。`do-while(0)` 保证宏在**任何语法位置**都表现为"一个完整语句"。

**泛型宏**：通过 `type` 参数，同一个宏可以释放 `Book`、`User`、`UserProfile` 等任何带 `->next` 的链表。

---

### 2.5 接口函数声明

| 函数 | 参数 | 返回值 | 说明 |
|------|------|--------|------|
| `register_user` | JSON字符串 | StatusCode | 注册，重复返回`STATUS_EXISTS` |
| `login_user` | JSON + `User**` | StatusCode | 登录成功通过`out_user`返回User指针 |
| `get_all_books` | `Book**` + `int*` | StatusCode | **链表**方式返回，需用`FREE_LIST`释放 |
| `add_book` | JSON | 正数=新ID / 负数=错误 | 成功返回自增ID |

**二级指针 `User**` 的用法**：这是C语言中"让函数修改外部指针"的唯一方法。`login_user` 需要在堆上分配 `User` 并让调用者获取其地址。

---

## 三、如何扩展

1. **新增数据结构**：仿照 `Book` 添加新 struct，记得加 `struct Xxx *next;`
2. **新增状态码**：在 `StatusCode` 枚举中添加
3. **新增接口**：在接口声明区添加函数原型

---

## 四、相关文件

| 文件 | 关系 |
|------|------|
| `simple_database.c` | 实现本文件声明的所有接口 |
| `server.c` | 使用 `Route`、`RouteHandler` 构建路由表 |
| `test.c` | 使用 `Book`、`User` 等结构体进行测试 |