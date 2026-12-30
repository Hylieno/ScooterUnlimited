# ScooterUnlimited · FasterMP client experiment

**[Download ScooterUnlimited.asi for this branch](https://github.com/Hylieno/ScooterUnlimited/raw/refs/heads/experimental/fastermp-client/dist/ScooterUnlimited.asi)** · [Build from source](#build-from-source) · [Stable single-player build](https://github.com/Hylieno/ScooterUnlimited/tree/main)

Version **0.5.0-fastermp.1** allows manual activation of local Scooter Bros refills with FasterMP loaded. It starts disabled. The plugin uses VISE on the player's PC and requires no server component. It only works if the game still provides the supported local Scooter Bros service and credit counter. It cannot grant a subscription or change a server-managed balance.

> [!WARNING]
> Live multiplayer behavior is unverified. Test only where client mods are allowed. Back up your save first. The game can save changes made during play. Turning off refills does not undo earlier refills.

## Compatibility

This build targets Windows x64, game build **1.0.2.1** and [VISE 1.2.1](https://github.com/letilav0/VISE). You need an active Scooter Bros service plan. The plugin resets the local count of credits used and leaves the plan and its daily limit unchanged.

## Installation

1. Close the game and make sure VISE is installed.
2. If you used a previous build, move `ScooterProbe.asi` out of the `plugins` folder. Keep only one copy of the plugin installed.
3. Copy [ScooterUnlimited.asi](dist/ScooterUnlimited.asi) into the `plugins` folder next to your VISE installation. For Vodka Continued, the usual folder is `%LOCALAPPDATA%\vodka-continued\plugins`.
4. Launch the game and look for `[ScooterUnlimited] 0.5.0-fastermp.1` in `vise.log`. Wait until the session has finished loading before pressing F10.

## Using the plugin

Open **Scooter Bros** on the in-game phone, select a vehicle and open its service page. Press **F10** once without any modifiers. After the first refill, close and reopen Scooter Bros to refresh the balance. Press **F10** again to stop automatic refills.

When either FasterMP DLL is loaded, the activation message includes `FasterMP (local)`. This indicates module presence only. A change in the set of loaded modules stops refills and requires a fresh F10. A server switch can leave both modules loaded, so turn off refills before switching servers and reactivate after loading.

The in-game messages are in French.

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

The script requires `ld.lld.exe` beside Clang. It builds `build\ScooterUnlimited.asi`, runs tests on a simulated VISE host and prints the SHA-256 digest. Only install the ASI.

The compiled plugin is tested with synthetic Scooter Bros data and inert, temporary DLLs named `sixm.dll` and `sixm_host.dll`. Tests cover both load orders, each DLL alone and together, F10, repeated refills, invalid data, module changes and shutdown. They do not run the game, FasterMP or a server.

The included [Windows x64 binary](dist/ScooterUnlimited.asi) was built with LLVM-MinGW 20261215. Its SHA-256 digest is `10b1fcd703f04e92af5aa567809d9862285459f272b07e44cb361f3fcec06e8d`.

## Credits

- [VISE](https://github.com/letilav0/VISE) by letilav0 provides the plugin SDK. See [LICENSE-VISE.txt](LICENSE-VISE.txt).
- [Kerosene](https://github.com/ACDevkit/Kerosene) by ACDevkit and contributors provided the Scooter Bros layout reference. See [LICENSE-Kerosene.txt](LICENSE-Kerosene.txt).
- [Florinida](https://github.com/ItsMK1/florinida-research-library), [edde746](https://github.com/edde746/gta-vi-decompiled-scripts) and [Kieron-Austin](https://github.com/Kieron-Austin/GTA6-Decompiled-Scripts) provided additional research references.

This independent project includes no game files or saves and is unaffiliated with Rockstar Games or Take-Two Interactive.
