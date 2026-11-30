###  Suicide Barbie by The Black Lotus
####      DX9 buildable project for VS 2022

The demo runs from start to end, with the intro, music and effects ported from the PSP release.
Any key skips the intro. Unlike on PSP it plays after loading has finished, not during it.

On PC the space bar pauses, left and right scrub (a hundredth of a second with Alt held), up and down change the speed, page up and page down go to the previous and next scene, R restarts, Tab hides the text and the buttons, F1 shows the help and Escape quits. The buttons at the top right do the same, and their list jumps to a scene; the text shows the demo time, the speed and the scene playing. The scenes, and where they start, are in `DemoParts.h`, which the Xbox menu uses too.

As on the Xbox, the scenes' textures are loaded and freed while the demo plays, at the load points of the PSP release (`TestDemo.cpp`): a thread of its own reads the PNG files (with stb_image, in `ThirdParty\stb`), and the textures are made at the start of a frame (`Modules\player\dx9TextureStreamer.cpp`). After a seek the load points up to the new time are played again, so the textures are those of playing up to it. `ScenePlayer.exe --preload-textures` loads every texture with its scene before the demo starts instead.


#### Requirements
* Visual Studio 2022 (v143 toolset) with a Windows 10 or 11 SDK
* D3DX9 comes from the `Microsoft.DXSDK.D3DX` NuGet package; Visual Studio restores it on the first build, from the command line run `msbuild ScenePlayer_2022.sln -t:restore -p:RestorePackagesConfig=true` first
* Only for exporting the assets: the [Autodesk FBX SDK 2020.3](https://aps.autodesk.com/developer/overview/fbx-sdk) (under Autodesk's own licence, so it is not included), installed in its default folder or pointed to by `FBX_SDK_DIR`. Without it `ImportScene` and `ConvertFbx` are skipped with a warning and the demo still builds
* Build `ScenePlayer_2022.sln` (x86); output goes to `build/<configuration>`, and the demo runs from the `BarbieData` folder
* The solution builds the asset tools first, as x64 programs in `build\tools`: `ImportScene`, `CompressIntroAnim` and `ConvertFbx`
* Lua 5.5.1, used by the player and the exporter for the `.props` files, is in `ThirdParty`


#### Packaging a release
`package.ps1` builds the demo in Release and writes `build\package\SuicideBarbie.zip`: `ScenePlayer.exe`, the effect files, the D3DX DLL and the data the demo loads (the scenes' `dx9` folders, the intro images and the music, as Ogg Vorbis only), all in one folder, so the demo runs by opening `ScenePlayer.exe`.
* On PC the demo plays `music\suicidebarbie.ogg`, decoded with stb_vorbis (`ThirdParty\stb`), or the WAV when there is no Ogg file; the Xbox plays the WMA file
* `powershell -ExecutionPolicy Bypass -File package.ps1`, or `-Configuration Debug` for a Debug build
* It builds only the demo, not the asset tools, so the FBX SDK is not needed


#### Windows XP build
The `ReleaseXP` and `DebugXP` configurations build the demo for Windows XP SP3 and later, with the `v141` toolset of Visual Studio 2017, whose libraries still support XP (the asset tools are not built in them). Visual Studio 2022 no longer offers the XP toolset (`v141_xp`) with its Windows 7.1A SDK, so these use the current Windows SDK and mark the executable for Windows 5.01.
* In the Visual Studio 2022 installer, under Individual components, add "MSVC v141 - VS 2017 C++ x64/x86 build tools"
* The C runtime of the current Windows SDK imports six functions of Vista (`FlsAlloc`, `FlsFree`, `FlsGetValue`, `FlsSetValue`, `InitializeCriticalSectionEx`, `IsThreadAFiber`), and XP would refuse to start a program that imports them. `XpImports.asm` takes the place of these imports and `XpCompat.cpp` supplies the functions: those of Windows where it has them, otherwise thread local storage and the critical sections of XP. Check with `dumpbin /imports build\ReleaseXP\ScenePlayer.exe` that no other function of a later Windows appears after a change of the SDK
* `msbuild ScenePlayer_2022.sln -t:ScenePlayer -p:Configuration=ReleaseXP -p:Platform=x86` writes `build\ReleaseXP\ScenePlayer.exe`, and `powershell -ExecutionPolicy Bypass -File package.ps1 -XP` writes `build\package\SuicideBarbieXP.zip`
* The D3DX DLLs beside the executable are those of the DirectX SDK of June 2010, which run on XP; the C runtime is linked in, so nothing needs installing
* It needs a processor with SSE2 (Pentium 4, Athlon 64 or later) and a Direct3D 9 card with pixel shader 2.0


#### Original Xbox build (in progress)
`Xbox\ScenePlayer_Xbox.vcxproj` builds for the original Xbox with [RXDK](https://github.com/Team-Resurgent/RXDK) (the XDK on Visual Studio 2022). The intro and the whole demo play with the music and the bloom, in 64 MB, drawn with the fixed function pipeline as on PSP.
* Controller: any button skips the intro; in the demo A pauses, left and right scrub (a hundredth of a second with the left trigger held), up and down change the speed, B restarts, X switches a 16:9 screen between the picture filling it (cut at the top and bottom, the default) and the whole picture with thin bars at the sides, Y cycles the debug overlay (off, graph, frame rate, timings), Start opens a menu (resume, restart, jump to a scene, picture, overlay, speed, dashboard), Back and Start together return to the dashboard, as the demo itself does at its end (557 seconds, after the music, as in the PSP release), unless the debug overlay or the menu is open; it then returns once both are closed
* The debug overlay shows the demo time and speed, the free memory, the music's position, the frame time (the last frame's, and the average and worst of the last second), and a graph of the last second: the frame time as white bars and how far the demo time moved in each frame as yellow marks, with red lines at one and two frames of 60 Hz; in a smooth demo the yellow marks sit on top of the bars. The timings mode adds where the frame time goes, averaged over a second, in milliseconds: the start of the frame (start), the update of the demo (upd), its drawing on the CPU (draw), the GPU finishing the scenes (scn), the overlay with EndScene (ovl), the GPU finishing the screen effects and the overlay (fx), and Present (pres). It measures the GPU by waiting for it, so the CPU and the GPU no longer work at the same time and the frame rate drops; the frame rate mode shows the frame rate without that cost, and the graph mode only the graph, without the text
* Requires RXDK installed, with `RXDK_LIBS` pointing to its `xbox` folder
* `msbuild Xbox\ScenePlayer_Xbox.vcxproj -p:Configuration=Release -p:Platform=Win32` writes `build\xbox\Release\ScenePlayer.iso`, which runs in xemu as a DVD
* The project uses the XDK's own headers and 2003 C and C++ libraries with the v143 compiler; `Xbox\XboxRuntime.cpp` supplies the runtime pieces the modern compiler expects from them
* The renderer is in the `xbox*` files beside the `dx9*` ones: `Modules\effects\xboxEffects.cpp` sets up the four effects of `MutaliskUberShader.fx` as fixed function states, `Modules\player\xboxScenePlayer.cpp` draws the scenes
* The textures of each scene folder are packed by `Xbox\BuildTextureBundles.ps1` into `textures.xpr` (DXT1, or DXT5 with transparency) with the Bundler of the XDK, as part of the build; the demo loads and unloads them at the load points of the PSP release (`TestDemo.cpp`), and the scenes' meshes and animation stay loaded. A thread of its own reads the bundles from the disc, so a load point doesn't hold up a frame, and a bundle is freed once the GPU has passed a fence, without waiting for the GPU
* The disc holds only `default.xbe` and `assets.zip`: the build stages the data in `build\xbox\<configuration>\assets` and `Xbox\PackAssets.ps1` zips it (deflated, the music stored). At start the demo formats the title's utility partition on the hard disk (Z:), unpacks the zip there with zlib, showing its progress, and loads everything from there (`Xbox\DiscCache.cpp`); later starts skip this while Z: holds the data of the same zip (a marker file written last names its size and time). Without a usable hard disk it stops with an error. As in the PSP release, the scenes then load on a thread of their own while the intro plays (`TestDemo::loadScenes()`, which makes no call to the device: the meshes' vertex and index buffers are set up in memory of their own, `XGSetVertexBufferHeader`); if the intro ends first, or is skipped, a loading bar shows the rest. The start then finishes on the main thread (`TestDemo::finishStart()`), still during the intro when the loading is done before its end, so that the first textures are read meanwhile
* The music plays from `BarbieData\music\suicidebarbie.wma` (WMA 2 at 160 kbit/s, decoded by the XDK on a thread of its own, `Modules\player\xboxMusicPlayer.cpp`), which is committed. The music's position, which drives the demo time, comes from the sound hardware's 48 kHz sample counter (`DirectSoundGetSampleTime`). The file has no seek index, so a seek that lands after the time asked for is retried a second earlier, rather than decoding from the start; the overlay shows the last seek and how long the sound took to start. `Xbox\EncodeMusic.ps1` makes the WMA file again from the WAV file with ffmpeg
* The bloom reads the back buffer as a texture and replaces the passes of `ScreenEffects.fx` with texture stages (`Modules\player\xboxScreenEffects.cpp`)
* The picture follows the dashboard's video settings (`Modules\player\xboxScreenArea.h`): the picture keeps the PSP's 480 x 272 shape, filling a 16:9 TV with a little cut off at the top and bottom (or whole with thin black bars at the sides), and with wide bars above and below on a 4:3 TV. The output is progressive when the dashboard allows 480p, and 1280 x 720 when it allows 720p on an HDTV cable; at 720p the screen buffers take about 7 MB more, which leaves at least 6.5 MB free in 64 MB (xemu)


#### Exporting the assets
The exported DX9 data is committed, so this is only needed after changing a scene (`.fbx`, `.props` or textures) or the intro frames.
* `Tools\ImportScene` is the exporter of the original repository ported to the FBX SDK 2020.3, for DX9 only; it exports every scene as the original did, apart from the details below
* `Tools\CompressIntroAnim` packs the intro logo frames (`BarbieData\intro\logo`) into `loop128.bin` and `loop16.bin`
* The FBX files of `bull1` and `bull2` (the two scenes of the gun firing) are the final versions, from which polygons the cameras do not show were removed for speed after the first PSP release candidate (RC1). From other angles the gaps show: half of the inside of the silencer, parts of the pistol and of the bullets. The demo uses the more complete RC1 meshes instead, kept in the `psp` folder of those scenes; `Tools\ConvertPspMesh` converts them to the DX9 format, and their `goDx9.bat` runs it (through `BarbieData\convertPspMeshes.bat`) after `ImportScene`
* `BarbieData\exportTools.bat` finds the tools in `build\tools`; set `MUTALISK_TOOLS` to use them from another folder
* `BarbieData\goDx9.bat` exports every scene and the intro, `BarbieData\buildSceneDx9.bat beer\beer1` a single folder, and each folder's `goDx9.bat` works on its own too
* The exporter writes a log next to each scene (`<scene>.fbx.out`); the scripts stop with an error when a scene file is not produced
* The PSP image converter of the original is not needed for DX9
* Compared with the committed data, a fresh export differs in: rotation keys where the old FBX SDK computed slightly inaccurate quaternions, the normals of the three meshes whose FBX files have none (`GlassWindow`, and `polySurface1` and `polySurface2` of `mix2`), and light and material fields the old exporter left uninitialised


#### Opening the scenes in Blender
The scenes are FBX 6.1, which Blender does not import. `Tools\ConvertFbx` rewrites them as binary FBX 7.4 with the FBX SDK, changing nothing else.
* `BarbieData\convertFbx.bat` writes `<scene>.fbx74.fbx` next to every scene
* `BarbieData\checkFbxRoundTrip.ps1` exports every scene with `build\tools\ImportScene.exe` from the original and from the FBX 7.4 file, in a copy of `BarbieData`, and fails if any DX9 file differs: `powershell -ExecutionPolicy Bypass -File BarbieData\checkFbxRoundTrip.ps1`
* The `.props` files stay as they are: Blender does not see the shader, blend and wrap settings they hold
* Only the exporter in `Tools\ImportScene` reads FBX 7.4; the original `ImportScene.exe` of 2006 does not


Check the original prod at: [theblacklotus/suicide-barbie](https://github.com/theblacklotus/suicide-barbie)

####  License

The source code found in this repository is licensed under the [MIT license](LICENSE) (*except where other licenses apply*).
The source assets (*textures, meshes, etc, found under [BarbieData](BarbieData)*) are Copyright © 2020 The Black Lotus and licensed under a [CC BY-SA 4.0 license](https://creativecommons.org/licenses/by-sa/4.0/).
