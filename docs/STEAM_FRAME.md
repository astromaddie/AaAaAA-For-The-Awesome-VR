# AaAaAA!!! For The Awesome VR

I used the Windows build of AaaaaAAaaaAAAaaAAAAaAAAAA!!! for the Awesome from Steam. App 15560, depot 15561, manifest 2239312210911051693. It's Unity 4.5.5p5 with a 32-bit Mono player and LibOVR 0.4.4.

## How it works

The original `-vr` switch takes the game through LoaderScene_oculus. It has its own menu, gameplay and replay scenes. I kept those scenes and patched the camera code in a separate copy of Assembly-CSharp.dll. The patcher checks the original file hash before writing anything. OVRCameraRig sets up two Unity cameras, reads an eye pose for each and attaches the game's render textures. The engine owns the simulation and both render passes.

I replaced OculusPlugin.dll in a separate copy. The bridge implements the subset of the old interface used by this game. It asks SteamVR for one predicted head pose per game frame and combines that with the two eye transforms in metres. The game converts handedness in OVRExtensions.ToPose. Recentring resets the origin and yaw on the next valid frame. I use the original OVRDisplay.GetProjection method to build an asymmetric projection for each camera from SteamVR’s tangents and the game’s clip planes. The bridge submits all 1728 × 1728 pixels per eye, with the vertical coordinates reversed for Unity 4’s Direct3D textures. I set each eye texture to one sample so it doesn't inherit the desktop MSAA setting. I also patched BloomAndFlares in Assembly-UnityScript-firstpass.dll. It uses smaller temporary textures and one blur iteration, keeping the scene and final composite at full resolution. Render event 1 submits both Direct3D 11 textures and event 3 shuts down OpenVR.

## Build

Use a Linux shell with Clang, LLVM, LLD, Python 3, curl and sha256sum. Staging also needs Mono (mcs and mono) and Mono.Cecil 0.11. Set CECIL to the full path of Mono.Cecil.dll. I used the Frame's ARM64 toolchain to cross-compile the Windows plugin. The build fetches the [Valve OpenVR header and Win32 loader](https://github.com/ValveSoftware/openvr/tree/ae46a8dd0172580648c8922658a100439115d3eb) and checks both hashes.

```sh
./build.sh /tmp/awesome/out
clang -Wall -Werror test_pose.c -lm -o /tmp/awesome/test_pose
/tmp/awesome/test_pose
clang -O2 -I/tmp/awesome/out test_input.c -o /tmp/awesome/test_input
/tmp/awesome/test_input
python3 -B test_bindings.py
./stage.sh "$DEPOT" /tmp/awesome/out "$HOME/Games/AwesomeVR"
```

Use Steam's `download_depot 15560 15561` with an account that owns the game. Set DEPOT to the directory containing Awesome.exe. Staging requires a new destination so the Steam install stays untouched. Add the staged Awesome.exe as a VR shortcut with its folder as the working directory. Select Proton Experimental (ARM64). Launch options:

```
SteamAppId=15560 WINEDLLOVERRIDES=winepulse.drv=d %command% -vr -force-d3d11 -force-gfx-direct -screen-fullscreen 0 -screen-width 1280 -screen-height 720 -adapter 0 -logFile awesome-unity.log
```

For an existing VR copy I rename `steam_appid.txt` to `steam_appid.txt.before-vr-start` beside `Awesome.exe` and set the options above on the VR shortcut. I leave the Steam depot alone. The file made Steam assign the first process to the store game, so the VR shortcut went back to Play while the game was still starting. Passing `SteamAppId=15560` on the command line keeps Steamworks and SteamVR on the store ID. Steam still tracks the shortcut and uses its existing Proton prefix.

The bridge writes awesome-vr.log in the working directory. To sample the eye textures, create an empty capture.once there before launch. The bridge consumes the file and writes left.ppm and right.ppm on the render thread. The captures sample the exact bounds sent to SteamVR after 1200 frame pairs. Diagnostic runs also log cumulative compositor counts every 150 pairs. Compare their deltas with the submission timestamps after the menu loads, excluding the synchronous readback at pair 1201.

## Checks on 2026-12-12

SteamVR identifies this game as steam.app.15560 even when the non-Steam shortcut has a different ID. I set the rate on the Frame with the game closed. This setting applies to other VR launches of that Steam app ID too.

```sh
/opt/steamvr/bin/linuxarm64/vrcmd --set-settings-float steam.app.15560.preferredRefreshRate 90
/opt/steamvr/bin/linuxarm64/vrcmd --settings-float steam.app.15560.preferredRefreshRate
```

I built the x86 plugin on ARM64 with Clang 21. The tests cover both eyes’ frustum boundaries, near and far depth, and 361 yaw angles from −180° through 180°. I compared the managed disassembly against the original. Only ConfigureCamera and ConfigureEyeTexture changed in Assembly-CSharp.dll.

SteamVR recommended 1728 × 1728 and selected 90 Hz. Both eye captures were 1728 square with upright lettering and different views. The original desktop sampling and bloom settings fell to 45 fps in the menu. With single sampling and stock bloom, SteamVR reprojected 20 of 600 presents after capture. With the lighter bloom, it reprojected 13 of 601. These are short samples.

The final run submitted 1,950 stereo pairs without an error. Between pairs 1,350 and 1,950 it submitted 600 pairs in 6.676 seconds (89.9 fps) with no dropped frames. Including startup, the scene change and capture, SteamVR recorded 2,155 presents, 0 dropped and 51 reprojected. The application averaged 9.64 ms CPU and 8.72 ms GPU over that run.

