@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\suicidebarbie2.msk" del "dx9\suicidebarbie2.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 suicidebarbie2.fbx >suicidebarbie2.fbx.out
@if not exist "dx9\suicidebarbie2.msk" (echo Export of %~dp0suicidebarbie2.fbx failed, see suicidebarbie2.fbx.out& verify bad 2>nul& goto end)
@if exist "dx9\suicidebarbie_back2.msk" del "dx9\suicidebarbie_back2.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 suicidebarbie_back2.fbx >suicidebarbie_back2.fbx.out
@if not exist "dx9\suicidebarbie_back2.msk" (echo Export of %~dp0suicidebarbie_back2.fbx failed, see suicidebarbie_back2.fbx.out& verify bad 2>nul& goto end)
:end
@popd & exit /b %errorlevel%
