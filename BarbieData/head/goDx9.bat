@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\head.msk" del "dx9\head.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 head.fbx >head.fbx.out
@if not exist "dx9\head.msk" (echo Export of %~dp0head.fbx failed, see head.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
