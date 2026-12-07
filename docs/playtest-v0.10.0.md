# Playtest of v0.10.0

This build adds VR for the Quest 3. v0.10.0 can't play online with v0.9.1. The guide for v0.9.0 (playtest-v0.9.0.md)
describes the rest. The player guide's VR page (g64coopdx/docs/guide/VR.md) describes VR in full.

The download: https://github.com/Eddie-Lack/glovebox-360/releases/tag/v0.10.0

## What you need

- A Windows PC that runs PC VR, and the Quest 3.
- Meta's Quest Link app with Link or Air Link, or SteamVR.
- Your own Glover (USA) ROM, copied in as `glover.z64`.

## Start

1. Unzip `glover-forge-windows-mods.zip` into a new folder and copy your ROM in.
2. Connect the Quest 3 to the PC with Link or Air Link, or start SteamVR.
3. Start the game from a command prompt in that folder with `g64coopdx.exe --vr --log vr.log`. You can also set
   `VR` to `YES` on the settings page.
4. Open `SINGLEPLAYER`, then `LEVEL SELECT`, and pick Atlantis 1.

## Controls

| Touch | N64 |
| --- | --- |
| Left stick | Stick: walks where you look |
| Left grip held | The left stick is the D-pad |
| Right stick left or right | Turn (snap or smooth, `VR TURN`) |
| Right stick up or down | C-up, C-down |
| A, B | A, B |
| X, Y | C-left, C-right |
| Right trigger | Z |
| Left trigger | L |
| Right grip | R |
| Menu | Start. Hold it for 1 second to recenter |

## What to try

1. Start as above. Say whether the game shows in the headset. If not, send `vr.log`.
2. Look around. The view must follow your head smoothly, with no judder or lag.
3. Walk, jump and cartwheel. Say whether it makes you feel sick, and what helps.
4. Try each `VR SCALE`: `SMALL`, `HUMAN` and `TALL`. Say which feels best.
5. Try `VR TURN` set to `SNAP` and to `SMOOTH`.
6. Check every button does what the table says.
7. Look at the sky, the HUD (garibs, lives) and the pause menu. Say what looks wrong.
8. If you can, try Link, Air Link and SteamVR, and say which work.

## Not in this build yet

- VR has only been tested with a simulated headset. It has never run on a real Quest 3.
- Plain solo (`NEW GAME`, `CONTINUE`) stays flat. Use `LEVEL SELECT`.
- The Esc menu and the Cheats window show only on the PC's screen.
- The controllers don't vibrate.
- The sky can drift up or down a little when you look up.

## Report a problem

Send `vr.log` from the game's folder, and say what you did, what happened, and whether you used Link, Air Link or
SteamVR. Put it in an issue at https://github.com/Eddie-Lack/glovebox-360/issues, or send it to the owner.
