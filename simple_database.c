#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sqlite3.h>
#include "database.h"

/*==========================================================================
 * 全局变量与辅助宏
 *==========================================================================*/
static sqlite3* g_db = NULL;   // 全局数据库句柄（用 g_ 前缀明确表示全局变量）

// 安全释放 SQLite 错误信息
#define SAFE_FREE_ERR(e)  do { if (e) { sqlite3_free(e); (e) = NULL; } } while(0)

/*==========================================================================
 * 内联辅助函数 —— 减少重复代码
 *==========================================================================*/

/*
 * 从 JSON 字符串中提取指定键的值
 * 支持两种格式: "key":"value" 和 "key":number
 * 返回: out_buf 的指针（方便链式调用），未找到则返回空串
 */
static const char* json_extract(const char *json, const char *key,
                                char *out_buf, size_t buf_size) {
    char pattern[128];
    char *pos;
    size_t i;

    if (!json || !key || !out_buf || !buf_size) {
        if (out_buf) out_buf[0] = '\0';
        return out_buf;
    }

    // 先尝试带引号的字符串值: "key":"..."
    snprintf(pattern, sizeof(pattern), "\"%s\":\"", key);
    pos = strstr((char*)json, pattern);
    if (pos) {
        pos += strlen(pattern);
        for (i = 0; *pos && *pos != '"' && i < buf_size - 1; i++)
            out_buf[i] = *pos++;
        out_buf[i] = '\0';
        return out_buf;
    }

    // 再尝试不带引号的数值: "key":number
    snprintf(pattern, sizeof(pattern), "\"%s\":", key);
    pos = strstr((char*)json, pattern);
    if (pos) {
        pos += strlen(pattern);
        while (*pos == ' ' || *pos == ':') pos++;  // 跳过空白和冒号
        for (i = 0; *pos && *pos != ',' && *pos != '}' && *pos != ']'
             && i < buf_size - 1; pos++)
            if (*pos != ' ') out_buf[i++] = *pos;
        out_buf[i] = '\0';
        return out_buf;
    }

    out_buf[0] = '\0';
    return out_buf;
}

/*
 * 执行 SQL 语句（无返回值）
 * 成功返回 0，失败返回 -1
 */
static int db_exec_simple(const char *sql) {
    char *err = NULL;
    int rc = sqlite3_exec(g_db, sql, NULL, NULL, &err);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[DB] SQL错误: %s\n  SQL: %s\n", err ? err : "unknown", sql);
        SAFE_FREE_ERR(err);
        return STATUS_DB_ERROR;
    }
    return STATUS_OK;
}

/*
 * 将单行结果集映射到 Book 结构体（减少 6 处重复的列读取逻辑）
 */
static void stmt_to_book(sqlite3_stmt *stmt, Book *book) {
    book->id     = sqlite3_column_int(stmt, 0);
    strcpy(book->name,      (const char*)sqlite3_column_text(stmt, 1));
    strcpy(book->author,    (const char*)sqlite3_column_text(stmt, 2));
    strcpy(book->category,  (const char*)sqlite3_column_text(stmt, 3));
    strcpy(book->condition, (const char*)sqlite3_column_text(stmt, 4));
    book->price  = (float)sqlite3_column_double(stmt, 5);
    book->stock  = sqlite3_column_int(stmt, 6);
    strcpy(book->image_url, (const char*)sqlite3_column_text(stmt, 7));
}

/*
 * 从 SQL 查询构建 Book 链表
 * 返回: 链表头指针（调用者负责用 FREE_LIST 释放）
 */
static Book* build_book_list(const char *sql, int *out_count) {
    sqlite3_stmt *stmt = NULL;
    Book *head = NULL, *tail = NULL, *node;
    int count = 0;

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        if (out_count) *out_count = 0;
        return NULL;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        node = (Book*)calloc(1, sizeof(Book));
        if (!node) break;
        stmt_to_book(stmt, node);

        // 尾插法构建链表
        if (!head) head = tail = node;
        else { tail->next = node; tail = node; }
        count++;
    }
    sqlite3_finalize(stmt);

    if (out_count) *out_count = count;
    return head;
}

/*==========================================================================
 * 数据库生命周期
 *==========================================================================*/

