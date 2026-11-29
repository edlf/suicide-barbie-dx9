@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\jealousy.msk" del "dx9\jealousy.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 jealousy.fbx >jealousy.fbx.out
@if not exist "dx9\jealousy.msk" (echo Export of %~dp0jealousy.fbx failed, see jealousy.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
