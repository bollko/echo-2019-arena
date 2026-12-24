@echo off
rem Builds EchoTrails.dll (Visual Studio C++ tools).
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist obj mkdir obj
cl /nologo /O2 /MT /EHsc /std:c++17 /W3 /utf-8 /Fo"obj\\" /c trails.cpp || exit /b 1
cl /nologo /O2 /MT /W3 /Fo"obj\\" /c ..\minhook\buffer.c ..\minhook\hook.c ..\minhook\trampoline.c ..\minhook\hde\hde64.c || exit /b 1
link /nologo /DLL /OUT:EchoTrails.dll obj\*.obj || exit /b 1
echo Built EchoTrails.dll
