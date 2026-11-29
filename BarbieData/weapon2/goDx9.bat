@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\gun.msk" del "dx9\gun.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 gun.fbx >gun.fbx.out
@if not exist "dx9\gun.msk" (echo Export of %~dp0gun.fbx failed, see gun.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
