@rem Locates the exporter of the original suicide-barbie repository (Tools\bin), which this repository does not include.
@rem Set MUTALISK_TOOLS to that folder when the original checkout is not next to this one.
@if not defined MUTALISK_TOOLS set "MUTALISK_TOOLS=%~dp0..\..\suicide-barbie\Tools\bin"
@if exist "%MUTALISK_TOOLS%\ImportScene.exe" exit /b 0
@echo ImportScene.exe not found in "%MUTALISK_TOOLS%". Set MUTALISK_TOOLS to the Tools\bin folder of the original suicide-barbie repository.
@exit /b 1
