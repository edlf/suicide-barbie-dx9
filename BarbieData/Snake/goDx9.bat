@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\snake.msk" del "dx9\snake.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 snake.fbx >snake.fbx.out
@if not exist "dx9\snake.msk" (echo Export of %~dp0snake.fbx failed, see snake.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
