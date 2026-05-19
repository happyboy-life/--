/*
 * 后端测试程序 —— 使用函数指针数组驱动测试用例
 * 每个测试作为一个独立函数，通过 TestItem 结构注册到全局测试表
 * 可独立运行，不需要启动服务器
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "database.h"

/*==========================================================================
 * 测试用例结构 —— 函数指针 + 元数据
 *==========================================================================*/
typedef struct {
    const char *name;                  // 测试名称
    int       (*func)(void);           // 测试函数，返回 STATUS_OK 表示通过
    int         required;              // 1 = 必须通过，0 = 可失败
} TestItem;

/*==========================================================================
 * 辅助宏
 *==========================================================================*/
#define PASS(fmt, ...)  printf("  [通过] " fmt "\n", ##__VA_ARGS__)
#define FAIL(fmt, ...)  printf("  [失败] " fmt "\n", ##__VA_ARGS__)
#define SEP()           printf("\n" "----------------------------------------\n\n")

/*==========================================================================
 * 测试函数
 *==========================================================================*/

static int test_init(void) {
    return init_database() == STATUS_OK ? STATUS_OK : STATUS_DB_ERROR;
}

static int test_register(void) {
    const char *json =
        "{\"username\":\"testuser\",\"password\":\"123456\"}";
    int rc = register_user(json);
    // STATUS_EXISTS 也算通过（重复运行时不报错）
    return (rc == STATUS_OK || rc == STATUS_EXISTS) ? STATUS_OK : rc;
}

static int test_login(void) {
    const char *json =
        "{\"username\":\"testuser\",\"password\":\"123456\"}";
    User *user = NULL;
    int rc = login_user(json, &user);
    if (rc == STATUS_OK) {
        printf("    [信息] 用户ID=%d, 用户名=%s, 资料完善=%d\n",
               user->id, user->username, user->is_profile_complete);
        free(user);
    }
    return rc;
}

static int test_add_book(void) {
    const char *json =
        "{\"name\":\"C程序设计语言\","
        "\"author\":\"Brian W. Kernighan\","
        "\"category\":\"计算机\","
        "\"condition\":\"九成新\","
        "\"price\":45.50,"
        "\"stock\":3,"
        "\"userId\":1,"
        "\"image\":\"https://example.com/book.jpg\"}";
    int book_id = add_book(json);
    printf("    [信息] 新书ID=%d\n", book_id);
    return book_id > 0 ? STATUS_OK : STATUS_DB_ERROR;
}

static int test_get_all_books(void) {
    Book *head = NULL;
    int count = 0;
    get_all_books(&head, &count);
    printf("    共 %d 本在售图书:\n", count);
    for (Book *p = head; p; p = p->next)
        printf("      [%d] %-20s | %s | ¥%.2f\n",
               p->id, p->name, p->author, p->price);
    FREE_LIST(head, Book);
    return STATUS_OK;
}

static int test_get_book_by_id(void) {
    Book *book = NULL;
    int rc = get_book_by_id(1, &book);
    if (rc == STATUS_OK) {
        printf("    [信息] 书名=%s, 作者=%s, 价格=¥%.2f\n",
               book->name, book->author, book->price);
        free(book);
    }
    return rc;
}

static int test_add_collect(void) {
    const char *json = "{\"userId\":1,\"bookId\":1}";
    int rc = add_collect(json);
    return (rc == STATUS_OK || rc == STATUS_EXISTS) ? STATUS_OK : rc;
}

static int test_get_collect(void) {
    Book *head = NULL;
    int count = 0;
    get_collect_books(1, &head, &count);
    printf("    收藏列表(%d本):\n", count);
    for (Book *p = head; p; p = p->next)
        printf("      [%d] %s\n", p->id, p->name);
    FREE_LIST(head, Book);
    return STATUS_OK;
}

static int test_update_profile(void) {
    const char *json =
        "{\"userId\":1,\"name\":\"张三\",\"class\":\"软件211\","
        "\"studentId\":\"20210001\",\"avatar\":\"\"}";
    return update_user_profile(json);
}

static int test_get_profile(void) {
    UserProfile *profile = NULL;
    int rc = get_user_profile(1, &profile);
    if (rc == STATUS_OK) {
        printf("    [信息] 姓名=%s, 班级=%s, 学号=%s\n",
               profile->name, profile->class_name, profile->student_id);
        free(profile);
    }
    return rc;
}

static int test_purchase(void) {
    const char *json = "{\"userId\":1,\"bookId\":1}";
    int rc = purchase_book(json);
    return (rc == STATUS_OK || rc == STATUS_OUT_OF_STOCK) ? STATUS_OK : rc;
}

static int test_published(void) {
    Book *head = NULL;
    int count = 0;
    get_published_books(1, &head, &count);
    printf("    已发布(%d本):\n", count);
    for (Book *p = head; p; p = p->next)
        printf("      [%d] %s (库存=%d)\n", p->id, p->name, p->stock);
    FREE_LIST(head, Book);
    return STATUS_OK;
}

static int test_purchased(void) {
    Book *head = NULL;
    int count = 0;
    get_purchased_books(1, &head, &count);
    printf("    已购买(%d本):\n", count);
    for (Book *p = head; p; p = p->next)
        printf("      [%d] %s\n", p->id, p->name);
    FREE_LIST(head, Book);
    return STATUS_OK;
}

/*==========================================================================
 * 测试注册表 —— 函数指针数组
 *==========================================================================*/

static const TestItem test_table[] = {
    { "初始化数据库",    test_init,           1 },
    { "用户注册",        test_register,       1 },
    { "用户登录",        test_login,          1 },
    { "添加图书",        test_add_book,       1 },
    { "获取所有图书",    test_get_all_books,  0 },
    { "按ID获取图书",    test_get_book_by_id, 0 },
    { "收藏图书",        test_add_collect,    0 },
    { "获取收藏列表",    test_get_collect,    0 },
    { "更新用户资料",    test_update_profile, 0 },
    { "获取用户资料",    test_get_profile,    0 },
    { "购买图书",        test_purchase,       0 },
    { "已发布列表",      test_published,      0 },
    { "已购买列表",      test_purchased,      0 },
};

/*==========================================================================
 * 主入口
 *==========================================================================*/

int main(void) {
    // UTF-8 控制台输出
    SetConsoleOutputCP(CP_UTF8);

    size_t total = sizeof(test_table) / sizeof(test_table[0]);
    int passed = 0, failed = 0;

    puts("========================================");
    puts("     二手图书平台 - 后端功能测试");
    puts("========================================\n");

    for (size_t i = 0; i < total; i++) {
        printf("[测试 %-2zu / %-2zu] %s\n", i + 1, total, test_table[i].name);

        int rc = test_table[i].func();

        if (rc == STATUS_OK) {
            PASS("");
            passed++;
        } else {
            FAIL("返回码 = %d", rc);
            failed++;
            if (test_table[i].required) {
                printf("\n  !!! 关键测试失败，终止执行。\n");
                close_database();
                printf("\n按任意键退出...");
                getchar();
                return 1;
            }
        }
    }

    SEP();

    printf("测试结果: %d 通过, %d 失败, 共 %zu 项\n", passed, failed, total);

    close_database();

    printf("\n按任意键退出...");
    getchar();
    return failed > 0 ? 1 : 0;
}