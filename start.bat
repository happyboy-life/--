@echo off
chcp 65001 >nul 2>&1
title 二手图书借阅平台 - 启动管理
setlocal enabledelayedexpansion

REM ========== 颜色定义 ==========
REM ESC 字符 (0x1B)
for /f %%a in ('echo prompt $E^| cmd') do set "ESC=%%a"
set "C_RESET=%ESC%[0m"
set "C_BOLD=%ESC%[1m"
set "C_DIM=%ESC%[2m"
set "C_RED=%ESC%[31m"
set "C_GREEN=%ESC%[32m"
set "C_YELLOW=%ESC%[33m"
set "C_BLUE=%ESC%[34m"
set "C_MAGENTA=%ESC%[35m"
set "C_CYAN=%ESC%[36m"
set "C_WHITE=%ESC%[37m"
set "C_BG_RED=%ESC%[41m"
set "C_BG_GREEN=%ESC%[42m"
set "C_BG_YELLOW=%ESC%[43m"
set "C_BG_BLUE=%ESC%[44m"
set "C_BG_MAGENTA=%ESC%[45m"
set "C_BG_CYAN=%ESC%[46m"

REM ========== 辅助宏 ==========
set "OK=%C_GREEN%[✓ 成功]%C_RESET%"
set "ERR=%C_RED%[✗ 错误]%C_RESET%"
set "WARN=%C_YELLOW%[⚠ 警告]%C_RESET%"
set "INFO=%C_CYAN%[ℹ 提示]%C_RESET%"
set "ARROW=%C_CYAN%➤%C_RESET%"

