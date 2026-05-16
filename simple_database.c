#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sqlite3.h>
#include "database.h"

static sqlite3* db = NULL;

// 简单的JSON解析函数 - 提取字段值（输出到调用者提供的缓冲区）
const char* get_json_value(const char* json, const char* key, char* out_buf, int buf_size) {
    char search_key[100];
    
    // 构造搜索字符串
    snprintf(search_key, sizeof(search_key), "\"%s\":\"", key);
    char* pos = strstr((char*)json, search_key);
    
    if (pos) {
        pos += strlen(search_key);  // 跳过键名部分
        int i = 0;
        // 提取引号内的值
        while (*pos && *pos != '"' && i < buf_size - 1) {
            out_buf[i++] = *pos++;
        }
        out_buf[i] = '\0';
        return out_buf;
    }
    
    // 如果没找到带引号的值，尝试查找不带引号的值（数字等）
    snprintf(search_key, sizeof(search_key), "\"%s\":", key);
    pos = strstr((char*)json, search_key);
    if (pos) {
        pos += strlen(search_key);
        // 跳过空白字符
        while (*pos && (*pos == ' ' || *pos == ':')) pos++;
        
        int i = 0;
        // 提取值直到遇到逗号或花括号结束
        while (*pos && *pos != ',' && *pos != '}' && *pos != ']' && i < buf_size - 1) {
            if (*pos != ' ') {
                out_buf[i++] = *pos;
            }
            pos++;
        }
        out_buf[i] = '\0';
        return out_buf;
    }
    
    out_buf[0] = '\0';
    return out_buf;  // 返回空字符串
}

// 初始化数据库
int init_database() {
    int rc = sqlite3_open("bookstore.db", &db);
    if (rc) {
        fprintf(stderr, "无法打开数据库: %s\n", sqlite3_errmsg(db));
        return -1;
    }

    char* err_msg = NULL;

    // 创建用户表
    const char* create_users_sql = 
        "CREATE TABLE IF NOT EXISTS users ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "username TEXT UNIQUE NOT NULL, "
        "password TEXT NOT NULL, "
        "is_profile_complete INTEGER DEFAULT 0);";
    
    rc = sqlite3_exec(db, create_users_sql, 0, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "创建用户表失败: %s\n", err_msg);
        sqlite3_free(err_msg);
        return -1;
    }

    // 创建图书表
    const char* create_books_sql = 
        "CREATE TABLE IF NOT EXISTS books ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "name TEXT NOT NULL, "
        "author TEXT, "
        "category TEXT, "
        "condition TEXT, "
        "price REAL, "
        "stock INTEGER DEFAULT 1, "
        "user_id INTEGER, "
        "image_url TEXT);";
    
    rc = sqlite3_exec(db, create_books_sql, 0, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "创建图书表失败: %s\n", err_msg);
        sqlite3_free(err_msg);
        return -1;
    }

    // 创建收藏表
    const char* create_collects_sql = 
        "CREATE TABLE IF NOT EXISTS collects ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "user_id INTEGER, "
        "book_id INTEGER);";
    
    rc = sqlite3_exec(db, create_collects_sql, 0, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "创建收藏表失败: %s\n", err_msg);
        sqlite3_free(err_msg);
        return -1;
    }

    printf("数据库初始化完成\n");
    return 0;
}

// 用户注册
int register_user(const char* json_data) {
    char username[256], password[256];
    get_json_value(json_data, "username", username, sizeof(username));
    get_json_value(json_data, "password", password, sizeof(password));
    
    if (strlen(username) == 0 || strlen(password) == 0) {
        return -1;  // 参数不完整
    }
    
    // 检查用户是否已存在
    char sql_check[512];
    snprintf(sql_check, sizeof(sql_check), 
             "SELECT id FROM users WHERE username='%s';", username);
    
    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(db, sql_check, -1, &stmt, NULL);
    if (rc == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            sqlite3_finalize(stmt);
            return 1;  // 用户已存在
        }
        sqlite3_finalize(stmt);
    }
    
    // 插入新用户
    char sql_insert[512];
    snprintf(sql_insert, sizeof(sql_insert), 
             "INSERT INTO users (username, password) VALUES ('%s', '%s');", 
             username, password);
    
    char* err_msg = NULL;
    rc = sqlite3_exec(db, sql_insert, 0, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "注册失败: %s\n", err_msg);
        sqlite3_free(err_msg);
        return -1;
    }
    
    return 0;  // 注册成功
}

