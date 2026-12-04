# REAPER Import and Export Plugin for OpenTimelineIO Timelines

A native C++ plugin to handle the importing of OpenTimelineIO `.otio` files as Reaper projects, and the exporting of Reaper projects as `.otio` files.

Import and export work on a shared project model provided by the C++ library [ReaConvert](https://github.com/atmosfar/ReaConvert), with the timeline side handled by [OpenTimelineIO](https://github.com/AcademySoftwareFoundation/OpenTimelineIO).

The OpenTimelineIO exchange model is deliberately neutral: it carries edits, markers and clip linkage, not Reaper mixing state. Envelope automation, FX chains and routing therefore live on the Reaper side and are not represented in `.otio` files.

## Usage

Import a timeline through the regular Reaper media insertion path: `File` / `Open project`, `Insert` / `Media file`, or drag and drop onto the arrange view.

Export runs as an action, `OTIO Export: Export current project`. Add it to a menu entry or a keyboard shortcut in the Actions list.

A standalone command line tool is also built alongside the plugin, for converting `.otio` files without launching Reaper:
```
otio_convert <input.otio> [output.rpp]
```

## Supported features

### Import (.otio to Reaper)

Project:
- Timecode frame rate (from the timeline)
- Sample rate, tempo and time signature (Reaper defaults)

Markers:
- Name
- Position
- Duration (region)
- Colour

Take markers:
- Name
- Position (relative to media start)
- Colour

Track:
- Name
- Mute
- Kind (video / audio), with matching Reaper track setup

Clip:
- Name
- File path
- Position and length
- Source offset
- Mute state

Clip groups:
- Group membership (from Resolve and Premiere Pro link metadata)

### Export (Reaper to .otio)

Project:
- Project name
- Timecode frame rate

Markers:
- Name
- Position
- Duration (region)
- Colour

Take markers:
- Name
- Position (relative to item start)
- Colour

Track:
- Name
- Kind (video / audio)

Clip:
- File path (made relative to the .otio file when possible)
- Position and length
- Source offset
- Mute state

Clip groups:
- Group membership (written as Resolve `Link Group ID` and Premiere Pro `LinkID` metadata)

## Installation

Copy the built library to the Reaper UserPlugins folder:

### Mac:
- `reaper_otio_convert-arm64.dylib` or `reaper_otio_convert-x86_64.dylib` to `~/Library/Application Support/REAPER/UserPlugins`

### Windows:
- `reaper_otio_convert-x64.dll` to `%APPDATA%\REAPER\UserPlugins`

### Linux:
- `reaper_otio_convert-x86_64.so` to `~/.config/REAPER/UserPlugins`

## Building

Fetch the submodules first. Both build targets depend on them.
```
git submodule update --init --recursive
```

The compiled library binary is automatically copied to the plugin path defined in `CMakeLists.txt`.

### Mac:
```
cmake -B build .
cmake --build build
```

### Windows:

You will need Visual Studio 2022 or similar installed for MSVC compilation, as MINGW64 is not supported by the Reaper SDK.
```
cmake -G "Visual Studio 17 2022" -A x64 -B build .
cmake --build build --config Release
```

### Linux:
```
cmake -B build .
cmake --build build
```

## Acknowledgements

The C++ library [OpenTimelineIO](https://github.com/AcademySoftwareFoundation/OpenTimelineIO), maintained by the Academy Software Foundation, provides the timeline model and serialization.

The Reaper side of the conversion, the project model and the SDK function loading are provided by [ReaConvert](https://github.com/atmosfar/ReaConvert), which uses [WDL](https://github.com/justinfrankel/WDL) and the [REAPER SDK](https://github.com/justinfrankel/reaper-sdk).

## License

Copyright (C) 2026 atmosfar

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

See the [LICENSE](LICENSE) file for details.