:menu
cls
echo(
echo  %C_BG_BLUE%                                                     %C_RESET%
echo  %C_BG_BLUE%%C_BOLD%%C_WHITE%     📚  二手图书借阅平台 - 启动管理  v1.0     %C_RESET%%C_BG_BLUE%   %C_RESET%
echo  %C_BG_BLUE%                                                     %C_RESET%
echo(
echo  %C_CYAN%╔════════════════════════════════════════════════════╗%C_RESET%
echo  %C_CYAN%║%C_RESET%  %C_BOLD%%C_YELLOW%  📋 主菜单                                   %C_RESET%  %C_CYAN%║%C_RESET%
echo  %C_CYAN%╠════════════════════════════════════════════════════╣%C_RESET%
echo  %C_CYAN%║%C_RESET%                                                    %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%  %C_BOLD%[%C_GREEN%1%C_RESET%%C_BOLD%]%C_RESET%  %C_GREEN%🚀 一键编译并启动服务器 %C_DIM%(推荐)%C_RESET%          %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%  %C_BOLD%[%C_CYAN%2%C_RESET%%C_BOLD%]%C_RESET%  %C_CYAN%🔨 仅编译 (生成 server.exe)%C_RESET%             %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%  %C_BOLD%[%C_MAGENTA%3%C_RESET%%C_BOLD%]%C_RESET%  %C_MAGENTA%🧪 测试数据库功能%C_RESET%                        %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%  %C_BOLD%[%C_BLUE%4%C_RESET%%C_BOLD%]%C_RESET%  %C_BLUE%⚡ 启动服务器%C_RESET%                            %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%  %C_BOLD%[%C_YELLOW%5%C_RESET%%C_BOLD%]%C_RESET%  %C_YELLOW%🌐 打开前端页面 (login.html)%C_RESET%           %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%  %C_BOLD%[%C_WHITE%6%C_RESET%%C_BOLD%]%C_RESET%  %C_WHITE%📖 查看使用说明%C_RESET%                          %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%                                                    %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%  %C_BOLD%[%C_RED%0%C_RESET%%C_BOLD%]%C_RESET%  %C_RED%🚪 退出%C_RESET%                                  %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%                                                    %C_CYAN%║%C_RESET%
echo  %C_CYAN%╚════════════════════════════════════════════════════╝%C_RESET%
echo(
set /p "choice=%C_BOLD%  %ARROW% 请输入选项 %C_DIM%[0-6]%C_RESET%：%C_GREEN%"

if "%choice%"=="1" goto onekey
if "%choice%"=="2" goto build
if "%choice%"=="3" goto testdb
if "%choice%"=="4" goto runserver
if "%choice%"=="5" goto openfront
if "%choice%"=="6" goto help
if "%choice%"=="0" goto end
echo  %ERR% 无效选项，请重新选择！
timeout /t 1 >nul
goto menu

REM ========== 1. 一键编译并启动 ==========
:onekey
call :section_header "🚀 一键编译并启动服务器"

where gcc >nul 2>&1
if %errorlevel% neq 0 (
    echo  %ERR% 未找到 gcc 编译器！
    echo  %INFO% 请安装 MinGW 或 MSYS2
    call :section_footer
    pause
    goto menu
)

echo  %C_CYAN%[1/2]%C_RESET% 正在编译服务器程序...
gcc server.c simple_database.c -o server.exe -lsqlite3 -lws2_32 -O2 2>&1
if %errorlevel% neq 0 (
    echo  %ERR% 编译失败！请检查环境配置。
    echo  %INFO% 确保已安装 SQLite3 库
    call :section_footer
    pause
    goto menu
)
echo  %OK% server.exe 编译完成！

echo  %C_CYAN%[2/2]%C_RESET% 正在编译测试程序...
gcc test.c simple_database.c -o test.exe -lsqlite3 -O2 2>&1
if %errorlevel% neq 0 (
    echo  %WARN% test.exe 编译失败 (不影响服务器运行)
) else (
    echo  %OK% test.exe 编译完成！
)

echo(
call :section_header "✅ 编译完成，即将启动服务器..."
echo(
echo  %INFO% 服务器地址：%C_GREEN%http://localhost:8080%C_RESET%
echo  %INFO% 按 %C_RED%Ctrl+C%C_RESET% 可停止服务器
call :section_footer
timeout /t 2 >nul

if not exist "server.exe" (
    echo  %ERR% server.exe 未找到！
    pause
    goto menu
)
server.exe
pause
goto menu

REM ========== 2. 仅编译 ==========
:build
call :section_header "🔨 编译项目"

where gcc >nul 2>&1
if %errorlevel% neq 0 (
    echo  %ERR% 未找到 gcc 编译器！
    echo  %INFO% 请安装 MinGW 或 MSYS2
    call :section_footer
    pause
    goto menu
)

echo  正在编译服务器程序...
gcc server.c simple_database.c -o server.exe -lsqlite3 -lws2_32 -O2 2>&1
if %errorlevel% neq 0 (
    echo  %ERR% 服务器编译失败！
    echo  %INFO% 确保已安装 SQLite3 库
    call :section_footer
    pause
    goto menu
)
echo  %OK% server.exe 编译完成！

echo(
echo  正在编译测试程序...
gcc test.c simple_database.c -o test.exe -lsqlite3 -O2 2>&1
if %errorlevel% neq 0 (
    echo  %WARN% test.exe 编译失败
) else (
    echo  %OK% test.exe 编译完成！
)

call :section_footer
echo  %OK% 所有编译任务完成！
echo(
pause
goto menu

REM ========== 3. 测试数据库 ==========
:testdb
call :section_header "🧪 测试数据库功能"

if not exist "test.exe" (
    echo  %INFO% test.exe 不存在，正在自动编译...
    echo(
    where gcc >nul 2>&1
    if %errorlevel% neq 0 (
        echo  %ERR% 未找到 gcc 编译器！
        call :section_footer
        pause
        goto menu
    )
    gcc test.c simple_database.c -o test.exe -lsqlite3 -O2 2>&1
    if %errorlevel% neq 0 (
        echo  %ERR% 编译失败！
        call :section_footer
        pause
        goto menu
    )
    echo  %OK% test.exe 编译完成！
    echo(
)

echo  %C_CYAN%▶ 正在运行数据库测试...%C_RESET%
echo  %C_CYAN%════════════════════════════════════════════════════%C_RESET%
echo(
test.exe
echo(
echo  %C_CYAN%════════════════════════════════════════════════════%C_RESET%
call :section_footer
echo  %OK% 测试完成！
pause
goto menu

REM ========== 4. 启动服务器 ==========
:runserver
call :section_header "⚡ 启动服务器"

if not exist "server.exe" (
    echo  %INFO% server.exe 不存在，正在自动编译...
    echo(
    where gcc >nul 2>&1
    if %errorlevel% neq 0 (
        echo  %ERR% 未找到 gcc 编译器！
        call :section_footer
        pause
        goto menu
    )
    gcc server.c simple_database.c -o server.exe -lsqlite3 -lws2_32 -O2 2>&1
    if %errorlevel% neq 0 (
        echo  %ERR% 编译失败！
        call :section_footer
        pause
        goto menu
    )
    echo  %OK% server.exe 编译完成！
    echo(
)

echo  %C_GREEN%  ╭──────────────────────────────────────────╮%C_RESET%
echo  %C_GREEN%  │  🌐 服务器地址：http://localhost:8080     │%C_RESET%
echo  %C_GREEN%  │  ⏹  按 Ctrl+C 可停止服务器               │%C_RESET%
echo  %C_GREEN%  ╰──────────────────────────────────────────╯%C_RESET%
echo(
call :section_footer
server.exe
pause
goto menu

REM ========== 5. 打开前端页面 ==========
:openfront
call :section_header "🌐 打开前端页面"

if not exist "login.html" (
    echo  %ERR% 未找到 login.html 文件！
    call :section_footer
    pause
    goto menu
)

echo  %C_CYAN%▶ 正在打开登录页面...%C_RESET%
start "" "login.html"
echo  %OK% 已在浏览器中打开 login.html
echo(
echo  %INFO% 请确保服务器已启动 (%C_GREEN%http://localhost:8080%C_RESET%)
call :section_footer
pause
goto menu

REM ========== 6. 查看使用说明 ==========
:help
cls
echo(
echo  %C_BG_BLUE%                                                     %C_RESET%
echo  %C_BG_BLUE%%C_BOLD%%C_WHITE%         📖  使  用  说  明                    %C_RESET%%C_BG_BLUE%   %C_RESET%
echo  %C_BG_BLUE%                                                     %C_RESET%
echo(
echo  %C_CYAN%╔════════════════════════════════════════════════════╗%C_RESET%
echo  %C_CYAN%║%C_RESET%  %C_BOLD%%C_YELLOW%  🔧 环境要求：%C_RESET%                              %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    1. MinGW 或 MSYS2 (提供 gcc 编译器)          %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    2. SQLite3 开发库                            %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%                                                    %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%  %C_BOLD%%C_YELLOW%  🚀 快速开始：%C_RESET%                              %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    选择 %C_GREEN%[1]%C_RESET% 一键编译并启动服务器                %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    - 第一次使用会自动编译                      %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    - 编译成功后自动启动服务器                  %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    - 然后选择 %C_YELLOW%[5]%C_RESET% 打开前端页面                %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%                                                    %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%  %C_BOLD%%C_YELLOW%  🌐 服务器默认地址：%C_RESET%                      %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    %C_GREEN%http://localhost:8080%C_RESET%                       %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%                                                    %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%  %C_BOLD%%C_YELLOW%  📄 前端页面：%C_RESET%                              %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    login.html   - 登录页                        %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    goods.html   - 商品列表                      %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    publish.html - 发布图书                      %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    mydata.html  - 个人中心                      %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    detail.html  - 图书详情                      %C_CYAN%║%C_RESET%
echo  %C_CYAN%║%C_RESET%    mine.html    - 我的页面                      %C_CYAN%║%C_RESET%
echo  %C_CYAN%╚════════════════════════════════════════════════════╝%C_RESET%
echo(
pause
goto menu

REM ========== 0. 退出 ==========
:end
echo(
echo  %C_BG_BLUE%                                                     %C_RESET%
echo  %C_BG_BLUE%%C_BOLD%%C_WHITE%       🙏 感谢使用二手图书借阅平台，再见！       %C_RESET%%C_BG_BLUE%   %C_RESET%
echo  %C_BG_BLUE%                                                     %C_RESET%
echo(
timeout /t 2 >nul
exit /b 0

REM ========== 辅助子程序 ==========
:section_header
cls
echo(
echo  %C_BG_CYAN%                                                     %C_RESET%
echo  %C_BG_CYAN%%C_BOLD%%C_WHITE%  %~1                                      %C_RESET%%C_BG_CYAN%   %C_RESET%
echo  %C_BG_CYAN%                                                     %C_RESET%
echo(
goto :eof

:section_footer
echo(
echo  %C_CYAN%════════════════════════════════════════════════════%C_RESET%
echo(
goto :eof