// 用户登录
int login_user(const char* json_data, User* user) {
    char username[256], password[256];
    get_json_value(json_data, "username", username, sizeof(username));
    get_json_value(json_data, "password", password, sizeof(password));
    
    char sql[512];
    snprintf(sql, sizeof(sql), 
             "SELECT id, username, is_profile_complete FROM users WHERE username='%s' AND password='%s';", 
             username, password);
    
    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        return -1;  // 查询失败
    }
    
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        // 找到用户，填充结构体
        user->id = sqlite3_column_int(stmt, 0);
        strcpy(user->username, (const char*)sqlite3_column_text(stmt, 1));
        user->is_profile_complete = sqlite3_column_int(stmt, 2);
        sqlite3_finalize(stmt);
        return 0;  // 登录成功
    }
    
    sqlite3_finalize(stmt);
    return -1;  // 用户名或密码错误
}

// 添加图书
int add_book(const char* json_data) {
    char name[256], author[256], category[256], condition[256];
    char price_str[256], stock_str[256], user_id_str[256], image[256];
    get_json_value(json_data, "name", name, sizeof(name));
    get_json_value(json_data, "author", author, sizeof(author));
    get_json_value(json_data, "category", category, sizeof(category));
    get_json_value(json_data, "condition", condition, sizeof(condition));
    get_json_value(json_data, "price", price_str, sizeof(price_str));
    get_json_value(json_data, "stock", stock_str, sizeof(stock_str));
    get_json_value(json_data, "userId", user_id_str, sizeof(user_id_str));
    get_json_value(json_data, "image", image, sizeof(image));
    
    float price = atof(price_str);
    int stock = atoi(stock_str);
    int user_id = atoi(user_id_str);
    
    char sql[1024];
    snprintf(sql, sizeof(sql), 
             "INSERT INTO books (name, author, category, condition, price, stock, user_id, image_url) "
             "VALUES ('%s', '%s', '%s', '%s', %.2f, %d, %d, '%s');",
             name, author, category, condition, price, stock, user_id, image);
    
    char* err_msg = NULL;
    int rc = sqlite3_exec(db, sql, 0, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "添加图书失败: %s\n", err_msg);
        sqlite3_free(err_msg);
        return -1;
    }
    
    // 返回新插入的图书ID
    return (int)sqlite3_last_insert_rowid(db);
}

// 获取所有图书（只返回有库存的）
int get_all_books(Book* books, int max_count) {
    const char* sql = "SELECT id, name, author, category, condition, price, stock, image_url FROM books WHERE stock > 0;";
    
    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        return 0;  // 查询失败，返回0本书
    }
    
    int count = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW && count < max_count) {
        books[count].id = sqlite3_column_int(stmt, 0);
        strcpy(books[count].name, (const char*)sqlite3_column_text(stmt, 1));
        strcpy(books[count].author, (const char*)sqlite3_column_text(stmt, 2));
        strcpy(books[count].category, (const char*)sqlite3_column_text(stmt, 3));
        strcpy(books[count].condition, (const char*)sqlite3_column_text(stmt, 4));
        books[count].price = sqlite3_column_double(stmt, 5);
        books[count].stock = sqlite3_column_int(stmt, 6);
        strcpy(books[count].image_url, (const char*)sqlite3_column_text(stmt, 7));
        count++;
    }
    
    sqlite3_finalize(stmt);
    return count;  // 返回图书数量
}

// 根据ID获取图书
int get_book_by_id(int book_id, Book* book) {
    char sql[512];
    snprintf(sql, sizeof(sql), 
             "SELECT id, name, author, category, condition, price, stock, image_url FROM books WHERE id=%d;", 
             book_id);
    
    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        return -1;  // 查询失败
    }
    
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        book->id = sqlite3_column_int(stmt, 0);
        strcpy(book->name, (const char*)sqlite3_column_text(stmt, 1));
        strcpy(book->author, (const char*)sqlite3_column_text(stmt, 2));
        strcpy(book->category, (const char*)sqlite3_column_text(stmt, 3));
        strcpy(book->condition, (const char*)sqlite3_column_text(stmt, 4));
        book->price = sqlite3_column_double(stmt, 5);
        book->stock = sqlite3_column_int(stmt, 6);
        strcpy(book->image_url, (const char*)sqlite3_column_text(stmt, 7));
        sqlite3_finalize(stmt);
        return 0;  // 成功
    }
    
    sqlite3_finalize(stmt);
    return -1;  // 未找到图书
}

