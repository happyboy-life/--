# simple_database.c —— 数据库层实现说明

> **对应文件**: `simple_database.c`  
> **角色**: 所有数据库操作的实现——SQLite3底层交互 + JSON解析

---

## 一、架构设计

```
┌─────────────────────────────────────────┐
│            simple_database.c            │
│                                         │
│  公共接口层 (供 server.c / test.c 调用) │
│  register_user / login / add_book ...  │
│              │                          │
│  内部辅助层 (static 函数)              │
│  json_extract / db_exec_simple         │
│  stmt_to_book / build_book_list         │
│              │                          │
│  SQLite3 C API 层                       │
│  sqlite3_open / prepare / step ...     │
└─────────────────────────────────────────┘
```

核心思路：**将重复逻辑下层到辅助函数，让业务函数只关注"做什么"而非"怎么做"**。

---

## 二、核心知识点详解

### 2.1 全局变量的 `static` 修饰

```c
static sqlite3* g_db = NULL;
```

- `static` 将 `g_db` 的**作用域限制在当前 .c 文件内**，外部无法直接访问
- `g_` 前缀是命名约定，一眼就能认出是全局变量（匈牙利命名法的变体）
- 这是封装原则在C语言中的实现：对外只暴露函数接口，内部状态对外不可见

### 2.2 宏中的 `do { } while(0)`

```c
#define SAFE_FREE_ERR(e)  do { if (e) { sqlite3_free(e); (e) = NULL; } } while(0)
```

两个问题被一次性解决：
1. **宏必须表现为单语句** — `do-while(0)` 让它在任何 `if-else` 上下文中都安全
2. **置空指针** — `(e) = NULL` 防止悬空指针（use-after-free），是防御性编程的体现

### 2.3 手工 JSON 解析 —— `json_extract()`

```c
static const char* json_extract(const char *json, const char *key,
                                char *out_buf, size_t buf_size)
```

**为什么不用第三方 JSON 库？**

这个项目是教学性质的——手工解析让你理解：
- `strstr()` — 子串查找，C标准库的核心函数
- 指针算术 — `pos += strlen(pattern)` 推进扫描位置
- 状态机思想 — 读到 `"` 开始，读到下一个 `"` 结束

**支持两种JSON格式**：
1. `"key":"value"` — 字符串值，`strstr` 查找 `"key":"`
2. `"key":123` — 数值，`strstr` 查找 `"key":`

> ⚠️ 生产环境请用 cJSON / Jansson 等正规 JSON 库，手工解析无法处理转义、嵌套等边界情况。

### 2.4 SQLite3 C API 的标准模式

```c
sqlite3_stmt *stmt = NULL;
// 1. 准备
sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL);
// 2. 步进
while (sqlite3_step(stmt) == SQLITE_ROW) {
    // 3. 读取列
    int id = sqlite3_column_int(stmt, 0);
    const char *name = sqlite3_column_text(stmt, 1);
}
// 4. 销毁
sqlite3_finalize(stmt);
```

这是 **RAII 的C语言模拟**：资源（stmt）的生命周期严格配对——`prepare` 创建、`finalize` 销毁。

**为什么用 prepare + step 而不是 exec？**
- `sqlite3_exec` 一次性执行并回调，适用于 DDL（建表）
- `sqlite3_prepare_v2` + `sqlite3_step` 可以**逐行走查结果集**，适用于 SELECT
- 预编译语句还能防止 SQL 注入（但本项目未使用参数绑定）

### 2.5 链表构建函数 —— `build_book_list()`

```c
static Book* build_book_list(const char *sql, int *out_count) {
    Book *head = NULL, *tail = NULL, *node;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        node = calloc(1, sizeof(Book));
        stmt_to_book(stmt, node);
        // 尾插法
        if (!head) head = tail = node;
        else { tail->next = node; tail = node; }
    }
}
```

**尾插法**的意义：保持数据库查询顺序。头插法虽然代码更简单（`node->next = head; head = node;`），但会反转顺序。

**`calloc` vs `malloc`**：
- `calloc(1, sizeof(Book))` 会把内存**清零**
- 链表 `next` 指针为 NULL 是靠清零保证的，不需要手动赋值
- C++ 中对应的 `new Book()` 也会零初始化

### 2.6 表创建的数组驱动方式

```c
const char *schemas[] = {
    "CREATE TABLE IF NOT EXISTS users (...);",
    "CREATE TABLE IF NOT EXISTS books (...);",
    // ...
};
size_t n = sizeof(schemas) / sizeof(schemas[0]);
for (size_t i = 0; i < n; i++)
    db_exec_simple(schemas[i]);
```

**对比旧方式**：
```c
// 旧：每张表一个 exec 调用，新增表需要加代码
db_exec_simple("CREATE TABLE users ...");
db_exec_simple("CREATE TABLE books ...");
// 新：新增表只需在数组中加一行字符串
```

这是 **数据驱动编程** 的雏形——将"要做什么"从"怎么做"中分离出来。

---

## 三、函数清单

| 函数 | 类型 | 职责 |
|------|------|------|
| `json_extract` | static 辅助 | JSON键值提取 |
| `db_exec_simple` | static 辅助 | 执行无返回SQL |
| `stmt_to_book` | static 辅助 | 行数据→Book映射 |
| `build_book_list` | static 辅助 | SQL→Book链表 |
| `init_database` | public | 打开DB + 建表 |
| `close_database` | public | 关闭DB |
| `register_user` | public | 用户注册 |
| `login_user` | public | 用户登录 |
| `get_user_profile` | public | 读取资料 |
| `update_user_profile` | public | 更新资料 |
| `add_book` | public | 添加图书 |
| `get_all_books` | public | 全部在售图书 |
| `get_book_by_id` | public | 单本查询 |
| `add_collect` | public | 收藏 |
| `get_collect_books` | public | 收藏列表 |
| `get_published_books` | public | 已发布 |
| `get_purchased_books` | public | 已购买 |
| `purchase_book` | public | 购买（减库存+记记录） |

---

## 四、安全性注意事项

1. **SQL注入风险**：当前使用 `snprintf` 拼SQL，未使用参数绑定。教学环境可接受，生产环境必须改为 `sqlite3_bind_text()` 等。
2. **缓冲区溢出**：所有 `strcpy` 目标大小固定（如 `name[128]`），长数据会被截断但不会溢出。
3. **内存泄漏**：所有返回的链表都需要调用者用 `FREE_LIST` 释放。