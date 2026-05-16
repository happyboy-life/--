/*
 * 二手图书平台 - HTTP服务器 (Windows Winsock2版本)
 * 作者: [你的名字]
 * 说明: 这是一个简单的HTTP服务器,用于处理前端请求
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#include "database.h"

#pragma comment(lib, "ws2_32.lib")

#define PORT 8080          // 服务器端口
#define BUFFER_SIZE 4096   // 缓冲区大小

// HTTP响应头(告诉浏览器返回的是JSON数据)
const char* http_header = 
    "HTTP/1.1 200 OK\r\n"
    "Content-Type: application/json; charset=utf-8\r\n"
    "Access-Control-Allow-Origin: *\r\n"
    "Access-Control-Allow-Methods: GET, POST\r\n"
    "Access-Control-Allow-Headers: Content-Type\r\n"
    "\r\n";

/*
 * 函数: 发送JSON响应给客户端
 * 参数: client_socket - 客户端socket
 *       json_data - 要发送的JSON字符串
 */
void send_response(SOCKET client_socket, const char* json_data) {
    char response[BUFFER_SIZE];
    snprintf(response, sizeof(response), "%s%s", http_header, json_data);
    send(client_socket, response, (int)strlen(response), 0);
}

/*
 * 函数: 从HTTP请求中提取方法(GET/POST)和路径
 * 参数: request - 完整的HTTP请求字符串
 *       method - 存放提取出的方法
 *       path - 存放提取出的路径
 *       body - 存放请求体(POST数据)
 */
void parse_request(const char* request, char* method, char* path, char* body) {
    // 提取请求方法 (GET 或 POST)
    int i = 0;
    while (request[i] != ' ' && i < 10) {
        method[i] = request[i];
        i++;
    }
    method[i] = '\0';

    // 提取请求路径
    i++; // 跳过空格
    int j = 0;
    while (request[i] != ' ' && request[i] != '?' && j < 256) {
        path[j] = request[i];
        i++;
        j++;
    }
    path[j] = '\0';

    // 提取请求体(POST数据在\r\n\r\n之后)
    const char* body_start = strstr(request, "\r\n\r\n");
    if (body_start && body) {
        strcpy(body, body_start + 4);
    } else if (body) {
        body[0] = '\0';
    }
}

/*
 * 函数: 从URL参数中提取userId的值
 * 例如: /api/books?userId=1 返回 1
 */
int get_user_id_from_url(const char* request) {
    const char* id_param = strstr(request, "userId=");
    if (id_param) {
        return atoi(id_param + 7);  // "userId=" 长度为7
    }
    return 0;
}

/*
 * 函数: 处理单个客户端请求
 * 这是服务器的核心逻辑,根据请求的路径调用不同的数据库函数
 */
