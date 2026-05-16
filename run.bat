@echo off
chcp 65001 >nul 2>&1
title 二手图书借阅平台 - 快速启动

echo(
echo  +========================================+
echo  ^|   二手图书借阅平台 - 快速启动         ^|
echo  +========================================+
echo(

if not exist "server.exe" (
    echo [提示] server.exe 不存在，正在自动编译...
    echo(
    where gcc >nul 2>&1
    if %errorlevel% neq 0 (
        echo [错误] 未找到gcc编译器！请安装MinGW或MSYS2。
        echo 也可以运行 start.bat 来管理项目。
        pause
        exit /b 1
    )
    gcc server.c simple_database.c -o server.exe -lsqlite3 -lws2_32 -O2 2>&1
    if %errorlevel% neq 0 (
        echo [错误] 编译失败！请检查SQLite3库是否安装。
        echo 也可以运行 start.bat 来管理项目。
        pause
        exit /b 1
    )
    echo [成功] server.exe 编译完成！
    echo(
)

echo 正在启动服务器...
echo 地址: http://localhost:8080
echo 按 Ctrl+C 停止服务器
echo  +========================================+
echo(
server.exe

pause