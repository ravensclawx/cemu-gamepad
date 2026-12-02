**Cemu with the real Wii U GamePad as the emulated GamePad.** Its screen, sound, buttons and sticks, touch screen, motion, rumble, microphone, camera and NFC, over Wi-Fi. No Wii U needed.

**New:** no longer checks for updates, which are the official Cemu, without the GamePad. New versions are on this page.

It connects when a game starts, and the GamePad goes back to **Stream** when the game ends. If you still have the old Cemu app on the GamePad, delete it.

1. On the GamePad, with [wup-homebrew](https://github.com/ravensclawx/wup-homebrew) 2.8 or later: press **-** for **Stream**.
2. On your computer, on the same network: download Cemu below and open it. If Windows asks about networks, choose **Allow**.
3. Load a game. The GamePad's screen and sound are on the GamePad; play with it as on a Wii U.

| System | File |
|---|---|
| Windows | `Cemu-2.6-GamePad-Windows-x64.zip` (unzip and run `Cemu.exe`), or the installer |
| Linux | `Cemu-2.6-GamePad-Linux-x64.AppImage`: make it executable and run it |

When the GamePad connects it becomes player 1's GamePad if Input settings has none set up (otherwise add it there: API **WiiUGamePad**). General settings › Audio: **Wii U GamePad** is the Gamepad's sound device and the microphone. Turn the GamePad around in all directions for a few seconds once: its gyroscope calibrates itself. Home on the GamePad goes back to the Homebrew Menu; TV shows the GamePad's screen on the computer while held.

Based on Cemu (MPL-2.0). cemu-gamepad is not made by the Cemu team; bugs with the GamePad belong here, not with them.
