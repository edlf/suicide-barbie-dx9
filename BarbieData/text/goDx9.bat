@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\text.msk" del "dx9\text.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 text.fbx >text.fbx.out
@if not exist "dx9\text.msk" (echo Export of %~dp0text.fbx failed, see text.fbx.out& verify bad 2>nul& goto end)
@if exist "dx9\undertext.msk" del "dx9\undertext.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 undertext.fbx >undertext.fbx.out
@if not exist "dx9\undertext.msk" (echo Export of %~dp0undertext.fbx failed, see undertext.fbx.out& verify bad 2>nul& goto end)
@if exist "dx9\back.msk" del "dx9\back.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 back.fbx >back.fbx.out
@if not exist "dx9\back.msk" (echo Export of %~dp0back.fbx failed, see back.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
