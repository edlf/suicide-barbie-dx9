@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\back_02.msk" del "dx9\back_02.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 back_02.fbx >back_02.fbx.out
@if not exist "dx9\back_02.msk" (echo Export of %~dp0back_02.fbx failed, see back_02.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
