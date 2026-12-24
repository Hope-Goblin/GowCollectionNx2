@echo off
setlocal
title God of War Collection for Nintendo Switch 2
cd /d "%~dp0"
if "%~1"=="" goto how
if not exist "%~1\PCSA00126\" goto how
where docker >nul 2>nul || goto nodocker
docker info >nul 2>nul || goto notopen
docker image inspect gow-game-files >nul 2>nul && goto make
echo Preparing the tools. This happens once and takes a while.
echo.
docker build --target maker -t gow-game-files docker || goto failed
:make
if not exist dist mkdir dist
docker run --rm -v "%cd%:/port" -v "%~f1:/game:ro" -v gow-game-files-work:/port/work gow-game-files bash /port/scripts/all.sh sources game recompile shaders menu gamefile package || goto failed
echo.
echo DONE. Copy everything inside the "dist" folder to the root of your SD card.
start "" "%cd%\dist"
goto end
:how
echo Drag your game folder onto make-game-files.bat.
echo It is the folder that has PCSA00126 and elf inside. README.md shows how it should look.
goto end
:nodocker
echo Docker Desktop is not installed. Get it here, then try again:
echo   https://www.docker.com/products/docker-desktop/
goto end
:notopen
echo Docker Desktop is installed but not running. Open it, wait until it says it is running, then try again.
goto end
:failed
echo.
echo It did not finish. The lines above say why; README.md has a list of common problems.
echo What was already done is kept: you can simply try again.
:end
echo.
pause
