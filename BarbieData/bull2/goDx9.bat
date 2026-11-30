@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
@if not exist dx9 mkdir dx9
@if exist "dx9\bull2.msk" del "dx9\bull2.msk"
"%MUTALISK_TOOLS%\ImportScene.exe" dx9 bull2.fbx >bull2.fbx.out
@if not exist "dx9\bull2.msk" (echo Export of %~dp0bull2.fbx failed, see bull2.fbx.out& verify bad 2>nul& goto end)
@call "..\convertPspMeshes.bat" || (echo Converting the PSP meshes of %~dp0 failed& goto end)
:end
@popd & exit /b %errorlevel%
