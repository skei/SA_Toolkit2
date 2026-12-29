# SA_Toolkit2

A header-only C++ toolkit for audio plugins, on Linux. Everything is based on [CLAP](https://github.com/free-audio/clap), with a window drawn by the graphics card (X11, OpenGL and NanoVG).

This is a small version, and a new start. The first one grew big and messy, so this has only what Smie, a modular plugin maker, needs to compile, plus one example. More will be built up from here, piece by piece.

- https://discord.gg/KMNea8P6Pe
- https://www.youtube.com/@torhelgeskei

## Compile

Needs gcc 9 or newer, and the files for developers from X11, xcb and OpenGL. On Debian, Ubuntu and Mint:

    sudo apt install g++ libx11-dev libx11-xcb-dev libxcb1-dev libxcb-util-dev libxcb-image0-dev libxcb-cursor-dev libxcb-keysyms1-dev libxcb-xkb-dev libxkbcommon-dev libgl-dev

Then, for the example, `plugins/test/gain.cpp`:

    bash build/compile

That makes `bin/gain.clap`. Copy it to `~/.clap`, and it is there in the host. `bash build/compile -h` shows the options, like `-d` for a debug version.

There is no library to build or install. A plugin is one .cpp file that includes what it needs, and says where `src` is:

    g++ -std=gnu++17 -shared -fPIC -DSAT_PLUGIN_CLAP -DSAT_GUI_X11 -DSAT_LIBRARY -I/path/to/SA_Toolkit2/src ...

Many functions aren't `inline`, so only one .cpp file in each plugin can include the toolkit.

To compile Smie, put this folder beside it, with the name `SA_Toolkit2`, or say where it is with `SA_TOOLKIT=/path/to/SA_Toolkit2`.

## What is here

| | |
|---|---|
| `src/sat.h` | includes the base. start here |
| `src/base/` | settings (`sat_config.h`), printing, log, timers, and simple types and functions |
| `src/gui/` | window, painter, and the widgets that the windows and the default editor use |
| `src/plugin/` | the plugin, its parameters and ports, processors, editor, and the CLAP part |
| `src/extern/` | code from others, see `licenses.txt` |
| `data/` | two fonts and a logo, as .h files |
| `plugins/test/gain.cpp` | a small plugin to start from |

## What isn't here

The code still has places for more than this: Windows, Wayland, VST2, VST3, LV2, LADSPA, DSSI, standalone programs, and some debug tools. The files for them aren't here, so if you turn one of them on, the compiler says "No such file".

The processor for synths, `sat_voice_processor.h`, isn't brought over yet either. It gives each voice its own queue of events, so notes, and modulation for a single note, reach only the voices they are meant for. It also tells the host when a note has ended (`CLAP_EVENT_NOTE_END`), and can run the voices in a thread pool, the host's or its own. Until it is here, an instrument has to do these things itself, in `noteOnEvent`, `paramModEvent` and the others in `SAT_Processor`.

An instrument calls `registerDefaultSynthExtensions()`, which adds note ports to what `registerDefaultExtensions()` has.

## Known problems

- The keyboard: only simple characters, and a widget isn't told which character was typed. Keys with AltGr don't work

## License

MIT, see `license.txt`. What others have made has its own licenses, all in `licenses.txt` and beside the fonts.
