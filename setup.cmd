@echo off
rem Extract the disc and recompile the game to C, on Windows. Usage: setup.cmd <game.iso>
rem The same steps as setup.sh. Needs CMake and a C compiler (Visual Studio or
rem MinGW) on PATH; the disc is copied with PowerShell, which Windows includes.
setlocal
if "%~1"=="" goto usage
if not "%~2"=="" goto usage
if not exist "%~1" (echo setup: no such file: %1 1>&2 & exit /b 1)
set "ISO=%~f1"
cd /d "%~dp0"
if not exist data\disc mkdir data\disc
if not exist gen mkdir gen

cmake -S psprecomp -B build\tool -DCMAKE_BUILD_TYPE=Release >nul
if errorlevel 1 exit /b 1
cmake --build build\tool --target allegrexrecomp --config Release
if errorlevel 1 exit /b 1
rem Single-config generators put it in allegrexrecomp\, Visual Studio in allegrexrecomp\Release\.
set "TOOL="
for /r build\tool\tools\allegrexrecomp %%f in (allegrexrecomp.exe) do if exist "%%f" set "TOOL=%%f"
if not defined TOOL (echo setup: allegrexrecomp.exe was not built 1>&2 & exit /b 1)

rem Copy every file out by sector, as `ls` lists them: "size lba=N /path".
rem Directory rows start with "d". ISO and tool paths travel in variables,
rem not quotes, because disc names carry commas and parentheses.
echo copying the disc into data\disc ...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ErrorActionPreference = 'Stop';" ^
  "$disc = Join-Path (Get-Location) 'data\disc';" ^
  "$iso = [IO.File]::OpenRead($env:ISO);" ^
  "foreach ($row in & $env:TOOL ls $env:ISO) {" ^
  "  if ($row -match '^d' -or $row -notmatch '^\s*(\d+)\s+lba=(\d+)\s+(/.+)$') { continue }" ^
  "  $size = [int]$Matches[1]; $out = Join-Path $disc ($Matches[3].Substring(1) -replace '/', '\');" ^
  "  [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($out));" ^
  "  $buf = New-Object byte[] $size; $iso.Position = [long]$Matches[2] * 2048; $n = 0;" ^
  "  while ($n -lt $size) { $r = $iso.Read($buf, $n, $size - $n); if ($r -le 0) { throw ('short read: ' + $Matches[3]) }; $n += $r }" ^
  "  [IO.File]::WriteAllBytes($out, $buf)" ^
  "}" ^
  "$iso.Close()"
if errorlevel 1 exit /b 1

rem The PRX's relocations are segment-relative: lift it to where a PSP loads it.
rem Keep BASE in step with src/main.c.
set BASE=0x08804000
"%TOOL%" relocate data/disc/PSP_GAME/SYSDIR/BOOT.BIN %BASE% data/boot.img
if errorlevel 1 exit /b 1
"%TOOL%" emit data/disc/PSP_GAME/SYSDIR/BOOT.BIN gen bomberman --base %BASE%
if errorlevel 1 exit /b 1

rem The file list the Android build unpacks its assets by: forward slashes,
rem byte order, LF line ends -- the same bytes setup.sh writes.
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ErrorActionPreference = 'Stop'; $root = (Resolve-Path 'data').Path;" ^
  "$files = @(Get-ChildItem -Recurse -File 'data\disc') + @(Get-Item 'data\boot.img') | ForEach-Object { $_.FullName.Substring($root.Length + 1) -replace '\\', '/' };" ^
  "[Array]::Sort($files, [StringComparer]::Ordinal);" ^
  "[IO.File]::WriteAllText((Join-Path $root 'files.txt'), (($files -join [char]10) + [char]10))"
if errorlevel 1 exit /b 1

echo done: cmake -S . -B build ^&^& cmake --build build --config Release
exit /b 0

:usage
echo usage: %~nx0 ^<game.iso^> 1>&2
exit /b 2
