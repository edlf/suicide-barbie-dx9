@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\bull1.msk" del "dx9\bull1.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 bull1.fbx >bull1.fbx.out
@if not exist "dx9\bull1.msk" (echo Export of %~dp0bull1.fbx failed, see bull1.fbx.out& verify bad 2>nul& goto end)
@call "..\convertPspMeshes.bat" || (echo Converting the PSP meshes of %~dp0 failed& goto end)
:end
@popd & exit /b %errorlevel%
