@pushd "%~dp0"
@call "..\..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\beer1.msk" del "dx9\beer1.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 beer1.fbx >beer1.fbx.out
@if not exist "dx9\beer1.msk" (echo Export of %~dp0beer1.fbx failed, see beer1.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
