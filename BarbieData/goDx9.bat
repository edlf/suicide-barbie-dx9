@rem Exports every scene folder that has a goDx9.bat.
@setlocal
@call "%~dp0exportTools.bat" || exit /b 1
@set failed=0
@for /r "%~dp0" %%s in (goDx9.bat) do @if exist "%%s" if /i not "%%~dps"=="%~dp0" (
  echo %%~dps
  call "%%s" || set failed=1
)
@if %failed%==1 echo Some scenes failed to export, see the .fbx.out files.
@exit /b %failed%
