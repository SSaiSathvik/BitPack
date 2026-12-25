@echo off
setlocal
cd /d "%~dp0"
set "work=%TEMP%\BitPack-%RANDOM%-%RANDOM%"
mkdir "%work%" || goto fail
bitpack.exe compress src\main.c "%work%\demo.bpk" || goto fail
bitpack.exe test "%work%\demo.bpk" || goto fail
bitpack.exe decompress "%work%\demo.bpk" "%work%\restored.c" || goto fail
fc.exe /b src\main.c "%work%\restored.c" || goto fail
echo PASS - Restored file matches the original byte for byte.
echo Demo files are in "%work%"
pause
exit /b 0
:fail
echo Demo failed. Check the messages above.
pause
exit /b 1