// 获取用户资料
int get_user_profile(int user_id, UserProfile* profile) {
    char sql[512];
    snprintf(sql, sizeof(sql),
             "SELECT user_id, name, class_name, student_id, avatar "
             "FROM user_profiles WHERE user_id=%d;", user_id);

    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        return -1;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        profile->user_id = sqlite3_column_int(stmt, 0);
        strcpy(profile->name, (const char*)sqlite3_column_text(stmt, 1));
        strcpy(profile->class_name, (const char*)sqlite3_column_text(stmt, 2));
        strcpy(profile->student_id, (const char*)sqlite3_column_text(stmt, 3));
        strcpy(profile->avatar, (const char*)sqlite3_column_text(stmt, 4));
        sqlite3_finalize(stmt);
        return 0;
    }

    sqlite3_finalize(stmt);
    return -1;
}

// 更新用户资料
int update_user_profile(const char* json_data) {
    char user_id_str[256], name[256], class_name[256], student_id[256];
    char avatar[256];
    get_json_value(json_data, "userId", user_id_str, sizeof(user_id_str));
    get_json_value(json_data, "name", name, sizeof(name));
    get_json_value(json_data, "class", class_name, sizeof(class_name));
    get_json_value(json_data, "studentId", student_id, sizeof(student_id));
    get_json_value(json_data, "avatar", avatar, sizeof(avatar));

    int user_id = atoi(user_id_str);
    if (user_id <= 0) return -1;

    // 先创建user_profiles表（如果不存在）
    const char* create_profiles_sql =
        "CREATE TABLE IF NOT EXISTS user_profiles ("
        "user_id INTEGER PRIMARY KEY, "
        "name TEXT, "
        "class_name TEXT, "
        "student_id TEXT, "
        "avatar TEXT);";

    char* err_msg = NULL;
    int rc = sqlite3_exec(db, create_profiles_sql, 0, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "创建用户资料表失败: %s\n", err_msg);
        sqlite3_free(err_msg);
        return -1;
    }

    // 使用INSERT OR REPLACE来插入或更新
    char sql[1024];
    snprintf(sql, sizeof(sql),
             "INSERT OR REPLACE INTO user_profiles (user_id, name, class_name, student_id, avatar) "
             "VALUES (%d, '%s', '%s', '%s', '%s');",
             user_id, name, class_name, student_id, avatar);

    rc = sqlite3_exec(db, sql, 0, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "更新用户资料失败: %s\n", err_msg);
        sqlite3_free(err_msg);
        return -1;
    }

    // 更新用户的is_profile_complete标志
    char update_sql[256];
    snprintf(update_sql, sizeof(update_sql),
             "UPDATE users SET is_profile_complete=1 WHERE id=%d;", user_id);
    sqlite3_exec(db, update_sql, 0, 0, NULL);

    return 0;
}

// 添加收藏
int add_collect(const char* json_data) {
    char user_id_str[256], book_id_str[256];
    get_json_value(json_data, "userId", user_id_str, sizeof(user_id_str));
    get_json_value(json_data, "bookId", book_id_str, sizeof(book_id_str));

    int user_id = atoi(user_id_str);
    int book_id = atoi(book_id_str);

    // 检查是否已收藏
    char check_sql[256];
    snprintf(check_sql, sizeof(check_sql),
             "SELECT id FROM collects WHERE user_id=%d AND book_id=%d;", user_id, book_id);

    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(db, check_sql, -1, &stmt, NULL);
    if (rc == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            sqlite3_finalize(stmt);
            return 1;  // 已收藏
        }
        sqlite3_finalize(stmt);
    }

    char sql[256];
    snprintf(sql, sizeof(sql),
             "INSERT INTO collects (user_id, book_id) VALUES (%d, %d);", user_id, book_id);

    char* err_msg = NULL;
    rc = sqlite3_exec(db, sql, 0, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "添加收藏失败: %s\n", err_msg);
        sqlite3_free(err_msg);
        return -1;
    }

    return 0;
}

// 获取收藏的图书列表
int get_collect_books(int user_id, Book* books, int max_count) {
    char sql[512];
    snprintf(sql, sizeof(sql),
             "SELECT b.id, b.name, b.author, b.category, b.condition, b.price, b.stock, b.image_url "
             "FROM books b INNER JOIN collects c ON b.id=c.book_id "
             "WHERE c.user_id=%d;", user_id);

    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        return 0;
    }

    int count = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW && count < max_count) {
        books[count].id = sqlite3_column_int(stmt, 0);
        strcpy(books[count].name, (const char*)sqlite3_column_text(stmt, 1));
        strcpy(books[count].author, (const char*)sqlite3_column_text(stmt, 2));
        strcpy(books[count].category, (const char*)sqlite3_column_text(stmt, 3));
        strcpy(books[count].condition, (const char*)sqlite3_column_text(stmt, 4));
        books[count].price = sqlite3_column_double(stmt, 5);
        books[count].stock = sqlite3_column_int(stmt, 6);
        strcpy(books[count].image_url, (const char*)sqlite3_column_text(stmt, 7));
        count++;
    }

    sqlite3_finalize(stmt);
    return count;
}

