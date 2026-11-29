@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\suicidebarbie1.msk" del "dx9\suicidebarbie1.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 suicidebarbie1.fbx >suicidebarbie1.fbx.out
@if not exist "dx9\suicidebarbie1.msk" (echo Export of %~dp0suicidebarbie1.fbx failed, see suicidebarbie1.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
