/*
 * 二手图书平台 - HTTP服务器 (精简重构版)
 * 核心改进:
 *   1. 路由分发表 + 函数指针 —— 替代长 if-else 链
 *   2. 辅助函数抽取公共逻辑
 *   3. 链表遍历统一生成 JSON
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#include "database.h"

#pragma comment(lib, "ws2_32.lib")

#define PORT         8080
#define BUFFER_SIZE  8192
#define MAX_URL      256

/*==========================================================================
 * 辅助函数
 *==========================================================================*/

/* 发送 HTTP + JSON 响应 */
static void send_json(SOCKET sock, const char *json) {
    char buf[BUFFER_SIZE];
    snprintf(buf, sizeof(buf),
             "HTTP/1.1 200 OK\r\n"
             "Content-Type: application/json; charset=utf-8\r\n"
             "Access-Control-Allow-Origin: *\r\n"
             "Access-Control-Allow-Methods: GET, POST\r\n"
             "Access-Control-Allow-Headers: Content-Type\r\n"
             "\r\n%s", json);
    send(sock, buf, (int)strlen(buf), 0);
}

/* 将 Book 链表转为 JSON 数组字符串（调用者需 free 返回值） */
static char* book_list_to_json(Book *head, int count) {
    char *buf = (char*)malloc(BUFFER_SIZE);
    if (!buf) return NULL;
    buf[0] = '\0';

    strcat(buf, "{\"code\": 200, \"data\": [");
    Book *p = head;
    for (int i = 0; p; p = p->next, i++) {
        if (i > 0) strcat(buf, ",");
        char item[512];
        snprintf(item, sizeof(item),
                 "{\"id\": %d, \"name\": \"%s\", \"author\": \"%s\", "
                 "\"category\": \"%s\", \"condition\": \"%s\", "
                 "\"price\": %.2f, \"stock\": %d, \"images\": [\"%s\"]}",
                 p->id, p->name, p->author,
                 p->category, p->condition,
                 p->price, p->stock, p->image_url);
        strcat(buf, item);
    }
    strcat(buf, "]}");
    return buf;
}

/* 从 URL 中提取 userId 参数值 */
static int url_get_userid(const char *request) {
    const char *p = strstr(request, "userId=");
    return p ? atoi(p + 7) : 0;
}

/* 解析 HTTP 请求首行: "GET /path HTTP/1.1" */
static void parse_first_line(const char *req, char *method, char *path) {
    sscanf(req, "%7s %255s", method, path);
    // 截断路径中的查询参数
    char *q = strchr(path, '?');
    if (q) *q = '\0';
}

/* 从 HTTP 请求中提取 body（\r\n\r\n 之后的部分） */
static const char* get_body(const char *req) {
    const char *p = strstr(req, "\r\n\r\n");
    return p ? p + 4 : "";
}

/*==========================================================================
 * 路由处理函数（函数指针类型: RouteHandler）
 * 统一签名: char* handler(const char *body)
 * 返回: JSON 字符串（调用者需 free）
 *==========================================================================*/

static char* handle_register(const char *body) {
    char *res = (char*)malloc(256);
    int rc = register_user(body);
    snprintf(res, 256, "{\"code\": %d, \"message\": \"%s\"}",
             rc == STATUS_OK ? 200 : (rc == STATUS_EXISTS ? 400 : 500),
             rc == STATUS_OK ? "注册成功" :
             rc == STATUS_EXISTS ? "用户名已存在" : "注册失败");
    return res;
}

static char* handle_login(const char *body) {
    char *res = (char*)malloc(512);
    User *user = NULL;
    int rc = login_user(body, &user);
    if (rc == STATUS_OK) {
        snprintf(res, 512,
                 "{\"code\": 200, \"message\": \"登录成功\", "
                 "\"data\": {\"id\": %d, \"username\": \"%s\", \"isProfileComplete\": %d}}",
                 user->id, user->username, user->is_profile_complete);
        free(user);
    } else {
        snprintf(res, 256, "{\"code\": 401, \"message\": \"用户名或密码错误\"}");
    }
    return res;
}

static char* handle_profile_get(const char *body) {
    // GET 请求无 body，需要特殊处理 —— 此函数不直接使用
    (void)body;
    char *res = (char*)malloc(128);
    snprintf(res, 128, "{\"code\": 404, \"message\": \"请使用 GET 方法\"}");
    return res;
}

static char* handle_profile_update(const char *body) {
    char *res = (char*)malloc(128);
    int rc = update_user_profile(body);
    snprintf(res, 128, "{\"code\": %d, \"message\": \"%s\"}",
             rc == STATUS_OK ? 200 : 500,
             rc == STATUS_OK ? "更新成功" : "更新失败");
    return res;
}

