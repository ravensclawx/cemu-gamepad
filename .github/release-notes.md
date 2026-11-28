**Cemu with the real Wii U GamePad as the emulated GamePad.** Its screen, its sound, its buttons and sticks, the touch screen, motion, rumble, the microphone and the camera: over Wi-Fi, no Wii U needed.

1. On the GamePad (with [wup-homebrew](https://github.com/ravensclawx/wup-homebrew) 2.1 or later): get **Cemu** from the Homebrew Menu's App Store (+) and open it.
2. On your computer, on the same network: download wup-cemu below for your system and open it. The two find each other by themselves.
3. Load a game. The GamePad's screen and sound are on the GamePad; play with it as on a Wii U.

| System | File |
|---|---|
| Windows | `wup-cemu-…-Windows-x64.zip` (unzip and run `Cemu.exe`), or the installer |
| macOS | `wup-cemu-…-macOS-arm64.dmg` (Apple silicon) or `x86_64` (Intel): right-click **Cemu** › **Open** the first time (it is not notarized), and allow it to find devices on your local network |
| Linux | `wup-cemu-…-Linux-x64.AppImage` (or `arm`): make it executable and run it |

When the GamePad connects it becomes player 1's GamePad if Input settings has none set up (otherwise add it there: API **WiiUGamePad**). General settings › Audio: **Wii U GamePad** is the Gamepad's sound device and the microphone. Turn the GamePad around in all directions for a few seconds once: its gyroscope calibrates itself. Home on the GamePad goes back to the Homebrew Menu; TV shows the GamePad's screen on the computer while held.

Based on Cemu (MPL-2.0). wup-cemu is not made by the Cemu team; bugs with the GamePad belong here, not with them.
