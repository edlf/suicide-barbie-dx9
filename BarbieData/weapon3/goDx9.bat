@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\weapon3.msk" del "dx9\weapon3.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 weapon3.fbx >weapon3.fbx.out
@if not exist "dx9\weapon3.msk" (echo Export of %~dp0weapon3.fbx failed, see weapon3.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
