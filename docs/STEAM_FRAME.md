# AaAaAA!!! For The Awesome VR

I used the Windows build of AaaaaAAaaaAAAaaAAAAaAAAAA!!! for the Awesome from Steam. App 15560, depot 15561, manifest 2239312210911051693. It's Unity 4.5.5p5 with a 32-bit Mono player and LibOVR 0.4.4.

## How it works

The original `-vr` switch takes the game through LoaderScene_oculus. It has its own menu, gameplay and replay scenes. I kept those and the managed assemblies intact. OVRCameraRig sets up two Unity cameras, reads an eye pose for each and attaches the game's render textures. The engine owns the simulation and both render passes.

I replaced OculusPlugin.dll in a separate copy. The bridge implements the subset of the old interface used by this game. It asks SteamVR for one predicted head pose per game frame and combines that with the two eye transforms in metres. The game converts handedness in OVRExtensions.ToPose. Recentring resets the origin and yaw on the next valid frame. Unity uses centred projections, so I render a square covering both frusta and submit a different crop per eye. The initial texture size is 1440 square per eye. Render event 1 submits both Direct3D 11 textures and event 3 shuts down OpenVR.

## Build

Use a Linux shell with Clang, LLD, curl and sha256sum. I used the Frame's ARM64 toolchain to cross-compile the Windows plugin. The build fetches the [Valve OpenVR header and Win32 loader](https://github.com/ValveSoftware/openvr/tree/ae46a8dd0172580648c8922658a100439115d3eb) and checks both hashes.

```sh
./build.sh /tmp/awesome/out
clang -Wall -Werror test_pose.c -lm -o /tmp/awesome/test_pose
/tmp/awesome/test_pose
./stage.sh "$DEPOT" /tmp/awesome/out "$HOME/Games/AwesomeVR"
```

Use Steam's `download_depot 15560 15561` with an account that owns the game. Set DEPOT to the directory containing Awesome.exe. Staging requires a new destination so the Steam install stays untouched. Add the staged Awesome.exe as a VR shortcut with its folder as the working directory. Select Proton Experimental (ARM64). Launch options:

```
-vr -force-d3d11 -force-gfx-direct -screen-fullscreen 0 -screen-width 1280 -screen-height 720 -adapter 0 -logFile awesome-unity.log
```

The bridge writes awesome-vr.log in the working directory. To sample the eye textures, create an empty capture.once there before launch. The bridge consumes the file and writes left.ppm and right.ppm on the render thread. The captures sample the exact bounds sent to SteamVR after 900 frame pairs.

## Checks on 2026-12-12

The x86 plugin linked on ARM64 with Clang 21. The pose test checked 361 yaw angles from −180° through 180°, including the eye separation and recenter transform.

I installed a separate Steam shortcut called AaAaAA!!! For The Awesome VR and ran it through Proton Experimental (ARM64). The original Steam game files and the test copy have the same Assembly-CSharp.dll hash. Unity's graphics callbacks use cdecl in this build. Using stdcall corrupted the library name during the first managed call and crashed the first render event.

The first menu captures had inverted lettering in both eyes. I reversed the vertical texture bounds at submission. Both captures at frame 901 now show JUMP above the logo and SETUP below it. They sample the source textures with the submitted bounds, before lens distortion. In the final run, 1,050 consecutive pairs reached SteamVR without a submit error. All 1,051 head pose samples were valid. SteamVR recorded 1,209 presents, 0 dropped and 31 reprojected at a target of 72 Hz during startup and the menu.

The player takes about 40 seconds to reach VR here. Unity logged a Steam overlay callback exception and a Direct3D library warning early in startup. SteamVR logged a present wait failure at the transition into VR and another after exit. The input singleton warnings stopped when the menu loaded. The run ended at the menu, so the figures say nothing about a dive.

The game reads InControl's right stick for the cursor, Action1 for a click, Start to play a selected level and the left bumper to recenter. That's the mapping in the assembly. The bridge relies on Steam's gamepad routing.
