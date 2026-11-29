@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\reload.msk" del "dx9\reload.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 reload.fbx >reload.fbx.out
@if not exist "dx9\reload.msk" (echo Export of %~dp0reload.fbx failed, see reload.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
