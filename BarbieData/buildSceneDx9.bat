@rem Exports one scene folder for DX9: buildSceneDx9.bat <folder>, e.g. buildSceneDx9.bat beer\beer1
@pushd "%~dp0%~1" || exit /b 1
@call "%~dp0%~1\goDx9.bat"
@set "result=%errorlevel%"
@popd
@exit /b %result%
