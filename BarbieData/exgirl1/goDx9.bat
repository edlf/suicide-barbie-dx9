@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\exgirl1.msk" del "dx9\exgirl1.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 exgirl1.fbx >exgirl1.fbx.out
@if not exist "dx9\exgirl1.msk" (echo Export of %~dp0exgirl1.fbx failed, see exgirl1.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
