@echo off
if not exist data mkdir data
gcc -Wall -Wextra -O2 src/server.c src/resources.c src/requests.c src/volunteers.c src/history.c src/utils.c -o rescueconnect.exe -lws2_32
if %ERRORLEVEL% NEQ 0 (
    echo Build failed!
    exit /b %ERRORLEVEL%
)
echo Build succeeded: rescueconnect.exe
