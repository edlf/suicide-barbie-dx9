@rem Replaces the exported meshes of the current scene folder by the more complete ones of the first PSP release candidate
@rem in its psp folder: the final FBX files of some scenes had polygons removed for speed after it.
@rem Called by the goDx9.bat of those scenes after ImportScene.
@setlocal
@set failed=0
@for %%m in (psp\*.msh) do @"%MUTALISK_TOOLS%\ConvertPspMesh.exe" "%%m" "dx9\%%~nxm" || set failed=1
@exit /b %failed%
