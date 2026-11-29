###  Suicide Barbie by The Black Lotus
####      DX9 buildable project for VS 2022

The demo runs from start to end, with the intro, music and effects ported from the PSP release.
Any key skips the intro. Unlike on PSP it plays after loading has finished, not during it.


#### Requirements
* Visual Studio 2022 (v143 toolset) with a Windows 10 or 11 SDK
* D3DX9 comes from the `Microsoft.DXSDK.D3DX` NuGet package; restore packages before the first build
* Build `ScenePlayer_2022.sln` (x86); output goes to `build/<configuration>`, and the demo runs from the `BarbieData` folder


Check the original prod at: [theblacklotus/suicide-barbie](https://github.com/theblacklotus/suicide-barbie)

####  License

The source code found in this repository is licensed under the [MIT license](LICENSE) (*except where other licenses apply*).
The source assets (*textures, meshes, etc, found under [BarbieData](BarbieData)*) are Copyright © 2020 The Black Lotus and licensed under a [CC BY-SA 4.0 license](https://creativecommons.org/licenses/by-sa/4.0/).