void handle_client(SOCKET client_socket, const char* request) {
    char method[10], path[256], body[BUFFER_SIZE];
    memset(method, 0, sizeof(method));
    memset(path, 0, sizeof(path));
    memset(body, 0, sizeof(body));

    // 第一步: 解析请求
    parse_request(request, method, path, body);
    printf("收到请求: %s %s\n", method, path);

    char response[4096];

    // 第二步: 根据路径和方法路由到不同的处理函数

    // 1. 用户注册: POST /api/users/register
    if (strcmp(path, "/api/users/register") == 0 && strcmp(method, "POST") == 0) {
        int result = register_user(body);
        if (result == 0) {
            sprintf(response, "{\"code\": 200, \"message\": \"注册成功\"}");
        } else if (result == 1) {
            sprintf(response, "{\"code\": 400, \"message\": \"用户名已存在\"}");
        } else {
            sprintf(response, "{\"code\": 500, \"message\": \"注册失败\"}");
        }
    }
    // 2. 用户登录: POST /api/users/login
    else if (strcmp(path, "/api/users/login") == 0 && strcmp(method, "POST") == 0) {
        User user;
        int result = login_user(body, &user);
        if (result == 0) {
            sprintf(response, 
                "{\"code\": 200, \"message\": \"登录成功\", "
                "\"data\": {\"id\": %d, \"username\": \"%s\", \"isProfileComplete\": %d}}",
                user.id, user.username, user.is_profile_complete);
        } else {
            sprintf(response, "{\"code\": 401, \"message\": \"用户名或密码错误\"}");
        }
    }
    // 3. 获取用户资料: GET /api/users/profile?userId=X
    else if (strcmp(path, "/api/users/profile") == 0 && strcmp(method, "GET") == 0) {
        int user_id = get_user_id_from_url(request);
        UserProfile profile;
        if (user_id > 0 && get_user_profile(user_id, &profile) == 0) {
            sprintf(response,
                "{\"code\": 200, \"data\": {"
                "\"name\": \"%s\", \"class\": \"%s\", "
                "\"studentId\": \"%s\", \"avatar\": \"%s\"}}",
                profile.name, profile.class_name, profile.student_id,
                profile.avatar);
        } else {
            sprintf(response, "{\"code\": 404, \"message\": \"未找到用户资料\"}");
        }
    }
    // 4. 更新用户资料: POST /api/users/profile
    else if (strcmp(path, "/api/users/profile") == 0 && strcmp(method, "POST") == 0) {
        if (update_user_profile(body) == 0) {
            sprintf(response, "{\"code\": 200, \"message\": \"更新成功\"}");
        } else {
            sprintf(response, "{\"code\": 500, \"message\": \"更新失败\"}");
        }
    }
    // 5. 获取所有图书: GET /api/books
    else if (strcmp(path, "/api/books") == 0 && strcmp(method, "GET") == 0) {
        Book books[100];
        int count = get_all_books(books, 100);

        strcpy(response, "{\"code\": 200, \"data\": [");
        for (int i = 0; i < count; i++) {
            if (i > 0) strcat(response, ",");
            char book_json[512];
            sprintf(book_json,
                "{\"id\": %d, \"name\": \"%s\", \"author\": \"%s\", "
                "\"category\": \"%s\", \"condition\": \"%s\", "
                "\"price\": %.2f, \"stock\": %d, \"images\": [\"%s\"]}",
                books[i].id, books[i].name, books[i].author,
                books[i].category, books[i].condition,
                books[i].price, books[i].stock, books[i].image_url);
            strcat(response, book_json);
        }
        strcat(response, "]}");
    }
    // 6. 发布图书: POST /api/books
    else if (strcmp(path, "/api/books") == 0 && strcmp(method, "POST") == 0) {
        int book_id = add_book(body);
        if (book_id > 0) {
            sprintf(response, 
                "{\"code\": 200, \"message\": \"发布成功\", \"data\": {\"id\": %d}}", 
                book_id);
        } else {
            sprintf(response, "{\"code\": 500, \"message\": \"发布失败\"}");
        }
    }
    // 7. 获取单个图书详情: GET /api/books/1
    else if (strncmp(path, "/api/books/", 11) == 0 && strcmp(method, "GET") == 0) {
        int book_id = atoi(path + 11);  // 从路径中提取图书ID
        Book book;
        if (get_book_by_id(book_id, &book) == 0) {
            sprintf(response,
                "{\"code\": 200, \"data\": {"
                "\"id\": %d, \"name\": \"%s\", \"author\": \"%s\", "
                "\"category\": \"%s\", \"condition\": \"%s\", "
                "\"price\": %.2f, \"stock\": %d, \"images\": [\"%s\"]}}",
                book.id, book.name, book.author, book.category,
                book.condition, book.price, book.stock, book.image_url);
        } else {
            sprintf(response, "{\"code\": 404, \"message\": \"图书不存在\"}");
        }
    }
    // 8. 添加收藏: POST /api/collect
    else if (strcmp(path, "/api/collect") == 0 && strcmp(method, "POST") == 0) {
        if (add_collect(body) == 0) {
            sprintf(response, "{\"code\": 200, \"message\": \"收藏成功\"}");
        } else {
            sprintf(response, "{\"code\": 500, \"message\": \"收藏失败\"}");
        }
    }
    // 9. 获取收藏列表: GET /api/collect?userId=X
    else if (strcmp(path, "/api/collect") == 0 && strcmp(method, "GET") == 0) {
        int user_id = get_user_id_from_url(request);
        Book books[100];
        int count = get_collect_books(user_id, books, 100);

        strcpy(response, "{\"code\": 200, \"data\": [");
        for (int i = 0; i < count; i++) {
            if (i > 0) strcat(response, ",");
            char book_json[512];
            sprintf(book_json,
                "{\"id\": %d, \"name\": \"%s\", \"author\": \"%s\", "
                "\"category\": \"%s\", \"condition\": \"%s\", "
                "\"price\": %.2f, \"stock\": %d, \"images\": [\"%s\"]}",
                books[i].id, books[i].name, books[i].author,
                books[i].category, books[i].condition,
                books[i].price, books[i].stock, books[i].image_url);
            strcat(response, book_json);
        }
        strcat(response, "]}");
    }
    // 10. 获取我发布的图书: GET /api/published?userId=X
    else if (strcmp(path, "/api/published") == 0 && strcmp(method, "GET") == 0) {
        int user_id = get_user_id_from_url(request);
        Book books[100];
        int count = get_published_books(user_id, books, 100);

        strcpy(response, "{\"code\": 200, \"data\": [");
        for (int i = 0; i < count; i++) {
            if (i > 0) strcat(response, ",");
            char book_json[512];
            sprintf(book_json,
                "{\"id\": %d, \"name\": \"%s\", \"author\": \"%s\", "
                "\"category\": \"%s\", \"condition\": \"%s\", "
                "\"price\": %.2f, \"stock\": %d, \"images\": [\"%s\"]}",
                books[i].id, books[i].name, books[i].author,
                books[i].category, books[i].condition,
                books[i].price, books[i].stock, books[i].image_url);
            strcat(response, book_json);
        }
        strcat(response, "]}");
    }
    // 11.5. 购买图书: POST /api/purchase
    else if (strcmp(path, "/api/purchase") == 0 && strcmp(method, "POST") == 0) {
        int result = purchase_book(body);
        if (result == 0) {
            sprintf(response, "{\"code\": 200, \"message\": \"购买成功\"}");
        } else if (result == 2) {
            sprintf(response, "{\"code\": 400, \"message\": \"库存不足\"}");
        } else {
            sprintf(response, "{\"code\": 500, \"message\": \"购买失败\"}");
        }
    }
    // 11. 获取我购买的图书: GET /api/purchased?userId=X
    else if (strcmp(path, "/api/purchased") == 0 && strcmp(method, "GET") == 0) {
        int user_id = get_user_id_from_url(request);
        Book books[100];
        int count = get_purchased_books(user_id, books, 100);

        strcpy(response, "{\"code\": 200, \"data\": [");
        for (int i = 0; i < count; i++) {
            if (i > 0) strcat(response, ",");
            char book_json[512];
            sprintf(book_json,
                "{\"id\": %d, \"name\": \"%s\", \"author\": \"%s\", "
                "\"category\": \"%s\", \"condition\": \"%s\", "
                "\"price\": %.2f, \"stock\": %d, \"images\": [\"%s\"]}",
                books[i].id, books[i].name, books[i].author,
                books[i].category, books[i].condition,
                books[i].price, books[i].stock, books[i].image_url);
            strcat(response, book_json);
        }
        strcat(response, "]}");
    }
    // 处理CORS预检请求
    else if (strcmp(method, "OPTIONS") == 0) {
        const char* options_response = 
            "HTTP/1.1 200 OK\r\n"
            "Access-Control-Allow-Origin: *\r\n"
            "Access-Control-Allow-Methods: GET, POST\r\n"
            "Access-Control-Allow-Headers: Content-Type\r\n"
            "Content-Length: 0\r\n"
            "\r\n";
        send(client_socket, options_response, (int)strlen(options_response), 0);
        return;  // 直接返回,不调用send_response
    }
    // 其他未知路径返回404
    else {
        sprintf(response, "{\"code\": 404, \"message\": \"接口不存在\"}");
    }

    // 第三步: 发送响应
    send_response(client_socket, response);
}

