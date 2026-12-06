# Playtest of v0.9.1

This build adds two things to v0.9.0. v0.9.1 can't play online with v0.9.0, so everyone needs the new zip. The guide
for v0.9.0 (playtest-v0.9.0.md) describes the rest.

The download: https://github.com/Eddie-Lack/glovebox-360/releases/tag/v0.9.1

## What's new

- **BACK** shows above the name of each menu page. A click on it goes back one page, as Esc and a right click do.
- Some game modes now pick their level. When the host chooses one on **PACK**, the **LEVEL** bar moves to Atlantis 1.
  The host can still change it.

These modes start in Atlantis 1: Flood, Clones, Hunter 1 to 6, Horror, Garib Race, Lava Waves, Hot Floor and Shrinking
World. The others keep the level the host set.

## What each player needs

- Windows.
- Your own Glover (USA) ROM. Both players need the same ROM.
- The file `glover-forge-windows-mods.zip` from the release. Everyone in a game needs the same build.
- A gamepad with two sticks, or a keyboard and mouse.

Unzip it into a new folder, copy your ROM in as `glover.z64`, and double-click `g64coopdx.exe`.

## What to try

1. Go through the menu pages with the mouse only. **BACK** must take you back from every page.
2. In **HOST GAME**, choose Flood and then a Hunter pack on **PACK**. **LEVEL** must show Atlantis 1.
3. Change **LEVEL** after choosing a pack, and start. The game must start in the level you set.
4. In **MODS**, press **PLAY** on a Hunter pack. It must start in Atlantis 1.
5. The checks from the v0.9.0 guide still apply.

## Report a problem

Report as in the v0.9.0 guide: what you did, what happened, the mode and level, the desync count and the logs from
`%APPDATA%\g64coopdx\Glover`. Put it in an issue at https://github.com/Eddie-Lack/glovebox-360/issues, or send it to
the owner.
