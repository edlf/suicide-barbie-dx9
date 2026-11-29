@rem Packs the frames of the logo loop into loop128.bin and loop16.bin for the intro.
@pushd "%~dp0"
@call "..\exportTools.bat" || goto end
"%MUTALISK_TOOLS%\CompressIntroAnim.exe" logo\logo.128 loop128.bin || goto end
"%MUTALISK_TOOLS%\CompressIntroAnim.exe" logo\logo.16 loop16.bin || goto end
:end
@popd & exit /b %errorlevel%