int init_database(void) {
    int rc = sqlite3_open("bookstore.db", &g_db);
    if (rc) {
        fprintf(stderr, "[DB] 无法打开数据库: %s\n", sqlite3_errmsg(g_db));
        return STATUS_DB_ERROR;
    }

    // 使用数组驱动的方式创建表 —— 比逐一 exec 更清晰
    const char *schemas[] = {
        "CREATE TABLE IF NOT EXISTS users ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "username TEXT UNIQUE NOT NULL, "
        "password TEXT NOT NULL, "
        "is_profile_complete INTEGER DEFAULT 0);",

        "CREATE TABLE IF NOT EXISTS books ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "name TEXT NOT NULL, "
        "author TEXT, "
        "category TEXT, "
        "condition TEXT, "
        "price REAL, "
        "stock INTEGER DEFAULT 1, "
        "user_id INTEGER, "
        "image_url TEXT);",

        "CREATE TABLE IF NOT EXISTS collects ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "user_id INTEGER, "
        "book_id INTEGER);",

        "CREATE TABLE IF NOT EXISTS user_profiles ("
        "user_id INTEGER PRIMARY KEY, "
        "name TEXT, "
        "class_name TEXT, "
        "student_id TEXT, "
        "avatar TEXT);",

        "CREATE TABLE IF NOT EXISTS purchases ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "user_id INTEGER, "
        "book_id INTEGER);"
    };

    size_t n = sizeof(schemas) / sizeof(schemas[0]);
    for (size_t i = 0; i < n; i++) {
        if (db_exec_simple(schemas[i]) != STATUS_OK) return STATUS_DB_ERROR;
    }

    puts("[DB] 数据库初始化完成");
    return STATUS_OK;
}

void close_database(void) {
    if (g_db) { sqlite3_close(g_db); g_db = NULL; }
}

/*==========================================================================
 * 用户操作
 *==========================================================================*/

int register_user(const char *json_data) {
    char username[64] = {0}, password[128] = {0};
    json_extract(json_data, "username", username, sizeof(username));
    json_extract(json_data, "password", password, sizeof(password));

    if (!username[0] || !password[0]) return STATUS_INVALID_PARAM;

    // 检查是否已存在
    char sql[256];
    sqlite3_stmt *stmt = NULL;
    snprintf(sql, sizeof(sql),
             "SELECT id FROM users WHERE username='%s';", username);
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            sqlite3_finalize(stmt);
            return STATUS_EXISTS;
        }
        sqlite3_finalize(stmt);
    }

    // 插入
    snprintf(sql, sizeof(sql),
             "INSERT INTO users (username, password) VALUES ('%s', '%s');",
             username, password);
    return db_exec_simple(sql);
}

int login_user(const char *json_data, User **out_user) {
    char username[64] = {0}, password[128] = {0};
    json_extract(json_data, "username", username, sizeof(username));
    json_extract(json_data, "password", password, sizeof(password));

    if (!username[0] || !password[0]) return STATUS_INVALID_PARAM;

    char sql[256];
    sqlite3_stmt *stmt = NULL;
    snprintf(sql, sizeof(sql),
             "SELECT id, username, is_profile_complete "
             "FROM users WHERE username='%s' AND password='%s';",
             username, password);

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK)
        return STATUS_DB_ERROR;

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        // 在堆上分配 User，由调用者释放
        User *u = (User*)calloc(1, sizeof(User));
        if (!u) { sqlite3_finalize(stmt); return STATUS_DB_ERROR; }
        u->id                 = sqlite3_column_int(stmt, 0);
        strcpy(u->username,   (const char*)sqlite3_column_text(stmt, 1));
        u->is_profile_complete = sqlite3_column_int(stmt, 2);
        sqlite3_finalize(stmt);
        *out_user = u;
        return STATUS_OK;
    }

    sqlite3_finalize(stmt);
    return STATUS_NOT_FOUND;
}

