@echo off
REM Builds patrol.sco for both episodes.
REM Put the "SC-CL-compiler-windows" folder from GitHub Actions next to this file
REM and name it sccl-bin (it must contain SC-CL.exe and an include folder).

cd /d %~dp0
if not exist sccl-bin\SC-CL.exe (
    echo Could not find sccl-bin\SC-CL.exe - see README.md
    pause
    exit /b 1
)

if not exist out\TBoGT mkdir out\TBoGT
if not exist out\TLAD  mkdir out\TLAD

echo Building for The Ballad of Gay Tony...
sccl-bin\SC-CL.exe -platform=PSX -target=GTAIV_TBOGT -O2 -name=patrol -out-dir=out\TBoGT src\patrol.c -- -I "%CD%\sccl-bin\include"

echo Building for The Lost and Damned...
sccl-bin\SC-CL.exe -platform=PSX -target=GTAIV_TLAD -O2 -name=patrol -out-dir=out\TLAD src\patrol.c -- -I "%CD%\sccl-bin\include"

echo.
echo Done. Your files are in the out folder.
pause
