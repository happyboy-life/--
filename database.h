#ifndef DATABASE_H
#define DATABASE_H

#include <sqlite3.h>

/*==========================================================================
 * 状态码枚举 —— 统一管理所有操作的返回值语义
 *==========================================================================*/
typedef enum {
    STATUS_OK              =  0,  // 操作成功
    STATUS_EXISTS          =  1,  // 资源已存在（用户名/收藏重复）
    STATUS_OUT_OF_STOCK    =  2,  // 库存不足
    STATUS_NOT_FOUND       = -1,  // 资源未找到
    STATUS_DB_ERROR        = -2,  // 数据库操作失败
    STATUS_INVALID_PARAM   = -3   // 参数不完整/非法
} StatusCode;

/*==========================================================================
 * 数据结构 —— 链表节点定义
 *==========================================================================*/

// 用户信息
typedef struct User {
    int    id;
    char   username[64];
    char   password[128];
    int    is_profile_complete;
    struct User *next;               // 链表指针
} User;

// 用户详细资料
typedef struct UserProfile {
    int    user_id;
    char   name[64];
    char   class_name[64];
    char   student_id[32];
    char   avatar[256];
    struct UserProfile *next;
} UserProfile;

// 图书信息（链表节点）
typedef struct Book {
    int    id;
    char   name[128];
    char   author[128];
    char   category[64];
    char   condition[32];
    float  price;
    int    stock;
    int    user_id;
    char   image_url[256];
    struct Book *next;               // 链表指针
} Book;

/*==========================================================================
 * 函数指针类型 —— 用于路由分发表
 *==========================================================================*/

// 路由处理函数：接收 JSON 请求体，返回 JSON 响应字符串（由调用者释放）
typedef char* (*RouteHandler)(const char *body);

// 带 URL 参数的路由处理函数
typedef char* (*RouteHandlerWithID)(int id, const char *query_params);

/*==========================================================================
 * 路由条目 —— 将路径、方法、处理函数绑定在一起
 *==========================================================================*/
typedef struct Route {
    const char  *path;               // 接口路径，如 "/api/books"
    const char  *method;             // 请求方法，"GET" 或 "POST"
    RouteHandler handler;            // 处理函数
} Route;

/*==========================================================================
 * 链表辅助宏 / 内联函数
 *==========================================================================*/

// 安全释放整个链表
#define FREE_LIST(head, type)  do {           \
    type *_p = (head), *_tmp;                 \
    while (_p) { _tmp = _p->next; free(_p); _p = _tmp; } \
    (head) = NULL;                            \
} while(0)

/*==========================================================================
 * 接口声明
 *==========================================================================*/

// 数据库生命周期
int  init_database(void);
void close_database(void);

// 用户操作
int  register_user(const char *json_data);
int  login_user(const char *json_data, User **out_user);
int  get_user_profile(int user_id, UserProfile **out_profile);
int  update_user_profile(const char *json_data);

// 图书操作
int  add_book(const char *json_data);
int  get_all_books(Book **out_books, int *out_count);
int  get_book_by_id(int book_id, Book **out_book);

// 收藏操作
int  add_collect(const char *json_data);
int  get_collect_books(int user_id, Book **out_books, int *out_count);

// 发布与购买
int  get_published_books(int user_id, Book **out_books, int *out_count);
int  get_purchased_books(int user_id, Book **out_books, int *out_count);
int  purchase_book(const char *json_data);

#endif /* DATABASE_H */