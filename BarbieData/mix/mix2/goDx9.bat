@pushd "%~dp0"
@call "..\..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\mix2.msk" del "dx9\mix2.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 mix2.fbx >mix2.fbx.out
@if not exist "dx9\mix2.msk" (echo Export of %~dp0mix2.fbx failed, see mix2.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
