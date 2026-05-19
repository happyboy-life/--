@echo off
chcp 65001 >nul
echo ========================================
echo   二手图书平台 - 编译脚本 (Windows)
echo ========================================
echo.

REM 检查gcc是否安装
where gcc >nul 2>&1
if %errorlevel% neq 0 (
    echo [错误] 未找到gcc编译器!
    echo 请安装MinGW或MSYS2
    pause
    exit /b 1
)

echo [步骤1] 编译服务器程序...
gcc server.c simple_database.c -o server.exe -lsqlite3 -lws2_32 -O2 2>&1

if %errorlevel% neq 0 (
    echo [错误] 服务器编译失败!
    echo.
    echo 常见问题：
    echo   1. 请确保已安装SQLite3库（将sqlite3.h和libsqlite3.a放入MinGW对应目录）
    echo   2. 或使用MSYS2运行: pacman -S mingw-w64-x86_64-sqlite3
    echo   3. Windows防火墙可能会阻止编译，请暂时关闭
    pause
    exit /b 1
)
echo [成功] 服务器编译完成 (server.exe)
echo.

echo [步骤2] 编译测试程序...
gcc test.c simple_database.c -o test.exe -lsqlite3 -O2 2>&1

if %errorlevel% neq 0 (
    echo [警告] 测试程序编译失败
) else (
    echo [成功] 测试程序编译完成 (test.exe)
)
echo.

echo ========================================
echo   编译完成!
echo ========================================
echo.
echo 生成文件:
echo   server.exe    - HTTP服务器(主程序, 端口8080)
echo   test.exe      - 数据库功能测试(13项自动化测试)
echo   bookstore.db  - SQLite数据库(首次运行自动创建)
echo.
echo 使用方法:
echo   1. 运行 test.exe 测试数据库功能
echo   2. 运行 run.bat 启动服务器
echo   3. 用浏览器打开 login.html 访问前端页面
echo.
echo 详细说明请参阅 docs\ 目录下的文档
echo.
pause