The original launch took about 40 seconds to reach VR. Unity logged a Steam overlay callback exception and a Direct3D library warning early in startup. SteamVR logged a present wait failure at the transition into VR and another after exit. The input singleton warnings stopped when the menu loaded. The run ended at the menu, so the figures say nothing about a dive.

## Frame controllers

I added a SteamVR action set for the Frame. The generic legacy binding gave B, X and Y the same action. Keep awesome_actions.json and awesome_frame.json next to Awesome.exe. SteamVR associates the action manifest with steam.app.15560.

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

I checked the Windows Xbox 360 profile in InControl. B is Action2. The game uses it for the parachute and for Select Another on the results screen. The original VR code reads the left bumper to reset the view. I removed that check from GameInput.GatherPCInput in the VR copy. I kept the right bumper shortcut for playing a cube. The game itself uses Start there.

PatchInput.cs passes InControl's Back and B samples to FrameRead so the virtual pad can't fire a second action. PatchLaser.cs hooks up FrameLaser.InputContext because the pause and results screens share the dive scene. I wait for B to come up after closing pause so it won't open the parachute.

I time View with the Windows clock, which keeps running while the game is paused. If you release it before a second, the game gets Back. At one second I send the game's reset flag and ask SteamVR for an 80 ms pulse at 0.6 amplitude on each hand. Releasing after that does nothing. Losing focus cancels the press. Each control has to return to neutral before it works again. The sticks still have an 18% dead zone per axis.

To check the bindings I look for poll 300 in awesome-vr.log. The eleven stick and button actions give an active mask of 7ff. The binding table also lists the pointer pose and both haptic outputs. The first nonzero sample for each stick or button shows up as "Frame received".

## Frame input check on 2026-12-14

I launched the shortcut with a temporary test build. I set InControl's left bumper to pressed in level select and saw no reset. I then fed button samples into FrameRead after SteamVR returned the action data. I held View for 1.25 seconds. GameInput reported one reset after 1.016 seconds and no Back. The bridge applied the new origin on frame 1405. Both vibration calls returned 0.

I tapped View for 170 ms and got Back on release. B also took me from level select to the main screen. I loaded the landing tutorial with achievement and leaderboard writes disabled. Menu opened GamePauseScreen. B resumed the dive without deploying the parachute.

I put the installer files back and launched the shortcut again. SteamVR reported one binding for each of the 14 actions. The two vibration entries had blank component names. I checked their paths against the Frame profile. Both captures were 1728 square with different views of the menu. The projection offsets matched the previous build. The log reached 1,350 pairs with no failed submissions.

## Tutorial dive on 2026-12-12

I ran the Steam shortcut with the same plugin and graphics settings. I used a temporary Mono test assembly to call MainScreen.DoButtonAction("LevelSelect") and pass the gallery entry for “This is How You Land Without Dying” to GameController.LevelData. I opened GameplayScene_oculus through the loading screen, skipping the tutorial video without changing the unlock flag. I disabled achievement and leaderboard submissions for the test.

I timed the inputs from the first Player.Update. At the end of GameInput.GatherPCInput I held vertical at +1 for 3.5 seconds, then horizontal at +1 from 5 to 6 seconds and −1 from 7 to 8 seconds. Both axes were zero otherwise. I logged the player's position, velocity and alive flag every half second. The player walked off the roof, fell from Y 832 to 742 and hit a building. Horizontal velocity went from −3.8 to +31.5 during the turn.

With capture.once armed, I compared the cumulative counters at submissions 1,500 and 1,800. Both were in freefall before impact. The game submitted 300 stereo pairs in 3.333 seconds. SteamVR recorded 300 presents, one reprojected and none dropped. The sample excludes loading and image capture. The interval from 1,800 to 1,950 includes the collision and ran at 87.9 fps with seven reprojected presents out of 153.

## Menu pointer and dive view

I used the right controller’s SteamVR aim pose in the same seated space as the headset. FrameLaser intersects the ray with OVRGuiObjectMain and converts its local hit to the game’s cursor coordinates. The beam and dot render in both eyes. Moving the right stick gives control back to the cursor. Move the controller about 6° or 8 cm to resume pointing. Losing tracking restores the original cursor.

The DK2 dive camera pitches the parent of the tracking rig. That rolls the view when you turn your head. I moved the animated pitch after the headset heading and rotated both eyes around their midpoint. I set the default to 60° down in freefall. Add `-fallangle 45` to use the old angle with the correction, or `-fallangle 0` to turn off automatic pitch.

I tested the menu with a simulated right hand and trigger in a temporary build on the Frame. The ray hit (640, 556) on Jump and the game opened level select. I then loaded the tutorial and simulated a 30° head turn with zero headset roll in freefall. The original camera reached 26.1° of roll. With the change I measured 0.0° of roll at 59° down. The sky mesh kept its world orientation throughout.

## Steam shortcut check on 2026-12-13

I disabled winepulse.drv for this shortcut with the same launch option I used for Drunken Robot Pornography. The last run before the change logged the first successful pair at 39.097 seconds in awesome-vr.log. The next two runs logged 8.487 and 8.315 seconds on that same clock. From sending Steam the launch request to seeing the first pair I measured 13.67 and 11.40 seconds including Proton startup. I saw active stereo ALSA playback at 48 kHz through the spatializer. The second run submitted 900 pairs without an error.

I launched the shortcut from Steam and sampled its local display status every 100 ms. It went from 11 (ready) through 1 (launching) to 4 (running) in under a second. It stayed at 4 through the first stereo pair and returned to 11 after I closed the game. To repeat this I compare the shortcut's process lifetime in `gameprocess_log.txt` with the new `submit 1` line in the bridge log. I check both eye results are zero and that the shortcut stays active even after the store game appears.
