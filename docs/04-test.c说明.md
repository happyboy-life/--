# test.c —— 后端测试程序说明

> **对应文件**: `test.c`  
> **角色**: 自动化功能测试——验证所有数据库API是否正确工作

---

## 一、设计思路

```c
// 每个测试用例 = 一个函数
static int test_register(void) { ... }
static int test_login(void)    { ... }

// 测试注册表 = 函数指针数组
static const TestItem test_table[] = {
    { "用户注册", test_register, 1 },  // required=1 表示关键测试
    { "用户登录", test_login,    1 },
    { "收藏图书", test_add_collect, 0 }, // required=0 表示非关键
    ...
};

// 主函数：遍历注册表，逐个执行
for (size_t i = 0; i < total; i++) {
    int rc = test_table[i].func();    // ← 通过函数指针调用
}
```

这是 **数据驱动测试** 的简洁实现——添加测试用例只需在数组中加一行。

---

## 二、核心知识点详解

### 2.1 函数指针数组 —— `TestItem`

```c
typedef struct {
    const char *name;          // 测试名称（用于打印）
    int       (*func)(void);   // 测试函数指针（无参数，返回状态码）
    int         required;      // 1=关键测试（失败则中止），0=非关键
} TestItem;
```

**`int (*func)(void)`** 声明解析：
- `(*func)` — func 是一个指针
- `(*func)(void)` — 指向一个无参数的函数
- `int (*func)(void)` — 该函数返回 `int`

把12个测试函数注册到数组中，运行时只需一个 for 循环就能全部执行——这就是 **反射的静态模拟**。

### 2.2 关键测试 vs 非关键测试

```c
if (rc == STATUS_OK) {
    PASS("");
    passed++;
} else {
    FAIL("返回码 = %d", rc);
    failed++;
    if (test_table[i].required) {
        // 关键测试失败 → 立即终止
        close_database();
        return 1;
    }
}
```

**为什么区分 required？**

| 测试 | required | 原因 |
|------|----------|------|
| 初始化数据库 | 1 | DB打不开，后续全白费 |
| 注册 | 1 | 注册不了，login也测不了 |
| 登录 | 1 | login不了，userId从哪来 |
| 收藏列表 | 0 | 还没收藏过，空列表也算通过 |
| 已发布列表 | 0 | 还没发布过，空列表也算通过 |

关键测试是**后面的测试能运行的前提条件**。如果初始化失败了，继续执行后面的测试只会看到一堆 `STATUS_DB_ERROR`，没有诊断价值。

### 2.3 变参宏 —— `PASS` / `FAIL`

```c
#define PASS(fmt, ...)  printf("  [通过] " fmt "\n", ##__VA_ARGS__)
#define FAIL(fmt, ...)  printf("  [失败] " fmt "\n", ##__VA_ARGS__)
```

**`##__VA_ARGS__`** 是 GCC/Clang 扩展——当可变参数为空时，前面的逗号会被自动移除。例如：
```c
PASS("");           // → printf("  [通过] \n");
PASS("id=%d", 5);  // → printf("  [通过] id=%d\n", 5);
```

如果不用 `##`，`PASS("")` 会展开为 `printf("  [通过] \n", )`（多一个逗号），在某些编译器上会报错。

### 2.4 `FREE_LIST` 宏的使用

```c
Book *head = NULL;
get_all_books(&head, &count);
// ... 使用链表 ...
FREE_LIST(head, Book);  // ← 遍历释放所有节点，head 置为 NULL
```

每个返回链表的函数调用后，必须用 `FREE_LIST` 释放内存。测试程序需要验证**不仅功能正确，还不能泄漏内存**——虽然在单次运行中泄漏几KB无关紧要，但 server.c 长期运行就会问题严重。

### 2.5 输出编码处理

```c
SetConsoleOutputCP(CP_UTF8);
```

Windows 控制台默认使用 GBK 编码，直接输出 UTF-8 中文会乱码。`SetConsoleOutputCP(CP_UTF8)` 将控制台切换到 UTF-8 编码模式以支持中文输出。

---

## 三、测试用例清单

| # | 测试名称 | required | 验证内容 |
|---|----------|----------|----------|
| 1 | 初始化数据库 | ✓ | `init_database()` 成功 |
| 2 | 用户注册 | ✓ | 注册成功或用户名已存在 |
| 3 | 用户登录 | ✓ | 登录成功并获取用户信息 |
| 4 | 添加图书 | ✓ | 添加成功并返回有效ID |
| 5 | 获取所有图书 | | 返回链表，遍历打印 |
| 6 | 按ID获取图书 | | 查询单本图书详情 |
| 7 | 收藏图书 | | 收藏成功或已存在 |
| 8 | 获取收藏列表 | | 返回链表（可为空） |
| 9 | 更新用户资料 | | 更新资料成功 |
| 10 | 获取用户资料 | | 读取资料并打印 |
| 11 | 购买图书 | | 购买成功或库存不足 |
| 12 | 已发布列表 | | 返回链表（可为空） |
| 13 | 已购买列表 | | 返回链表（可为空） |

---

## 四、运行方式

```
# 独立运行（不需要服务器）
gcc test.c simple_database.c -o test.exe -lsqlite3 -O2
test.exe

# 输出示例：
========================================
     二手图书平台 - 后端功能测试
========================================

[测试 1  / 13] 初始化数据库
  [通过]

[测试 2  / 13] 用户注册
  [通过]

[测试 3  / 13] 用户登录
    [信息] 用户ID=1, 用户名=testuser, 资料完善=0
  [通过]
...

----------------------------------------

测试结果: 13 通过, 0 失败, 共 13 项
```

---

## 五、test.c vs server.c 的关系

| 维度 | test.c | server.c |
|------|--------|----------|
| 依赖 | 仅 simple_database.c | simple_database.c + Winsock |
| 入口 | `main()` 自动执行全部测试 | `main()` 启动HTTP循环 |
| 调用方式 | 直接函数调用 | 通过HTTP接收JS发来的请求 |
| 输出 | 控制台文字 | JSON (通过网络) |
| 用途 | 开发时验证数据库层 | 生产环境提供Web服务 |

两个程序共享同一个 `simple_database.c` 实现——单元测试的经典模式。