@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\telephone_trans.msk" del "dx9\telephone_trans.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 telephone_trans.fbx >telephone_trans.fbx.out
@if not exist "dx9\telephone_trans.msk" (echo Export of %~dp0telephone_trans.fbx failed, see telephone_trans.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