// 获取我发布的图书
int get_published_books(int user_id, Book* books, int max_count) {
    char sql[512];
    snprintf(sql, sizeof(sql),
             "SELECT id, name, author, category, condition, price, stock, image_url "
             "FROM books WHERE user_id=%d;", user_id);

    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        return 0;
    }

    int count = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW && count < max_count) {
        books[count].id = sqlite3_column_int(stmt, 0);
        strcpy(books[count].name, (const char*)sqlite3_column_text(stmt, 1));
        strcpy(books[count].author, (const char*)sqlite3_column_text(stmt, 2));
        strcpy(books[count].category, (const char*)sqlite3_column_text(stmt, 3));
        strcpy(books[count].condition, (const char*)sqlite3_column_text(stmt, 4));
        books[count].price = sqlite3_column_double(stmt, 5);
        books[count].stock = sqlite3_column_int(stmt, 6);
        strcpy(books[count].image_url, (const char*)sqlite3_column_text(stmt, 7));
        count++;
    }

    sqlite3_finalize(stmt);
    return count;
}

// 获取我购买的图书
int get_purchased_books(int user_id, Book* books, int max_count) {
    char sql[512];
    snprintf(sql, sizeof(sql),
             "SELECT b.id, b.name, b.author, b.category, b.condition, b.price, b.stock, b.image_url "
             "FROM books b INNER JOIN purchases p ON b.id=p.book_id "
             "WHERE p.user_id=%d;", user_id);

    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        return 0;
    }

    int count = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW && count < max_count) {
        books[count].id = sqlite3_column_int(stmt, 0);
        strcpy(books[count].name, (const char*)sqlite3_column_text(stmt, 1));
        strcpy(books[count].author, (const char*)sqlite3_column_text(stmt, 2));
        strcpy(books[count].category, (const char*)sqlite3_column_text(stmt, 3));
        strcpy(books[count].condition, (const char*)sqlite3_column_text(stmt, 4));
        books[count].price = sqlite3_column_double(stmt, 5);
        books[count].stock = sqlite3_column_int(stmt, 6);
        strcpy(books[count].image_url, (const char*)sqlite3_column_text(stmt, 7));
        count++;
    }

    sqlite3_finalize(stmt);
    return count;
}

// 购买图书
int purchase_book(const char* json_data) {
    char user_id_str[256], book_id_str[256];
    get_json_value(json_data, "userId", user_id_str, sizeof(user_id_str));
    get_json_value(json_data, "bookId", book_id_str, sizeof(book_id_str));

    int user_id = atoi(user_id_str);
    int book_id = atoi(book_id_str);

    if (user_id <= 0 || book_id <= 0) return -1;

    // 检查库存
    char check_sql[256];
    sqlite3_stmt* stmt;
    snprintf(check_sql, sizeof(check_sql),
             "SELECT stock FROM books WHERE id=%d;", book_id);
    int rc = sqlite3_prepare_v2(db, check_sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) return -1;

    int stock = -1;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        stock = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);

    if (stock <= 0) return 2;  // 库存不足

    // 减少库存
    char update_sql[256];
    snprintf(update_sql, sizeof(update_sql),
             "UPDATE books SET stock = stock - 1 WHERE id=%d AND stock > 0;", book_id);
    char* err_msg = NULL;
    rc = sqlite3_exec(db, update_sql, 0, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "更新库存失败: %s\n", err_msg);
        sqlite3_free(err_msg);
        return -1;
    }

    // 创建purchases表（如果不存在）
    const char* create_purchases_sql =
        "CREATE TABLE IF NOT EXISTS purchases ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "user_id INTEGER, "
        "book_id INTEGER);";
    sqlite3_exec(db, create_purchases_sql, 0, 0, NULL);

    // 记录购买
    char insert_sql[256];
    snprintf(insert_sql, sizeof(insert_sql),
             "INSERT INTO purchases (user_id, book_id) VALUES (%d, %d);", user_id, book_id);
    rc = sqlite3_exec(db, insert_sql, 0, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "记录购买失败: %s\n", err_msg);
        sqlite3_free(err_msg);
        return -1;
    }

    return 0;  // 购买成功
}

// 关闭数据库连接
void close_database() {
    if (db) {
        sqlite3_close(db);
        db = NULL;
    }
}
