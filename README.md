# 二手图书借阅平台 - C语言后端

## 项目简介
这是一个用C语言编写的简单HTTP服务器,为二手图书交易平台提供后端支持。代码简单易懂,适合初学者学习和讲解。

## 文件说明

### 核心文件
- **server.c** - HTTP服务器主程序(约350行)
- **simple_database.c** - 数据库操作(约280行)
- **database.h** - 头文件,定义数据结构

### 辅助文件
- **test.c** - 测试程序,可以单独测试数据库功能
- **build.bat** - Windows编译脚本(双击运行)
- **bookstore.db** - SQLite数据库(运行后自动生成)

## 快速开始

### 第一步: 安装环境

需要安装以下两个工具:

1. **MinGW或MSYS2** (提供gcc编译器)
   - 下载地址: https://www.msys2.org/
   - 安装后打开MSYS2终端,输入: `pacman -S mingw-w64-x86_64-gcc`

2. **SQLite3库**
   - 在MSYS2中输入: `pacman -S mingw-w64-x86_64-sqlite3`

### 第二步: 编译

双击运行 `build.bat`,会自动生成:
- `server.exe` - 服务器程序
- `test.exe` - 测试程序

### 第三步: 测试

先运行测试程序检查数据库功能:
```
test.exe
```

### 第四步: 启动服务器

```
server.exe
```

服务器会在 **http://localhost:8080** 运行

## 代码结构说明

### server.c - 服务器主程序

这个文件就像餐厅的"前台",负责接待客户(客户端请求):

```
main()函数流程:
1. 初始化数据库
2. 创建socket(相当于开一家店)
3. 绑定端口(挂上门牌号)
4. 监听连接(等待顾客上门)
5. 循环处理请求(接待每一位顾客)
```

主要函数:
- `send_response()` - 发送响应给客户端
- `parse_request()` - 解析HTTP请求
- `handle_client()` - 处理具体业务逻辑

### simple_database.c - 数据库操作

这个文件像餐厅的"仓库",负责存取数据:

```
主要功能:
1. init_database() - 创建数据库和表
2. register_user() - 用户注册
3. login_user() - 用户登录
4. add_book() - 添加图书
5. get_all_books() - 获取所有图书
```

### 数据结构 (database.h)

定义了三个重要的结构体:

```c
// 用户信息
typedef struct {
    int id;                    // 用户ID
    char username[50];         // 用户名
    char password[100];        // 密码
    int is_profile_complete;   // 资料是否完善
} User;

// 图书信息
typedef struct {
    int id;                    // 图书ID
    char name[100];            // 书名
    char author[100];          // 作者
    float price;               // 价格
    int stock;                 // 库存
    // ... 其他字段
} Book;
```

## API接口列表

| 功能 | 方法 | 路径 | 说明 |
|------|------|------|------|
| 用户注册 | POST | /api/users/register | 创建新用户 |
| 用户登录 | POST | /api/users/login | 验证用户身份 |
| 获取图书 | GET | /api/books | 查看所有图书 |
| 发布图书 | POST | /api/books | 上传新书 |
| 收藏图书 | POST | /api/collect | 加入收藏 |

## 前端如何连接

在你的HTML文件中,使用JavaScript的fetch函数:

```javascript
// 获取图书列表
async function getBooks() {
    const response = await fetch('http://localhost:8080/api/books');
    const data = await response.json();
    console.log(data.data);  // 图书数组
}

// 用户登录
async function login(username, password) {
    const response = await fetch('http://localhost:8080/api/users/login', {
        method: 'POST',
        headers: {'Content-Type': 'application/json'},
        body: JSON.stringify({username, password})
    });
    const data = await response.json();
    if (data.code === 200) {
        console.log('登录成功!');
    }
}
```

## 上台讲解要点

### 1. 整体架构 (画个图)
```
浏览器(前端) <--HTTP--> 服务器(server.c) <--SQL--> 数据库(bookstore.db)
```

### 2. 工作流程
```
用户点击按钮 
  → 前端发送HTTP请求
  → 服务器接收并解析
  → 调用数据库函数
  → 返回JSON数据
  → 前端更新页面
```

### 3. 关键概念
- **Socket**: 网络通信的基础,类似电话线
- **HTTP协议**: 浏览器和服务器对话的规则
- **JSON**: 数据交换格式,轻量易读
- **SQLite**: 轻量级数据库,无需安装服务器

### 4. 代码亮点
- 纯C语言实现,无框架依赖
- 代码注释详细,易于理解
- 结构简单,便于扩展

## 常见问题

**Q: 编译时提示找不到sqlite3.h?**  
A: 确保已安装SQLite3开发库

**Q: 运行时提示找不到libsqlite3.dll?**  
A: 将DLL文件复制到程序同目录,或添加到系统PATH

**Q: 端口8080被占用?**  
A: 修改server.c第11行的PORT值,改为8888等其他端口

**Q: 如何查看数据库内容?**  
A: 可以使用DB Browser for SQLite等图形化工具

## 学习建议

1. 先看test.c,理解数据库基本操作
2. 再看server.c的main函数,了解服务器启动流程
3. 最后看handle_client函数,理解请求处理逻辑
4. 尝试修改代码,比如添加新的API接口

祝学习顺利!
