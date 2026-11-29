@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\flower.msk" del "dx9\flower.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 flower.fbx >flower.fbx.out
@if not exist "dx9\flower.msk" (echo Export of %~dp0flower.fbx failed, see flower.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
