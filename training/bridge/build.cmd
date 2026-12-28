@echo off
setlocal
if not "%TF_QUIET%"=="1" exit /b 2
if not defined TF_STUDY_PYTHON exit /b 3
if not defined TF_VCVARS exit /b 4
call "%TF_VCVARS%" >nul
if errorlevel 1 exit /b 5
set "VSLANG=1033"
if not exist "build\bridge" mkdir "build\bridge"
if not exist "build\rel9\forge.lib" exit /b 6
if not exist "%TF_STUDY_PYTHON%\libs\python3.lib" exit /b 7
cl /nologo /LD /EHsc /std:c++20 /utf-8 /permissive- /Zc:__cplusplus /O2 /Ob2 /MT /W3 /DNDEBUG /DNOMINMAX /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /D_WIN32_WINNT=0x0A00 /DWIN32 /D_WINDOWS /Isrc /Ibuild\rel9\generated /Ivendor /I"%TF_STUDY_PYTHON%\include" /Fobuild\bridge\bridge.obj training\bridge\bridge.cpp /link /LIBPATH:"%TF_STUDY_PYTHON%\libs" build\rel9\forge.lib python3.lib shell32.lib winspool.lib user32.lib gdi32.lib ole32.lib oleaut32.lib uuid.lib comdlg32.lib advapi32.lib /OUT:build\bridge\_tideforge_local.pyd /IMPLIB:build\bridge\static.lib
exit /b %errorlevel%
