@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\exgirl2.msk" del "dx9\exgirl2.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 exgirl2.fbx >exgirl2.fbx.out
@if not exist "dx9\exgirl2.msk" (echo Export of %~dp0exgirl2.fbx failed, see exgirl2.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