/*
 * 主函数: 程序的入口
 * 流程: 初始化Winsock -> 创建socket -> 绑定端口 -> 监听 -> 接受连接 -> 处理请求
 */
int main() {
    SetConsoleOutputCP(CP_UTF8);  // 设置控制台输出为UTF-8，解决中文乱码

    WSADATA wsa_data;
    SOCKET server_socket, client_socket;
    struct sockaddr_in server_addr, client_addr;
    int client_len = sizeof(client_addr);
    char buffer[BUFFER_SIZE];

    printf("========================================\n");
    printf("  二手图书平台后端服务器\n");
    printf("========================================\n");
    printf("\n");
    printf("  请选择操作：\n");
    printf("    [1] 一键编译并启动服务器（推荐）\n");
    printf("    [2] 仅编译（生成 server.exe）\n");
    printf("    [3] 测试数据库功能\n");
    printf("    [4] 启动服务器\n");
    printf("    [5] 打开前端页面（login.html）\n");
    printf("    [6] 查看使用说明\n");
    printf("    [0] 退出\n");
    printf("\n");
    printf("  提示：请通过 start.bat 选择功能，或直接运行 server.exe 启动服务器\n");
    printf("========================================\n\n");

    // 第零步: 初始化Winsock
    printf("[0] 正在初始化Winsock...\n");
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        printf("Winsock初始化失败!\n");
        return 1;
    }
    printf("    Winsock初始化成功!\n\n");

    // 第一步: 初始化数据库
    printf("[1] 正在初始化数据库...\n");
    if (init_database() != 0) {
        printf("数据库初始化失败!\n");
        WSACleanup();
        return 1;
    }
    printf("    数据库初始化成功!\n\n");

    // 第二步: 创建socket(相当于创建一个电话)
    printf("[2] 正在创建服务器...\n");
    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket == INVALID_SOCKET) {
        printf("Socket创建失败! 错误码: %d\n", WSAGetLastError());
        WSACleanup();
        return 1;
    }

    // 设置地址重用(允许重启时立即使用相同端口)
    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    // 第三步: 配置服务器地址
    printf("[3] 正在配置服务器地址...\n");
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;           // IPv4
    server_addr.sin_addr.s_addr = INADDR_ANY;   // 监听所有网卡
    server_addr.sin_port = htons(PORT);         // 设置端口

    // 第四步: 绑定(把socket和端口关联起来)
    printf("[4] 正在绑定端口 %d...\n", PORT);
    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        printf("端口绑定失败!可能端口已被占用。错误码: %d\n", WSAGetLastError());
        closesocket(server_socket);
        WSACleanup();
        return 1;
    }

    // 第五步: 监听(开始等待客户端连接)
    printf("[5] 正在监听连接...\n");
    if (listen(server_socket, 10) == SOCKET_ERROR) {
        printf("监听失败! 错误码: %d\n", WSAGetLastError());
        closesocket(server_socket);
        WSACleanup();
        return 1;
    }

    printf("    监听启动成功!\n\n");
    printf("[6] 服务器就绪，等待客户端连接...\n");
    printf("========================================\n");
    printf("  服务器运行中...\n");
    printf("  端口: %d\n", PORT);
    printf("  访问: http://localhost:%d\n", PORT);
    printf("  按 Ctrl+C 停止服务器\n");
    printf("========================================\n\n");

    // 第六步: 循环接受客户端连接
    int connection_count = 0;
    while (1) {
        // 接受新连接(阻塞等待,直到有客户端连接)
        client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &client_len);

        if (client_socket == INVALID_SOCKET) {
            printf("接受连接失败, 错误码: %d\n", WSAGetLastError());
            continue;
        }

        connection_count++;
        printf("[请求 %d] 来自 %s\n", 
               connection_count, 
               inet_ntoa(client_addr.sin_addr));

        // 接收客户端发送的数据
        memset(buffer, 0, sizeof(buffer));
        int bytes_read = recv(client_socket, buffer, sizeof(buffer) - 1, 0);

        if (bytes_read > 0) {
            // 处理请求
            handle_client(client_socket, buffer);
        }

        // 关闭连接
        closesocket(client_socket);
    }

    // 关闭服务器socket(实际上不会执行到这里,因为是无限循环)
    closesocket(server_socket);
    WSACleanup();
    return 0;
}