#ifndef DATABASE_H
#define DATABASE_H

#include <sqlite3.h>

// 用户结构体
typedef struct {
    int id;
    char username[50];
    char password[100];
    int is_profile_complete;
} User;

// 用户资料结构体
typedef struct {
    int user_id;
    char name[50];
    char class_name[50];
    char student_id[20];
    char avatar[200];
} UserProfile;

// 图书结构体
typedef struct {
    int id;
    char name[100];
    char author[100];
    char category[50];
    char condition[20];
    float price;
    int stock;
    int user_id;
    char image_url[200];
} Book;

// 初始化数据库
int init_database();

// 用户相关操作
int register_user(const char* json_data);
int login_user(const char* json_data, User* user);
int get_user_profile(int user_id, UserProfile* profile);
int update_user_profile(const char* json_data);

// 图书相关操作
int add_book(const char* json_data);
int get_all_books(Book* books, int max_count);
int get_book_by_id(int book_id, Book* book);

// 收藏相关操作
int add_collect(const char* json_data);
int get_collect_books(int user_id, Book* books, int max_count);

// 发布和购买相关操作
int get_published_books(int user_id, Book* books, int max_count);
int get_purchased_books(int user_id, Book* books, int max_count);
int purchase_book(const char* json_data);

// 关闭数据库
void close_database();

#endif
