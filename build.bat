@echo off
REM Builds patrol.csc for GTA V on PS3.
REM Put the "SC-CL-compiler-windows" folder from GitHub Actions next to this file
REM and name it sccl-bin (it must contain SC-CL.exe and an include folder).

cd /d %~dp0
if not exist sccl-bin\SC-CL.exe (
    echo Could not find sccl-bin\SC-CL.exe - see README.md
    pause
    exit /b 1
)

if not exist out mkdir out

echo Building patrol.csc for GTA V (PS3)...
sccl-bin\SC-CL.exe -platform=PSX -target=GTAV -O2 -name=patrol -out-dir=out\ src\patrol.c -- -I "%CD%\sccl-bin\include"

echo.
echo Done. Your file is in the out folder.
pause
