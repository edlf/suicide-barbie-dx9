@rem Locates the asset tools (ImportScene.exe, CompressIntroAnim.exe), which the solution builds into build\tools.
@rem Set MUTALISK_TOOLS to use them from another folder.
@if not defined MUTALISK_TOOLS set "MUTALISK_TOOLS=%~dp0..\build\tools"
@if exist "%MUTALISK_TOOLS%\ImportScene.exe" if exist "%MUTALISK_TOOLS%\CompressIntroAnim.exe" exit /b 0
@echo The asset tools were not found in "%MUTALISK_TOOLS%". Build ScenePlayer_2022.sln first, or set MUTALISK_TOOLS to their folder.
@exit /b 1
