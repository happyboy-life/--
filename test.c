/*
 * 后端测试程序 - 用于测试数据库功能
 * 这个程序可以独立运行,不需要启动服务器
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "database.h"

// 打印分隔线
void print_separator() {
    printf("\n========================================\n\n");
}

int main() {
    system("chcp 65001 > nul");
    printf("========================================\n");
    printf("  后端功能测试程序\n");
    printf("========================================\n\n");

    // 测试1: 初始化数据库
    printf("[测试1] 初始化数据库...\n");
    if (init_database() == 0) {
        printf("✓ 数据库初始化成功\n");
    } else {
        printf("✗ 数据库初始化失败\n");
        return 1;
    }
    print_separator();

    // 测试2: 用户注册
    printf("[测试2] 用户注册...\n");
    const char* register_data = "{\"username\":\"testuser\",\"password\":\"123456\"}";
    int result = register_user(register_data);
    if (result == 0) {
        printf("✓ 注册成功\n");
    } else if (result == 1) {
        printf("⚠ 用户已存在（这是正常的，第二次运行时会提示）\n");
    } else {
        printf("✗ 注册失败\n");
    }
    print_separator();

    // 测试3: 用户登录
    printf("[测试3] 用户登录...\n");
    const char* login_data = "{\"username\":\"testuser\",\"password\":\"123456\"}";
    User user;
    result = login_user(login_data, &user);
    if (result == 0) {
        printf("✓ 登录成功\n");
        printf("  用户ID: %d\n", user.id);
        printf("  用户名: %s\n", user.username);
        printf("  资料是否完善: %d\n", user.is_profile_complete);
    } else {
        printf("✗ 登录失败\n");
    }
    print_separator();

    // 测试4: 添加图书
    printf("[测试4] 添加图书...\n");
    const char* book_data = 
        "{\"name\":\"C程序设计语言\","
        "\"author\":\"Brian W. Kernighan\","
        "\"category\":\"计算机\","
        "\"condition\":\"九成新\","
        "\"price\":45.50,"
        "\"stock\":3,"
        "\"userId\":1,"
        "\"image\":\"https://example.com/book.jpg\"}";
    
    int book_id = add_book(book_data);
    if (book_id > 0) {
        printf("✓ 图书添加成功，ID: %d\n", book_id);
    } else {
        printf("✗ 图书添加失败\n");
    }
    print_separator();

    // 测试5: 获取所有图书
    printf("[测试5] 获取所有图书...\n");
    Book books[10];
    int count = get_all_books(books, 10);
    printf("共有 %d 本图书:\n", count);
    for (int i = 0; i < count; i++) {
        printf("  [%d] %s - %s (¥%.2f)\n", 
               books[i].id, 
               books[i].name, 
               books[i].author, 
               books[i].price);
    }
    print_separator();

    // 测试6: 根据ID获取图书
    printf("[测试6] 获取指定图书(ID=%d)...\n", book_id);
    Book book;
    if (get_book_by_id(book_id, &book) == 0) {
        printf("✓ 找到图书:\n");
        printf("  书名: %s\n", book.name);
        printf("  作者: %s\n", book.author);
        printf("  分类: %s\n", book.category);
        printf("  价格: ¥%.2f\n", book.price);
        printf("  库存: %d\n", book.stock);
    } else {
        printf("✗ 未找到图书\n");
    }
    print_separator();

    // 测试7: 收藏图书
    printf("[测试7] 收藏图书...\n");
    const char* collect_data = "{\"userId\":1,\"bookId\":1}";
    // 注意: 这里需要实现add_collect函数
    printf("⚠ 收藏功能需要在完整版本中实现\n");
    print_separator();

    printf("========================================\n");
    printf("  测试完成!\n");
    printf("========================================\n");
    
    close_database();
    
    printf("\n按任意键退出...");
    getchar();
    return 0;
}
