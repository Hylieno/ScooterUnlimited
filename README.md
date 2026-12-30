# ScooterUnlimited

> [!IMPORTANT]
> **Experimental branch for offline compatibility tests.** The 0.4.0 plugin remains single-player only. This branch changes the test suite and build instructions. It leaves the plugin source and distributed ASI unchanged.

## FasterMP compatibility check

Run `.\build.ps1` from this checkout using the [build instructions](#build-from-source) below. The LLVM-MinGW distribution must include `ld.lld.exe` beside `clang.exe`. No game installation, multiplayer client, server or save file is required.

The test host runs the compiled ASI against synthetic story data. It uses two temporary, data-only DLLs in a fresh build directory to represent the [module names documented by FasterMP](https://docs.sixm.cc/players/getting-started). Neither file contains FasterMP code. The script removes both files after the test. Do not install anything from the test directory into the game.

| Test condition | Observed behavior on Windows x64 |
| --- | --- |
| Both files on disk, neither loaded | Normal offline control passes. |
| A module is present before plugin initialization | VISE receives `VISE_ERR_NOT_SUPPORTED`. No callbacks are registered. |
| A module appears after initialization but before F10 | F10 leaves the plugin inactive. |
| A module appears during an active session | The next scheduled check stops the session. The synthetic data remains unchanged. |
| The simulated modules unload | Automatic refills stay off until explicitly requested. |

Each presence test runs with the client marker alone, the host marker alone and both together. A passing result confirms that the plugin stays inactive when it detects FasterMP. It does not determine who manages service credits on a live server, or whether a server permits client-side plugins.

## Offline plugin

ScooterUnlimited is a VISE plugin that automatically refills Scooter Bros service credits in **GTA VI offline story mode**. Press **F10** on a vehicle's service page to start or stop refills. The plugin starts disabled each time you launch the game.

**[Download ScooterUnlimited.asi](https://github.com/Hylieno/ScooterUnlimited/raw/HEAD/dist/ScooterUnlimited.asi)** · [Build from source](#build-from-source) · [Troubleshooting](#troubleshooting)

## Compatibility

Version **0.4.0** targets Windows x64, game build **1.0.2.1** and [VISE 1.2.1](https://github.com/letilav0/VISE). You need an active Scooter Bros service plan. The plugin resets the number of credits used and leaves your plan and its daily limit unchanged.

> [!WARNING]
> Use only in offline story mode. Back up your saves before installing. The game can save changes made during play. Turning off refills does not undo earlier refills.

## Installation

1. Close the game and make sure VISE is installed.
2. If you used a previous build, move `ScooterProbe.asi` out of the `plugins` folder. Keep only one copy of the plugin installed.
3. Copy [ScooterUnlimited.asi](dist/ScooterUnlimited.asi) into the `plugins` folder next to your VISE installation. For Vodka Continued, the usual folder is `%LOCALAPPDATA%\vodka-continued\plugins`.
4. Launch the game in offline story mode. Look for `[ScooterUnlimited]` in `vise.log` to confirm that the plugin loaded.

## Using the plugin

Open **Scooter Bros** on the in-game phone, select a vehicle and open its service page. Press **F10** once without any modifiers. After the first refill, close and reopen Scooter Bros to refresh the balance. Press **F10** again to stop automatic refills.

The in-game messages are in French. Here are the main ones.

| Message | Meaning |
| --- | --- |
| `Actif` | Automatic refills are on. |
| `Recharge confirmee` | The first refill succeeded. Reopen the app to see the balance. |
| `Recharge automatique desactivee` | Automatic refills are off. |
| `Ouvre Scooter Bros` | Open the vehicle's service page and try again. |

## Troubleshooting

**F10 opens Vodka Continued settings.** In Vodka Continued 1.1.3, close the game and launcher. Open `%LOCALAPPDATA%\vodka-continued\data\7952987A\settings.ini`. Under `[picture]`, change the existing `menu_key = default` line to `menu_key = f3`. Save the file and restart. F3 now opens settings and F10 remains available to ScooterUnlimited. Restore `default` to undo the change.

**The balance stays the same.** Check that your service plan is active and reopen the app. Look for `[ScooterUnlimited]` in `vise.log`. The plugin can stop if it cannot verify the current game state. A saved game may restore an earlier balance.

**Uninstalling.** Close the game and move `ScooterUnlimited.asi` out of the `plugins` folder.

## Build from source

Use Windows x64, PowerShell and [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases) with the x64 UCRT toolchain. The VISE header is included. From the repository root, run the following command with LLVM-MinGW's `bin` directory on your PATH.

```powershell
.\build.ps1
```

Alternatively, specify the compiler path directly.

```powershell
.\build.ps1 -Clang 'C:\llvm-mingw\bin\clang.exe'
```

The script builds `build\ScooterUnlimited.asi`, runs tests on a simulated VISE host and prints the SHA-256 digest. The tests check the plugin name, log prefix, F10 toggle, repeated refills, invalid states and shutdown. They do not launch the game.

The included [Windows x64 binary](dist/ScooterUnlimited.asi) was built with LLVM-MinGW 20261215. Its SHA-256 digest is `318d8cdb5722ff4ddeaaa17b89ed16190b950f8e7e55ba6428427445fd9dae49`.

## Credits

- [VISE](https://github.com/letilav0/VISE) by letilav0 provides the plugin SDK. See [LICENSE-VISE.txt](LICENSE-VISE.txt).
- [Kerosene](https://github.com/ACDevkit/Kerosene) by ACDevkit and contributors provided the Scooter Bros layout reference. See [LICENSE-Kerosene.txt](LICENSE-Kerosene.txt).
- [Florinida](https://github.com/ItsMK1/florinida-research-library), [edde746](https://github.com/edde746/gta-vi-decompiled-scripts) and [Kieron-Austin](https://github.com/Kieron-Austin/GTA6-Decompiled-Scripts) provided additional research references.

This independent project includes no game files or saves and is unaffiliated with Rockstar Games or Take-Two Interactive.
