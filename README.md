# AaAaAA!!! For The Awesome VR

I hooked the game's original Oculus scenes up to SteamVR. You can point at the menu with your right hand, pick a level and steer through a dive with the left stick. The two eyes use separate projections, and head turns stay level as you pitch into freefall.

[Download the compiled patch kit](https://github.com/astromaddie/AaAaAA-For-The-Awesome-VR/releases/latest) · [Steam game](https://store.steampowered.com/app/15560/) · [Build and performance notes](https://github.com/astromaddie/AaAaAA-For-The-Awesome-VR/blob/main/docs/STEAM_FRAME.md)

## What You Need

- A Steam Frame and the Windows version of the game on your Steam account.
- A Windows PC with .NET Framework 4.8, or Linux with Mono. The game runs on the Frame through Proton Experimental (ARM64).
- Space for a second copy of the game. The ZIP contains my mod and the patching tools. You supply the game files.

## Make the VR Copy

1. Download the **AwesomeVR-Frame** ZIP under Assets and extract it to a writable folder outside the game.
2. In Steam, browse the game's local files. Find the folder containing `Awesome.exe`.
3. On Windows, double-click `InstallVR.exe`, drop that folder into the console and press Enter. On Linux, run the command below from the extracted kit.

```sh
mono InstallVR.exe "/path/to/the/game"
```

The installer checks the original assemblies and creates `AwesomeVR` beside itself. It leaves your Steam files alone and refuses to replace an existing folder. To choose another output location, pass a new folder path as the second argument.

If the version check fails, open `steam://open/console` and run `download_depot 15560 15561` in Steam. Use the folder Steam prints when the download finishes.

## Add It to Steam Frame

1. Copy the whole `AwesomeVR` folder to the Frame. I put mine in `~/Games/AwesomeVR`.
2. On the Frame, add `Awesome.exe` from that copy as a non-Steam game. Set **Start In** to the folder containing the executable.
3. Enable **Include in VR Library** and force **Proton Experimental (ARM64)** under Compatibility.
4. Paste this entire line into **Launch Options**. It's also in `LaunchOptions.txt`.

```text
SteamAppId=15560 WINEDLLOVERRIDES=winepulse.drv=d %command% -vr -force-d3d11 -force-gfx-direct -screen-fullscreen 0 -screen-width 1280 -screen-height 720 -adapter 0 -logFile awesome-unity.log
```

Start the shortcut from the VR library. The audio override avoids a long startup delay on the Frame. Keep `steam_appid.txt` out of the VR copy so the shortcut stays marked as running while Unity loads. If you're updating an older copy, rename that file there and update the launch options. Leave the original installation alone.

## Frame Controls

| Control | Game action |
| --- | --- |
| Right controller and trigger | Point at menu buttons and select |
| Right stick and A | Move the cursor and select |
| Left stick | Navigate level cubes and steer in a dive |
| Right bumper | Play the selected cube |
| Right Menu | Play the selected cube or pause and resume a dive |
| Tap left View | Go back on release or toggle pause in a dive |
| Hold left View for 1 second | Recentre with a buzz in both hands |
| B in menus | Go back or choose Select Another on the results screen |
| B in a dive | Deploy the parachute |
| Left bumper | Unassigned |
| X and Y | Espresso and graffiti |
| Left and right triggers in a dive | Thumbs up and flip off |

## Performance

I use 1728 × 1728 per eye and a 90 Hz display setting. In a short tutorial freefall sample the game submitted 300 pairs in 3.33 seconds. Seven of 150 presents were reprojected around impact. Other levels can run differently.

## Build from Source

I build on Linux with Python 3.10 or newer, Clang, LLVM, LLD, curl, diffutils, Mono (`mcs` and `mono`) and the clean Windows depot. The build downloads hash-checked dependencies, stages a reference copy and compares every output file with a run of the compiled installer. Allow space for two temporary copies. Use a new ZIP name.

```sh
python3 -B release.py "/path/to/depot_15561" "AwesomeVR-Frame.zip"
```

This is an unofficial mod. See [third-party notices](https://github.com/astromaddie/AaAaAA-For-The-Awesome-VR/blob/main/THIRD_PARTY.md) for OpenVR and Mono.Cecil.
