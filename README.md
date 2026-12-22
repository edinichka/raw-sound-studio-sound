# RSR

Console-style mixing for Studio One.

## Components
- RSR Hub (`hub/`): the console window; controls all open RSR plug-ins, Mackie Control transport, MIDI controller
- RSR Strip (`plugins/OwnStrip/`): channel strip, VST3
- RSR Bus (`plugins/OwnBus/`): bus compressor, VST3

Shared code is in `shared/`, the audio processing in `dsp/`.

Internal names (CMake targets, folders, the `our360` namespace, the settings folder) keep the old project name on purpose:
saved Studio One projects and hub settings depend on some of them.

## Build
Windows 10/11 x64, MSVC Build Tools 18 (toolset 14.51) with CMake and Ninja. JUCE is a submodule.

```
git clone --recursive https://github.com/edinichka/raw-sound-studio-sound.git
cd raw-sound-studio-sound
build_all.bat
```

Close Studio One and the hub before building. To build one product:

```
plugins\OwnStrip\build_ownstrip.bat
plugins\OwnBus\build_ownbus.bat
hub\build_hub.bat
```

## Installer
Needs [Inno Setup 6](https://jrsoftware.org/isdl.php). After `build_all.bat`:

```
build_installer.bat
```

Result: `installer\Output\RSR-Setup-<version>.exe`. The version is set in `CMakeLists.txt` (`project(... VERSION ...)`).

Setup asks for two folders: the hub (default `C:\Program Files\RSR`) and the plug-ins (default
`C:\Program Files\Common Files\VST3\RSR`). Silent install: `/SILENT /DIR="..." /VSTDIR="..."`.
