@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\telephone_s4.msk" del "dx9\telephone_s4.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 telephone_s4.fbx >telephone_s4.fbx.out
@if not exist "dx9\telephone_s4.msk" (echo Export of %~dp0telephone_s4.fbx failed, see telephone_s4.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
