@echo off
title instagram bot launcher
color 0A

echo ==========================================
echo    auto instagram bot + gemini ai suite
echo ==========================================


:: 1. Compile C++ Code
echo.
echo [1/4] compiling c++ bot...
mkdir build 2>nul
g++ src\screen.cpp -o build\screen.exe -lgdi32 -luser32 -pthread
if %errorlevel% neq 0 (
    echo [error] compilation failed! check your c++ code.
    pause
    exit /b %errorlevel%
)
echo [success] compilation complete.

:: 2. Ensure logs folder exists for the web server
if not exist "logs" mkdir "logs"

:: 3. Start Python Web Server in a new window
echo.
echo [2/4] starting ai logs web dashboard...
start "ai logs dashboard" cmd /c "title web dashboard && color 0B && echo starting web server on port 8000... && cd logs && python -m http.server 8000"

:: 4. Start AI Brain in a new window
echo.
echo [3/4] starting gemini ai bridge...
start "gemini ai brain" cmd /k "title ai brain && color 0D && python src\ai_brain.py"

:: 5. Run the Bot in the current window
echo.
echo [4/4] starting main c++ bot...
echo ------------------------------------------
echo [info] web dashboard is running at: http://localhost:8000
echo [info] press ~ to pause the bot.
echo [info] close this window to stop everything.
echo ------------------------------------------
echo.

build\screen.exe

pause