static char* handle_books_get(const char *body) {
    (void)body;
    Book *head = NULL;
    int count = 0;
    get_all_books(&head, &count);
    char *res = book_list_to_json(head, count);
    FREE_LIST(head, Book);
    return res;
}

static char* handle_books_post(const char *body) {
    char *res = (char*)malloc(256);
    int book_id = add_book(body);
    snprintf(res, 256,
             "{\"code\": %d, \"message\": \"%s\", \"data\": {\"id\": %d}}",
             book_id > 0 ? 200 : 500,
             book_id > 0 ? "发布成功" : "发布失败",
             book_id);
    return res;
}

static char* handle_collect_post(const char *body) {
    char *res = (char*)malloc(128);
    int rc = add_collect(body);
    snprintf(res, 128, "{\"code\": %d, \"message\": \"%s\"}",
             rc == STATUS_OK ? 200 : 500,
             rc == STATUS_OK ? "收藏成功" : "收藏失败");
    return res;
}

static char* handle_purchase(const char *body) {
    char *res = (char*)malloc(128);
    int rc = purchase_book(body);
    snprintf(res, 128, "{\"code\": %d, \"message\": \"%s\"}",
             rc == STATUS_OK ? 200 : (rc == STATUS_OUT_OF_STOCK ? 400 : 500),
             rc == STATUS_OK ? "购买成功" :
             rc == STATUS_OUT_OF_STOCK ? "库存不足" : "购买失败");
    return res;
}

/*==========================================================================
 * 特殊路由处理（GET 带 userId 参数 + 动态路径）
 *==========================================================================*/

/* 获取个人资料 */
static void do_profile_get(SOCKET sock, const char *request) {
    char *res = (char*)malloc(512);
    int uid = url_get_userid(request);
    if (uid <= 0) {
        snprintf(res, 512, "{\"code\": 400, \"message\": \"缺少 userId 参数\"}");
    } else {
        UserProfile *profile = NULL;
        if (get_user_profile(uid, &profile) == STATUS_OK) {
            snprintf(res, 512,
                     "{\"code\": 200, \"data\": {"
                     "\"name\": \"%s\", \"class\": \"%s\", "
                     "\"studentId\": \"%s\", \"avatar\": \"%s\"}}",
                     profile->name, profile->class_name,
                     profile->student_id, profile->avatar);
            free(profile);
        } else {
            snprintf(res, 512, "{\"code\": 404, \"message\": \"未找到用户资料\"}");
        }
    }
    send_json(sock, res);
    free(res);
}

/* 获取收藏/已发布/已购买 列表 */
static void do_book_list_for_user(SOCKET sock, const char *request,
                                  const char *path,
                                  int (*getter)(int, Book**, int*)) {
    int uid = url_get_userid(request);
    if (uid <= 0) {
        send_json(sock, "{\"code\": 400, \"message\": \"缺少 userId 参数\"}");
        return;
    }
    Book *head = NULL;
    int count = 0;
    getter(uid, &head, &count);
    char *json = book_list_to_json(head, count);
    send_json(sock, json ? json : "{\"code\": 500, \"message\": \"内存不足\"}");
    free(json);
    FREE_LIST(head, Book);
}

/* 获取单个图书详情 */
static void do_book_detail(SOCKET sock, const char *path) {
    char *res = (char*)malloc(512);
    int book_id = atoi(path + 11);  // 跳过 "/api/books/"
    Book *book = NULL;
    if (get_book_by_id(book_id, &book) == STATUS_OK) {
        snprintf(res, 512,
                 "{\"code\": 200, \"data\": {"
                 "\"id\": %d, \"name\": \"%s\", \"author\": \"%s\", "
                 "\"category\": \"%s\", \"condition\": \"%s\", "
                 "\"price\": %.2f, \"stock\": %d, \"images\": [\"%s\"]}}",
                 book->id, book->name, book->author,
                 book->category, book->condition,
                 book->price, book->stock, book->image_url);
        free(book);
    } else {
        snprintf(res, 512, "{\"code\": 404, \"message\": \"图书不存在\"}");
    }
    send_json(sock, res);
    free(res);
}

/*==========================================================================
 * 路由分发表
 *==========================================================================*/

static const Route g_routes[] = {
    { "/api/users/register", "POST", handle_register },
    { "/api/users/login",    "POST", handle_login    },
    { "/api/users/profile",  "POST", handle_profile_update },
    { "/api/books",          "GET",  handle_books_get  },
    { "/api/books",          "POST", handle_books_post },
    { "/api/collect",        "POST", handle_collect_post },
    { "/api/purchase",       "POST", handle_purchase },
};

static const size_t g_route_count = sizeof(g_routes) / sizeof(g_routes[0]);

