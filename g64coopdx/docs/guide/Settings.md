# Settings

_Back to the [guide](README.md)_

`SETTINGS` on the first page has your choices. The game keeps them for next time.

Most of them are also in a game: your pause menu's `Settings`. The glove, the ball and the pause menu's style are in its `Appearance`. See _[Controls](Controls.md#settings-in-the-pause-menu)_.

## PLAYER

| Bar | What it does |
| --- | --- |
| `NAME` | Your name, up to 16 letters. Left empty, you're `PLAYER` and your number in the game, such as `PLAYER 2` |
| `GLOVE MODEL` | `GLOVER`, `CROSS-STITCH`, `WEEVIL`, `FISH`, `BUTTERFLY` |
| `BALL MODEL` | `BALL`, `WEEVIL`, `FISH`, `BUTTERFLY` |
| `COLORS` | `AUTOMATIC`, `CLASSIC`, `CROSS-STITCH`, a few plain colors, or `CUSTOM` |
| `GLOVE COLOR`, `BALL COLOR` | With `CUSTOM`: a color each |
| `PAUSE MENU` | How your pause menu looks: `GLOVER`, `8-BIT`, `16-BIT`, `POLYGON`, `MODERN`, `FUTURE`, `DELUXE`. See _[Controls](Controls.md#pause-menu-styles)_ |

A glove and a ball at the right of the screen show your choice

In an online game, a player who typed no name is "Player" and their number, such as "Player 2"

### Models

- A model only changes the picture. The game itself still has Glover and his ball
- The glove's model walks when you walk and stands when you stand
- The frog spell still makes you the game's frog
- Every player sees everyone's models. Each program draws them from its own ROM
- They also show in solo

### Colors

- `AUTOMATIC` is the color of your player number
- `CLASSIC` is the game's own
- `CROSS-STITCH` makes your glove Cross-Stitch, the evil glove, in his own colors
- A color tints the glove's and the ball's own. White keeps them as they are

With `AUTOMATIC`:

| Player | Color |
| --- | --- |
| 1 (the host) | The game's own |
| 2 | Blue |
| 3 | Green |
| 4 | Yellow |
| 5 | Red |
| 6 | Purple |
| 7 | Orange |
| 8 | Cyan |
| 9 and 10 | Blue |
| 11 to 16 | The colors of players 3 to 8 |

## CAMERA

| Bar | What it does |
| --- | --- |
| `SENSITIVITY` | How far the camera turns for the same mouse move: 1 to 40. It starts at 10 |
| `FREE CAMERA` | `YES` (the default): the mouse turns your own camera online. `NO`: it turns the game's camera. `LEVEL SELECT`, `CHEATS` and `LOAD PACK` have their own, `SOLO FREE CAMERA` on `SINGLEPLAYER`, `OPTIONS`, `GAME` |
| `INVERT Y` | Swaps the mouse's up and down |
| `VR` | `YES` plays in a headset. See _[VR](VR.md)_ |
| `VR TURN` | `SNAP` or `SMOOTH`: how the right stick turns you in VR |
| `VR SCALE` | `SMALL`, `HUMAN` or `TALL`: how big the world feels in VR |

_[Controls](Controls.md)_ says more about the free camera

## ONLINE

| Bar | What it does |
| --- | --- |
| `INPUT DELAY` | 0 to 8 frames. It starts at 1 frame (50 ms) |
| `NAME TAGS` | `YES` shows each player's name over their glove. `NO` hides them. Only your own picture changes |
| `CHECK FOR UPDATES` | `YES` (the default) looks for a newer release when the game starts. `NO` never asks. See _[Updates](#updates)_ |

### Input delay

Your input plays 1 frame after you press it, and goes out at once. The others then get it before they need it.

- Higher: fewer jumps of the other gloves
- Lower: your own glove answers sooner

Each player chooses their own. It only changes on the start screen.

### Updates

When the game starts, it asks GitHub for the newest release. It sends nothing about you or your game

A newer release shows `UPDATE` at the top of the first page, with its version, such as `v0.19.0`

Nothing happens until you choose it. Then the game:

- downloads the same kind of build you have: Windows or Linux, with or without `-mods`
- checks that the download is the real one (signed by the project)
- puts the new files in its folder and starts again

The bar shows how it goes:

| Value | What it means |
| --- | --- |
| `45%` | It's downloading |
| `INSTALLING` | It's putting the new files in place |
| `RESTARTING` | Done. The game starts again |
| `FAILED` | Something went wrong. Nothing changed. Try again later, or download it yourself |
| `NO ACCESS` | The game can't write to its own folder. Nothing changed. Move the game to a folder you own, or download it yourself |

Your saves, settings and downloaded packs stay as they are: they're in your user folder, not the game's folder

Files you put in the game's folder yourself stay too

Turn it off with `CHECK FOR UPDATES`: `NO`. Turning it back on looks right away

Builds you made yourself never look for updates

## CONTROLS, GRAPHICS and AUDIO

These open the windows of the `Esc` menu: your keys and buttons, the picture, and the volumes

In a game, they're in your pause menu's `Settings`: `Graphics`, `Audio` and `Controls`

- The master volume starts at 20%. Raise it if the game is too quiet
- `Menu music` is `Original` (the default) or `Off`
- `Console picture` in `Graphics` draws the picture as an N64 does: 240 lines, no smoothing of edges, and the N64's dithered colors. Only your own picture changes
- In solo, `Graphics` has `Blend frames`, the same as `OPTIONS`, `BLEND FRAMES`. Online games always blend. See _[Singleplayer](Singleplayer.md#like-the-console)_

---

_[← The menu](The-menu.md)_ · _[Contents](README.md)_ · _[Controls →](Controls.md)_
