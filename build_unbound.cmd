@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "F=/nologo /MP /std:c++17 /O2 /MT /EHsc /W4 /WX /utf-8 /DNOMINMAX /DWIN32_LEAN_AND_MEAN"
set "S=%~dp0src\unbound"
set "M="%S%\files.cpp" "%S%\config.cpp" "%S%\state.cpp" "%S%\log.cpp""
if not exist "%~dp0build\tests" mkdir "%~dp0build\tests"
if not exist "%~dp0build\unbound" mkdir "%~dp0build\unbound"
cd /d "%~dp0build\tests" || exit /b 1
cl %F% "%~dp0src\tests\tests.cpp" %M% /Fe:tests.exe || exit /b 1
if exist run rmdir /s /q run
mkdir run
.\tests.exe run || exit /b 1
cl %F% /DVICEHOOK_BUILDING /external:I "%~dp0sdk\inc" /external:W0 "%~dp0src\tests\companion_test.cpp" "%S%\companion.cpp" "%S%\log.cpp" /Fe:companion_test.exe || exit /b 1
.\companion_test.exe || exit /b 1
cl %F% /DVICEHOOK_BUILDING /external:I "%~dp0sdk\inc" /external:W0 "%~dp0src\tests\freedom_test.cpp" "%S%\weapons.cpp" "%S%\story.cpp" "%S%\inspector.cpp" %M% /Fe:freedom_test.exe || exit /b 1
.\freedom_test.exe run || exit /b 1
cl %F% /DVICEHOOK_BUILDING /external:I "%~dp0sdk\inc" /external:W0 "%~dp0src\tests\engine_test.cpp" "%S%\engine.cpp" "%S%\log.cpp" /Fe:engine_test.exe || exit /b 1
.\engine_test.exe || exit /b 1
cl %F% /DVICEHOOK_BUILDING /external:I "%~dp0sdk\inc" /external:W0 "%~dp0src\tests\clock_test.cpp" "%S%\clock.cpp" "%S%\cover.cpp" "%S%\hospital.cpp" "%S%\ambulance.cpp" "%S%\log.cpp" /Fe:clock_test.exe || exit /b 1
.\clock_test.exe || exit /b 1
cl %F% /DVICEHOOK_BUILDING /external:I "%~dp0sdk\inc" /external:W0 "%~dp0src\tests\places_test.cpp" "%S%\places.cpp" "%S%\story.cpp" %M% /Fe:places_test.exe || exit /b 1
.\places_test.exe || exit /b 1
cl %F% /DVICEHOOK_BUILDING /external:I "%~dp0sdk\inc" /external:W0 "%~dp0src\tests\ambulance_test.cpp" "%S%\ambulance.cpp" "%S%\log.cpp" /Fe:ambulance_test.exe || exit /b 1
.\ambulance_test.exe || exit /b 1
cd /d "%~dp0build\unbound" || exit /b 1
cl %F% /external:I "%~dp0sdk\inc" /external:W0 /LD "%S%\plugin.cpp" "%S%\engine.cpp" "%S%\companion.cpp" "%S%\weapons.cpp" "%S%\story.cpp" "%S%\inspector.cpp" "%S%\clock.cpp" "%S%\cover.cpp" "%S%\hospital.cpp" "%S%\ambulance.cpp" "%S%\places.cpp" %M% /Fe:UNBOUND.asi /link "%~dp0sdk\lib\ViceHook.lib"