/*==========================================================================
 * 请求分发器
 *==========================================================================*/

static void handle_client(SOCKET sock, const char *request) {
    char method[8] = {0}, path[MAX_URL] = {0};
    parse_first_line(request, method, path);

    printf(">>> %s %s\n", method, path);

    // 1. OPTIONS 预检
    if (strcmp(method, "OPTIONS") == 0) {
        const char *resp =
            "HTTP/1.1 200 OK\r\n"
            "Access-Control-Allow-Origin: *\r\n"
            "Access-Control-Allow-Methods: GET, POST\r\n"
            "Access-Control-Allow-Headers: Content-Type\r\n"
            "Content-Length: 0\r\n\r\n";
        send(sock, resp, (int)strlen(resp), 0);
        return;
    }

    // 2. 特殊 GET 路由（带 userId 参数）
    if (strcmp(method, "GET") == 0) {
        if (strcmp(path, "/api/users/profile") == 0) {
            do_profile_get(sock, request);
            return;
        }
        if (strcmp(path, "/api/collect") == 0) {
            do_book_list_for_user(sock, request, path, get_collect_books);
            return;
        }
        if (strcmp(path, "/api/published") == 0) {
            do_book_list_for_user(sock, request, path, get_published_books);
            return;
        }
        if (strcmp(path, "/api/purchased") == 0) {
            do_book_list_for_user(sock, request, path, get_purchased_books);
            return;
        }
        if (strncmp(path, "/api/books/", 11) == 0 && strlen(path) > 11) {
            do_book_detail(sock, path);
            return;
        }
    }

    // 3. 路由表匹配
    for (size_t i = 0; i < g_route_count; i++) {
        if (strcmp(path, g_routes[i].path) == 0 &&
            strcmp(method, g_routes[i].method) == 0) {
            const char *body = strcmp(method, "POST") == 0
                               ? get_body(request) : "";
            char *json = g_routes[i].handler(body);
            send_json(sock, json);
            free(json);
            return;
        }
    }

    // 4. 未匹配
    send_json(sock, "{\"code\": 404, \"message\": \"接口不存在\"}");
}

/*==========================================================================
 * 主函数
 *==========================================================================*/

int main(void) {
    SetConsoleOutputCP(CP_UTF8);

    WSADATA wsa;
    SOCKET server_sock, client_sock;
    struct sockaddr_in srv_addr, cli_addr;
    int cli_len = sizeof(cli_addr);
    char buf[BUFFER_SIZE];

    puts("========================================");
    puts("  二手图书平台后端服务器 (v2.0 重构版)");
    puts("========================================\n");

    // 初始化 Winsock
    if (WSAStartup(MAKEWORD(2, 2), &wsa)) {
        fputs("Winsock 初始化失败!\n", stderr);
        return 1;
    }

    // 初始化数据库
    if (init_database() != STATUS_OK) {
        fputs("数据库初始化失败!\n", stderr);
        WSACleanup();
        return 1;
    }

    // 创建 socket
    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock == INVALID_SOCKET) {
        fputs("Socket 创建失败!\n", stderr);
        WSACleanup();
        return 1;
    }

    int opt = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR,
               (const char*)&opt, sizeof(opt));

    // 绑定
    memset(&srv_addr, 0, sizeof(srv_addr));
    srv_addr.sin_family      = AF_INET;
    srv_addr.sin_addr.s_addr = INADDR_ANY;
    srv_addr.sin_port        = htons(PORT);

    if (bind(server_sock, (struct sockaddr*)&srv_addr,
             sizeof(srv_addr)) == SOCKET_ERROR) {
        fprintf(stderr, "端口 %d 绑定失败!\n", PORT);
        closesocket(server_sock);
        WSACleanup();
        return 1;
    }

    // 监听
    if (listen(server_sock, 10) == SOCKET_ERROR) {
        fputs("监听失败!\n", stderr);
        closesocket(server_sock);
        WSACleanup();
        return 1;
    }

    printf("服务器就绪 —— http://localhost:%d\n", PORT);
    puts("按 Ctrl+C 停止\n");

    // 主循环
    for (int n = 1; ; n++) {
        client_sock = accept(server_sock,
                             (struct sockaddr*)&cli_addr, &cli_len);
        if (client_sock == INVALID_SOCKET) continue;

        printf("[#%d] 来自 %s\n", n, inet_ntoa(cli_addr.sin_addr));

        memset(buf, 0, sizeof(buf));
        int bytes = recv(client_sock, buf, sizeof(buf) - 1, 0);
        if (bytes > 0) handle_client(client_sock, buf);

        closesocket(client_sock);
    }

    closesocket(server_sock);
    close_database();
    WSACleanup();
    return 0;
}