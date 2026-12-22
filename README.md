**English** | [Українська](README.uk.md)

# RSR

Console-style mixing for Studio One.

![RSR Hub: six channel strips and two bus compressors in one console window](docs/images/rsr-hub.png)

**Install:** download `RSR-Setup-0.1.2.exe` from the [Releases](../../releases) page and run it (Windows 10/11 x64).
The setup is not signed, so Windows SmartScreen may show a warning.

## Components
- RSR Hub (`hub/`): the console window; controls all open RSR plug-ins, Mackie Control transport, MIDI controller
- RSR Strip (`plugins/OwnStrip/`): channel strip, VST3
- RSR Bus (`plugins/OwnBus/`): bus compressor, VST3

| RSR Strip | RSR Bus |
|---|---|
| ![RSR Strip: compressor, gate, filters, four-band EQ and meters](docs/images/rsr-strip.png) | ![RSR Bus: gain reduction meter, compressor knobs and TUBE stage](docs/images/rsr-bus.png) |

Shared code is in `shared/`, the audio processing in `dsp/`.

Internal names (CMake targets, folders, the `our360` namespace, the settings folder) keep the old project name on purpose:
saved Studio One projects and hub settings depend on some of them.

## Studio One connection (loopMIDI)
The hub's transport buttons, time display and the BANK, ORDER and LINK buttons use Mackie Control over virtual MIDI ports.
Windows needs a tool for these: [loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html) by Tobias Erichsen.
Track names, colours, faders and pan come from the RSR plug-ins themselves and work without it.

1. Install loopMIDI and create these ports, with exactly these names (the hub finds them by name; they keep the old project name):

   | Studio One device | Receive From | Send To |
   |---|---|---|
   | Mackie Control | `Our360 to S1` | `Our360 from S1` |
   | Control Extender 1 (optional) | `Our360 X1 to S1` | `Our360 X1 from S1` |
   | Control Extender 2 (optional) | `Our360 X2 to S1` | `Our360 X2 from S1` |
   | Control Extender 3 (optional) | `Our360 X3 to S1` | `Our360 X3 from S1` |

   The first row is enough for transport and time. Each extender adds 8 more Mackie channels.
2. In Studio One, open Options > External Devices > Add, choose Mackie > Control (and Control Extender for each extra pair)
   and set the ports as in the table.
3. Start RSR Hub and check its port boxes: MCU IN = `Our360 from S1`, MCU OUT = `Our360 to S1`, not an `X1` port.
   The hub remembers the choice. Extender ports have no boxes: the hub opens them by name.

loopMIDI must be running before Studio One and the hub; turn on its autostart option.
The hub reads the port list when it starts, so restart it after adding ports.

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

## Credits
Vibe-coded by [edinichka](https://github.com/edinichka) together with Claude (Anthropic), the co-author of the code.

## License
[AGPL-3.0](LICENSE). Copyright (C) 2026 edinichka.
RSR uses the [JUCE](https://juce.com) framework under the AGPLv3.