int get_user_profile(int user_id, UserProfile **out_profile) {
    char sql[256];
    sqlite3_stmt *stmt = NULL;
    snprintf(sql, sizeof(sql),
             "SELECT user_id, name, class_name, student_id, avatar "
             "FROM user_profiles WHERE user_id=%d;", user_id);

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK)
        return STATUS_DB_ERROR;

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        UserProfile *p = (UserProfile*)calloc(1, sizeof(UserProfile));
        if (!p) { sqlite3_finalize(stmt); return STATUS_DB_ERROR; }
        p->user_id = sqlite3_column_int(stmt, 0);
        strcpy(p->name,       (const char*)sqlite3_column_text(stmt, 1));
        strcpy(p->class_name, (const char*)sqlite3_column_text(stmt, 2));
        strcpy(p->student_id, (const char*)sqlite3_column_text(stmt, 3));
        strcpy(p->avatar,     (const char*)sqlite3_column_text(stmt, 4));
        sqlite3_finalize(stmt);
        *out_profile = p;
        return STATUS_OK;
    }

    sqlite3_finalize(stmt);
    return STATUS_NOT_FOUND;
}

int update_user_profile(const char *json_data) {
    char uid_str[16] = {0}, name[64] = {0}, class_name[64] = {0};
    char student_id[32] = {0}, avatar[256] = {0};

    json_extract(json_data, "userId",    uid_str,     sizeof(uid_str));
    json_extract(json_data, "name",      name,        sizeof(name));
    json_extract(json_data, "class",     class_name,  sizeof(class_name));
    json_extract(json_data, "studentId", student_id,  sizeof(student_id));
    json_extract(json_data, "avatar",    avatar,      sizeof(avatar));

    int user_id = atoi(uid_str);
    if (user_id <= 0) return STATUS_INVALID_PARAM;

    char sql[512];
    snprintf(sql, sizeof(sql),
             "INSERT OR REPLACE INTO user_profiles "
             "(user_id, name, class_name, student_id, avatar) "
             "VALUES (%d, '%s', '%s', '%s', '%s');",
             user_id, name, class_name, student_id, avatar);

    if (db_exec_simple(sql) != STATUS_OK) return STATUS_DB_ERROR;

    // 标记资料已完善
    snprintf(sql, sizeof(sql),
             "UPDATE users SET is_profile_complete=1 WHERE id=%d;", user_id);
    db_exec_simple(sql);  // 忽略此步错误（不影响主流程）

    return STATUS_OK;
}

/*==========================================================================
 * 图书操作
 *==========================================================================*/

int add_book(const char *json_data) {
    char name[128] = {0}, author[128] = {0}, category[64] = {0};
    char condition[32] = {0}, price_str[32] = {0}, stock_str[16] = {0};
    char uid_str[16] = {0}, image[256] = {0};

    json_extract(json_data, "name",      name,       sizeof(name));
    json_extract(json_data, "author",    author,     sizeof(author));
    json_extract(json_data, "category",  category,   sizeof(category));
    json_extract(json_data, "condition", condition,  sizeof(condition));
    json_extract(json_data, "price",     price_str,  sizeof(price_str));
    json_extract(json_data, "stock",     stock_str,  sizeof(stock_str));
    json_extract(json_data, "userId",    uid_str,    sizeof(uid_str));
    json_extract(json_data, "image",     image,      sizeof(image));

    if (!name[0]) return STATUS_INVALID_PARAM;

    float price  = (float)atof(price_str);
    int   stock  = atoi(stock_str);
    int   user_id = atoi(uid_str);

    char sql[512];
    snprintf(sql, sizeof(sql),
             "INSERT INTO books "
             "(name, author, category, condition, price, stock, user_id, image_url) "
             "VALUES ('%s', '%s', '%s', '%s', %.2f, %d, %d, '%s');",
             name, author, category, condition, price, stock, user_id, image);

    if (db_exec_simple(sql) != STATUS_OK) return STATUS_DB_ERROR;

    return (int)sqlite3_last_insert_rowid(g_db);  // 成功时返回新 ID
}

int get_all_books(Book **out_books, int *out_count) {
    *out_books = build_book_list(
        "SELECT id, name, author, category, condition, price, stock, image_url "
        "FROM books WHERE stock > 0;",
        out_count);
    return STATUS_OK;
}

