@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\logo.msk" del "dx9\logo.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 logo.fbx >logo.fbx.out
@if not exist "dx9\logo.msk" (echo Export of %~dp0logo.fbx failed, see logo.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
