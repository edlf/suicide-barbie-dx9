@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\walk.msk" del "dx9\walk.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 walk.fbx >walk.fbx.out
@if not exist "dx9\walk.msk" (echo Export of %~dp0walk.fbx failed, see walk.fbx.out& verify bad 2>nul& goto end)
@if exist "dx9\back.msk" del "dx9\back.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 back.fbx >back.fbx.out
@if not exist "dx9\back.msk" (echo Export of %~dp0back.fbx failed, see back.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