int get_book_by_id(int book_id, Book **out_book) {
    char sql[256];
    sqlite3_stmt *stmt = NULL;
    snprintf(sql, sizeof(sql),
             "SELECT id, name, author, category, condition, price, stock, image_url "
             "FROM books WHERE id=%d;", book_id);

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK)
        return STATUS_DB_ERROR;

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        Book *b = (Book*)calloc(1, sizeof(Book));
        if (!b) { sqlite3_finalize(stmt); return STATUS_DB_ERROR; }
        stmt_to_book(stmt, b);
        sqlite3_finalize(stmt);
        *out_book = b;
        return STATUS_OK;
    }

    sqlite3_finalize(stmt);
    return STATUS_NOT_FOUND;
}

/*==========================================================================
 * 收藏操作
 *==========================================================================*/

int add_collect(const char *json_data) {
    char uid_str[16] = {0}, bid_str[16] = {0};
    json_extract(json_data, "userId", uid_str, sizeof(uid_str));
    json_extract(json_data, "bookId", bid_str, sizeof(bid_str));

    int user_id = atoi(uid_str);
    int book_id = atoi(bid_str);
    if (user_id <= 0 || book_id <= 0) return STATUS_INVALID_PARAM;

    // 去重检查
    char sql[128];
    sqlite3_stmt *stmt = NULL;
    snprintf(sql, sizeof(sql),
             "SELECT id FROM collects WHERE user_id=%d AND book_id=%d;",
             user_id, book_id);
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            sqlite3_finalize(stmt);
            return STATUS_EXISTS;
        }
        sqlite3_finalize(stmt);
    }

    snprintf(sql, sizeof(sql),
             "INSERT INTO collects (user_id, book_id) VALUES (%d, %d);",
             user_id, book_id);
    return db_exec_simple(sql);
}

int get_collect_books(int user_id, Book **out_books, int *out_count) {
    char sql[512];
    snprintf(sql, sizeof(sql),
             "SELECT b.id, b.name, b.author, b.category, b.condition, "
             "b.price, b.stock, b.image_url "
             "FROM books b INNER JOIN collects c ON b.id=c.book_id "
             "WHERE c.user_id=%d;", user_id);
    *out_books = build_book_list(sql, out_count);
    return STATUS_OK;
}

/*==========================================================================
 * 发布与购买
 *==========================================================================*/

int get_published_books(int user_id, Book **out_books, int *out_count) {
    char sql[256];
    snprintf(sql, sizeof(sql),
             "SELECT id, name, author, category, condition, price, stock, image_url "
             "FROM books WHERE user_id=%d;", user_id);
    *out_books = build_book_list(sql, out_count);
    return STATUS_OK;
}

int get_purchased_books(int user_id, Book **out_books, int *out_count) {
    char sql[512];
    snprintf(sql, sizeof(sql),
             "SELECT b.id, b.name, b.author, b.category, b.condition, "
             "b.price, b.stock, b.image_url "
             "FROM books b INNER JOIN purchases p ON b.id=p.book_id "
             "WHERE p.user_id=%d;", user_id);
    *out_books = build_book_list(sql, out_count);
    return STATUS_OK;
}

int purchase_book(const char *json_data) {
    char uid_str[16] = {0}, bid_str[16] = {0};
    json_extract(json_data, "userId", uid_str, sizeof(uid_str));
    json_extract(json_data, "bookId", bid_str, sizeof(bid_str));

    int user_id = atoi(uid_str);
    int book_id = atoi(bid_str);
    if (user_id <= 0 || book_id <= 0) return STATUS_INVALID_PARAM;

    // 查库存
    char sql[128];
    sqlite3_stmt *stmt = NULL;
    snprintf(sql, sizeof(sql),
             "SELECT stock FROM books WHERE id=%d;", book_id);
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK)
        return STATUS_DB_ERROR;

    int stock = -1;
    if (sqlite3_step(stmt) == SQLITE_ROW) stock = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);

    if (stock <= 0) return STATUS_OUT_OF_STOCK;

    // 减库存
    snprintf(sql, sizeof(sql),
             "UPDATE books SET stock = stock - 1 WHERE id=%d AND stock > 0;",
             book_id);
    if (db_exec_simple(sql) != STATUS_OK) return STATUS_DB_ERROR;

    // 记购买记录
    snprintf(sql, sizeof(sql),
             "INSERT INTO purchases (user_id, book_id) VALUES (%d, %d);",
             user_id, book_id);
    return db_exec_simple(sql);
}