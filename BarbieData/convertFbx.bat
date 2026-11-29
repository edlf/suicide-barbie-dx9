@rem Converts every scene .fbx (FBX 6.1) to binary FBX 7.4 for Blender, written next to it as <scene>.fbx74.fbx.
@rem Needs ConvertFbx.exe, built from Tools\ConvertFbx\ConvertFbx.vcxproj into build\tools.
@setlocal
@set "converter=%~dp0..\build\tools\ConvertFbx.exe"
@if not exist "%converter%" (echo ConvertFbx.exe not found in "%~dp0..\build\tools", build Tools\ConvertFbx\ConvertFbx.vcxproj first.& exit /b 1)
@set failed=0
@for /r "%~dp0" %%f in (*.fbx) do @call :convert "%%f"
@if %failed%==1 echo Some scenes failed to convert.
@exit /b %failed%

:convert
@set "name=%~n1"
@if /i "%name:~-6%"==".fbx74" exit /b 0
@"%converter%" "%~1" "%~dpn1.fbx74.fbx" || set failed=1
@exit /b 0
