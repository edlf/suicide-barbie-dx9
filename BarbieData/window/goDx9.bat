@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\window.msk" del "dx9\window.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 window.fbx >window.fbx.out
@if not exist "dx9\window.msk" (echo Export of %~dp0window.fbx failed, see window.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
