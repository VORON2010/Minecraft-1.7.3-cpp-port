@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d C:\Users\Vlad\CLionProjects\beta1.7.3cpp-main
cmake --build cmake-build-release -j 3 %*
