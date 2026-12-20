@echo off
setlocal
set "SRC=%~dp0"
if not defined UNION_SDK set "UNION_SDK=%SRC%vendor\template\dependencies\union"
if not exist "%UNION_SDK%\union-api\CMakeLists.txt" (
    echo Run scripts\fetch-sdk.ps1 or set UNION_SDK to an initialized dependencies\union directory.
    exit /b 1
)
for /f "usebackq tokens=*" %%v in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%v"
if not defined VSROOT (
    echo Install Visual Studio Build Tools with MSVC for x86 and the Windows SDK.
    exit /b 1
)
call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -no_logo -arch=x86 -host_arch=x64
if errorlevel 1 exit /b 1
cmake -S "%SRC%." -B "%SRC%build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl "-DUNION_SDK:PATH=%UNION_SDK%" -DGOTHICTEST_BUILD_PLUGIN=ON -DBUILD_TESTING=ON
if errorlevel 1 exit /b 1
cmake --build "%SRC%build" --parallel 4
if errorlevel 1 exit /b 1
ctest --test-dir "%SRC%build" --output-on-failure --no-tests=error
if errorlevel 1 exit /b 1
cmake --install "%SRC%build" --prefix "%SRC%artifacts"
exit /b %errorlevel%
