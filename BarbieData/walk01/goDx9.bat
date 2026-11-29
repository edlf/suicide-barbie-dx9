@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\walk01.msk" del "dx9\walk01.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 walk01.fbx >walk01.fbx.out
@if not exist "dx9\walk01.msk" (echo Export of %~dp0walk01.fbx failed, see walk01.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
