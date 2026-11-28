# wup-cemu

**Cemu with the real Wii U GamePad as the emulated GamePad.** No Wii U needed.

The emulated GamePad's screen and sound go to a Wii U GamePad running
[wup-homebrew](https://github.com/ravensclawx/wup-homebrew), over Wi-Fi, and everything on the GamePad comes back to
the game: its buttons and sticks, the touch screen, motion (accelerometer and gyroscope), rumble, the microphone and
the camera. Home goes back to the Homebrew Menu.

- **Download:** [Releases](https://github.com/ravensclawx/wup-cemu/releases): Windows, macOS, Linux.
- **On the GamePad:** get **Cemu** from the Homebrew Menu's App Store (+) and open it. The two find each other on the
  network by themselves, and pair only with each other.
- **Controls:** when the GamePad connects it becomes player 1's GamePad if the input settings have none set up;
  otherwise add it in Input settings (API **WiiUGamePad**: every button maps itself). TV shows the GamePad's screen
  on the computer while held.
- **Sound and microphone:** General settings › Audio › Gamepad and Microphone: **Wii U GamePad** (the default for new
  settings).
- **Motion:** turn the GamePad around in all directions for a few seconds the first time: its gyroscope calibrates
  itself against gravity and Cemu keeps that (Input settings › the GamePad's Settings: *Calibrate again*).
- **Camera:** games that use the GamePad's camera see it.

How it is made: `src/input/api/WiiUGamePad` (the link to the GamePad, its controls, motion and camera decoder),
`src/Cafe/HW/Latte/Core/LatteWiiUGamePad.cpp` (the GamePad's picture, read back from the GPU with Vulkan, OpenGL or
Metal), `src/audio/WiiUGamePad*` (its speakers and microphone), `dependencies/wupstream` (the stream: H.264 for the
GamePad's decoder with x264, from `dependencies/vcpkg_overlay_ports/x264`), `gamepad/` (the GamePad app, and
`gamepad/test`, a Wii U program that shows what the emulated GamePad gets). This is a fork of Cemu, not made by the
Cemu team: bugs with the GamePad belong here.

Not yet: graphic packs that change the GamePad's resolution (set it back to 854x480 to see the picture on the GamePad).

---

# **Cemu - Wii U emulator**

[![Build Process](https://github.com/cemu-project/Cemu/actions/workflows/build.yml/badge.svg)](https://github.com/cemu-project/Cemu/actions/workflows/build.yml)
[![Discord](https://img.shields.io/discord/286429969104764928?label=Cemu&logo=discord&logoColor=FFFFFF)](https://discord.gg/5psYsup)

This is the code repository of Cemu, a Wii U emulator that is able to run most Wii U games and homebrew in a playable state.
It's written in C/C++ and is being actively developed with new features and fixes.

Cemu is currently only available for 64-bit Windows, Linux & macOS devices.

### Links:
 - [Open Source Announcement](https://www.reddit.com/r/cemu/comments/wwa22c/cemu_20_announcement_linux_builds_opensource_and/)
 - [Official Website](https://cemu.info)
 - [Compatibility List/Wiki](https://wiki.cemu.info/wiki/Main_Page)
 - [Official Subreddit](https://reddit.com/r/Cemu)
 - [Official Discord](https://discord.gg/5psYsup)
 - [Setup Guide](https://cemu.cfw.guide)

#### Other relevant repositories:
 - [Cemu-Language](https://github.com/cemu-project/Cemu-Language)
 - [Cemu's Community Graphic Packs](https://github.com/cemu-project/cemu_graphic_packs)

## Download

You can download the latest Cemu releases for Windows, Linux and Mac from the [GitHub Releases](https://github.com/cemu-project/Cemu/releases/). For Linux you can also find Cemu on [Flathub](https://flathub.org/apps/info.cemu.Cemu).

On Windows, Cemu is available both as an installer and in a portable format, where no installation is required besides extracting it in a safe place.

The native macOS build is currently purely experimental and should not be considered stable or ready for issue-free gameplay. There are also known issues with degraded performance due to the use of MoltenVK and Rosetta for ARM Macs. We appreciate your patience while we improve Cemu for macOS.

Pre-2.0 releases can be found on Cemu's [changelog page](https://cemu.info/changelog.html).

## Build Instructions

To compile Cemu yourself on Windows, Linux or macOS, view [BUILD.md](/BUILD.md).

## Issues

Issues with the emulator should be filed using [GitHub Issues](https://github.com/cemu-project/Cemu/issues).  
The old bug tracker can be found at [bugs.cemu.info](https://bugs.cemu.info) and still contains relevant issues and feature suggestions.

## Contributing

If you want to contribute you can take a look at our [contribution guidelines](/CONTRIBUTING.md).

## License
Cemu is licensed under [Mozilla Public License 2.0](/LICENSE.txt). Exempt from this are all files in the dependencies directory for which the licenses of the original code apply as well as some individual files in the src folder, as specified in those file headers respectively.
