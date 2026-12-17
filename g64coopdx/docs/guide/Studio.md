# Studio

_Back to the [guide](README.md)_

`STUDIO` on `SINGLEPLAYER` plays the game with the studio's tools

- It records every frame you play as a timeline
- Pause, then go back and forth frame by frame, like a video
- Play on from any frame
- Save the frame on show as a state file, and load it later
- Save your inputs as a route, and load it later
- Mark points, and a search looks for a faster way to them

## How it starts

`STUDIO` starts the game as the console does at power-on: the logos, the fly-through, then the title menu

- The save starts empty. Your files aren't read or written
- No cheats, no Easy ball and the game's own camera, as on the console
- `Esc`, `Studio`, `Start a level` takes you to any level. The timeline starts again there
- `Esc`, `Game`, `Leave` goes back to `SINGLEPLAYER`

Solo, `PRACTICE`, `ARCHIPELAGO` and online games have none of these tools

## Controls

| Button | Keys | What it does |
| --- | --- | --- |
| All four C buttons together | `I` `J` `K` `L` | Pause, or play on from the frame on show |
| Paused: D-pad left or right | `F` or `H` | A frame back or on. Hold to repeat |
| Paused: L or R | `Q` or `E` | A second back or on |
| Paused: A | `C` | Play on from here with your input. The frames after this one are dropped |
| Paused: B | `X` | Play the recording from here. It pauses at its end |

While paused, the studio's bar is at the bottom of the window. Drag the timeline with the mouse, or use its buttons

## The Esc menu's Studio

| Choice | What it does |
| --- | --- |
| `Pause` | Pauses, or plays on |
| `Points and search` | Mark a start and points to reach, then `Search` |
| `Input display` | The stick and the buttons of this frame and the next |
| `Start a level` | Starts a level at once |
| `Save and load states` | State files and routes |

The windows show while the `Esc` menu is open or the timeline is paused. Your choice of windows is kept

### Don't share state files!

A state file holds the game's memory. Keep it to yourself

A state file loads only in the same version of the program

A route holds only your inputs. You can share it

## Where the files are

- State files: `studio/states` in your own folder (see _[Getting started](Getting-started.md)_)
- Routes: `studio/routes`
- Searches: `studio/search-0001` and so on
