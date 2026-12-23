# Scripts

A level pack may hold a script: a file `script.lua` of Lua source text
([discovery/level-pack.md](discovery/level-pack.md)). This page is for someone who writes one. The scripting is a
first version: a script can read the players, move, hurt and heal a glove, show text, draw random numbers, keep
values from level to level, and work with the level's puzzles. More comes later.

[script-reference.md](script-reference.md) lists every call, event and limit. tools/scriptref.py makes it from the
game's code. [Your first mod](guide/Your-first-mod.md) goes from a template to a shared mod.

## How a script runs

- Every game of the session runs the script: one game for each level that has players in it (an instance, in
  [playing-online.md](playing-online.md#how-it-works)). Each game has its own
  copy of the script's variables. A script in one level doesn't see another level's. What must last from level to
  level goes into the session's values (below).
- That includes the hub and every other level, not only the pack's own. A script for one level checks the level
  first:

      function on_frame()
        if game.level() ~= 10 then
          return
        end
        -- ...
      end

- A pack may be a script alone, with no level of its own: its `pack.txt` names no level, and it has no `level.lev`
  ([discovery/level-pack.md](discovery/level-pack.md)). Its script plays in the game's own levels.
- The script's text runs once when a game starts, before its first frame.
- If the script has a function `on_frame`, the game calls it once a frame, before the game's own step. The game
  runs 20 frames a second.
- If the script has a function `on_join`, the game calls it with a player's number when that player has come into
  this level, before that frame's `on_frame`. The first player of a level comes in at its first frame. The others
  who start it come in a little later, when the level's opening is over. `on_leave` is the same for a player who
  is gone. The last player of a level gets no `on_leave`: the level ends with them.
- If the script has a function `on_garib`, the game calls it with a player's number when that player has taken a
  garib. `on_death` is the same for a player whose glove has died, `on_checkpoint` for a player who has reached a
  new checkpoint, and `on_pickup` for a player who has taken a pick-up. The script hears of them at the start of the
  next frame, after `on_join` and before `on_frame`, in the order they happened. Of more than 64 such events in one
  frame, the script hears of the first 64.
- `on_start()` runs once, at the level's first frame, before `on_join`. The level's objects are there by then.
- `on_exit(p)`: player `p` went through an exit and has left this level. It comes in the frame after, after that
  frame's `on_leave` for the player. A level that ends for its last player ends before the script hears of it.
- `on_action(p, name)`: player `p`'s glove started an action. The names are `"jump"`, `"double_jump"`, `"throw"`,
  `"slap"`, `"air_slap"`, `"bounce"`, `"slam"`, `"lob"`, `"catch"`, `"cartwheel"`, `"climb"`, `"spell"` and
  `"frog_jump"`. The script hears of no other action.
- `on_enemy_death(k, p)`: enemy `k` (as `game.enemy` numbers them) has died. `p` is the player whose glove or ball
  hit it, or `nil` when the game knows of no player's hit, as for a fall.
- `on_exit`, `on_action` and `on_enemy_death` share the list of 64 events a frame with `on_garib` and the others.
- Three more calls come from a look at the game at the start of each frame, after those events and before
  `on_frame`. Each tells of a change since the frame before: `on_enemy_spawn(k)` for an enemy that is alive and
  wasn't (a puzzle woke it, for example), `on_ball(p, kind)` for a player whose ball changed its kind, as
  `game.ball_type` numbers it, and `on_puzzle(n, value)` for a puzzle variable that changed, also one that the
  script set itself. A player's ball counts from the player's first frame in the level. The enemies and the
  puzzle variables count from the first frame: what the level holds then makes no call.
- A hook runs inside the game's step, just before an action, and can stop it or change it. The hooks are
  `before_hurt(p, points)`, `before_death(p)`, `before_pickup(p, kind)` and `before_exit(p, exit)`. A hook gives
  `false` to stop the action, and `nil` or `true` to let it go on. `before_hurt` may also give a whole number: the
  points the hit takes, 1 to 3. `points` is -1 for a hit that kills at once.
  - A stopped hit does nothing. A stopped death leaves the glove with at least one point. A fall's death can't be
    stopped: `before_death` isn't asked about it. A stopped pick-up stays where it is, and the game asks again while
    the glove touches it. A stopped exit leaves the player in the level. `exit` is the exit's type as the game numbers
    it.
  - `before_exit` is asked in online games, where each player leaves on their own. In a game alone the exit ends the
    level as the game does.
  - A hook may call only `game.frame`, `level`, `clock`, `random`, `var`, `session`, `option` and `log`. Another call
    is an error: in the game's step, one player's state is in the game's own variables, and a call could read or
    change the wrong copy. Keep what a hook needs in the script's own variables, from the events.
  - A hook doesn't run for what the script itself does through a call: `game.hurt` and `game.kill` aren't asked about.
  - The hooks of one frame share a million units of work ([Limits](#limits)). A hook that uses up the rest stops the
    script, and the action goes on.
- Every machine runs the same script on the same game and must reach the same result. So a script has no clock, no
  random numbers of its own, no files, and no way to load other code.
- The machines compare their games every 10 frames. The comparison includes how much memory the script uses, how
  many times it asked for memory, and where its random numbers stand. A script that ran differently on one machine
  shows up as a desync.
- The online game sometimes goes back a few frames and runs them again with corrected inputs. The script's
  variables go back with the game. A script doesn't notice.

## What a script may call

The table `game`, and two functions of `math`:

| Call | What it gives or does |
| --- | --- |
| `game.frame()` | the number of frames this game has run |
| `game.custom()` | true when the host's custom options change the game (docs/guide/Custom.md), or false with every option at its default |
| `game.clock()` | the session's clock: the host's frame when this game started, plus the frames it has run. It counts on through moves between levels, and is the same on every machine |
| `game.clock_stop()` | in Non-stop, the clock at the frame the timer stopped in this level (the last crystal's flight starts), or nothing before that and in other packs. With Non-stop's option EACH PLAYER FINISHES it also gives the number of the player whose finish it was |
| `game.level()` | the level's number, 0 to 47, as `g64pack levels` lists them |
| `game.has_player(p)` | `true` when player `p` is in this level. Players are numbered 0 to 15, the same on every machine; the host is 0. The window's title and the player list count from 1: player 0 here is player 1 there |
| `game.pos(p)` | the place of player `p`'s glove: three numbers `x, y, z` |
| `game.ball_pos(p)` | the place of player `p`'s ball: three numbers `x, y, z` |
| `game.ball_type(p)` | the kind of player `p`'s ball, as the game numbers it |
| `game.garibs(p)`, `game.health(p)`, `game.lives(p)` | player `p`'s garibs, health and lives |
| `game.level_garibs()` | the garibs that the level holds, as the game's own count shows them after the slash. A Forge edit that adds or deletes a garib changes it |
| `game.hurt(p)` | hurts player `p`'s glove by one point, by the game's own rules: a glove that was just hurt isn't hurt again, and a glove at its last point dies |
| `game.set_health(p, n)` | sets player `p`'s health to `n`, 1 to 3 |
| `game.add_life(p)` | gives player `p` one more life, as an extra life does, with its sound. A player keeps at most 99 lives |
| `game.spawn_pickup(kind, x, y, z)` | puts one of the game's pick-ups at a place, and gives `true` when it's there. `game.spawn_pickup(kind, x, y, z, frames)` sets how long its effect lasts, 0 to 30000 frames; the default is 600. The kinds are below. It gives `false` when the level's banks lack the kind's object, and when the level holds 128 pick-ups |
| `game.show(p, text)` | shows a line of text on player `p`'s screen for three seconds. `game.show(p, text, frames)` shows it for that many frames, 1 to 1200. A new text takes the old one's place, and an empty text takes the line away. The text is cut to 60 characters of plain ASCII. A line break (`\n`) starts a second row; the line has 2 rows at most |
| `game.var(n)` | the level's puzzle variable number `n`, 0 to 99 |
| `game.set_var(n, v)` | sets it to the whole number `v`, from -1000000 to 1000000 |
| `game.random()` | a random number from 0 up to, not including, 1 |
| `game.random(n)`, `game.random(a, b)` | a random whole number from 1 to `n`, or from `a` to `b`. The numbers stay within 31 bits |
| `math.sin(x)`, `math.cos(x)` | the game's own sine and cosine, in single precision. `x` is from -1000000 to 1000000 |
| `game.place(p, x, y, z)` | puts player `p`'s glove at a place. Each coordinate is from -100000 to 100000 |
| `game.log(text)` | writes a line to the program's log. It's for you to read: nothing in the game reads it |

A call that asks about a player gives nothing (`nil`) when that player isn't in this level. A call that acts on
such a player does nothing.

### Drawing on the screen

A script can draw texts and boxes on the players' screens, its own HUD. What it draws is part of the game's state:
every machine has the same, and a rollback takes it back. Each machine draws what is for its own player. The
screen is 320 by 240 points, from the top left.

| Call | What it gives or does |
| --- | --- |
| `game.hud_text(p, x, y, text, color, size)` | a line of text with its middle at `x, y`, on player `p`'s screen, or on every player's with `-1`. `color` is `0xRRGGBB`, white by default. `size` is 1 to 3, 1 by default. The text is cut to 40 characters of plain ASCII. Gives `false` when the screens already hold 32 items |
| `game.hud_box(p, x, y, w, h, color, alpha)` | a box with its middle at `x, y` and its size `w` by `h`, in the pane of the game's tips, which has a pattern of its own. `color` is `0xRRGGBB`, black by default, and `alpha` 0 to 255, 160 by default. Gives `false` when the screens already hold 32 items |
| `game.hud_clear()`, `game.hud_clear(p)` | takes every item away, or only those for player `p`'s screen alone |

- What a script draws stays until `game.hud_clear` takes it away. To change a number, clear and draw again.
- Texts go over boxes. The line of `game.show` goes over both. The pause menu hides them.
- The game's own counts stay. Draw around them: garibs at the top left, lives at the top right, health at the
  bottom left.

The texts of `game.show`, `game.hud_text`, `game.board` and `game.legend` are drawn in the game's small font. It has the capitals
(small letters are drawn as capitals), the digits, the space and `! ' * + , - . / : ; ?`. It draws `*` as a times
sign, as in the game's own count of lives. Any other character, such as `(`, `)`, `<`, `>` or `%`, is drawn as a
space.

### Calls for game modes

These calls make game modes such as the packs Flood and Clones (`packs/flood`, `packs/clones`). The custom options
(docs/guide/Custom.md) use the same state: a script's choice comes first where both set it. What they set is part
of the game's state: every machine has the same, and a rollback takes it back.

| Call | What it gives or does |
| --- | --- |
| `game.kill(p)` | kills player `p`'s glove, as a fall does: the player goes back to their checkpoint. Gives `true` when the glove died now, and `false` when it can't die now: it is dying already, parked in edit mode, or held by a cameo or a tip |
| `game.dying(p)` | `true` from the death until the glove is back at its checkpoint |
| `game.checkpoint(p)` | the place where player `p` comes back after a death: three numbers `x, y, z` |
| `game.to_start(p)` | sends player `p` back to the level's start: the player's checkpoints are forgotten, and the glove goes to the first one. Gives `true` when it did |
| `game.exit_pos()` | the place of the level's exit: three numbers, or nothing in a level without one |
| `game.lock_exit(on)` | with `true`, the level's exits take no player. `false` opens them again |
| `game.set_surface(kind, y)` | draws a flat surface over the whole level at height `y`: `"water"` or `"lava"`. `game.set_surface("none")` takes it away. It is only a picture: what it does to a glove is the script's |
| `game.clone(k, p, frames)` | makes clone `k`, 0 to 63: a dark copy of player `p`'s glove that follows the glove's path, `frames` behind, 1 to 599. It follows the path from the frame it is made, and shows once the glove has gone on for that many frames |
| `game.clone(k)` | removes clone `k` |
| `game.clone_pos(k)` | the place of clone `k`: three numbers, or nothing while it doesn't show |
| `game.garib_count()` | the number of the level's ordinary garibs, those taken too. Extra lives aren't counted |
| `game.garib(k)` | garib `k`, from 0: its place, three numbers, then `true` when a glove can take it now. Gives `false` for one that is taken, or not out yet, and nothing when there is no garib `k` |
| `game.first_person(kind)` | the first-person view for every player: `"always"` (the glove's own view, which turns head over heels with it), `"steady"` (a level view at the glove's eyes that looks the way the glove travels) or `"off"`. The mode is game state. Each machine draws its own player's view from it, and turns its own stick (docs/playing-online.md, "First Person") |
| `game.look(p)` | where player `p` looks in the first-person view: the yaw and the pitch, in radians. The yaw is the turn about the up axis, from -pi to pi: the view looks along `math.sin(yaw)` in x and `math.cos(yaw)` in z. The pitch is from -pi/2 (straight down) to pi/2 (straight up), and 0 is level. The whole direction is x `math.sin(yaw) * math.cos(pitch)`, y `math.sin(pitch)`, z `math.cos(yaw) * math.cos(pitch)`. It is the view the player's machine drew last: the stick's turn, the mouse, the glove's tumble in the `"always"` view, and the head in VR. The view is each machine's own, so its direction comes with the player's input, as the buttons do. Each machine starts to send it after a script's first call, so the first calls give nothing. It also gives nothing while the player's view isn't first person, while their pause menu's choice takes the input's place, and for a player who isn't in the level. A view that turns costs the other machines more work (docs/playing-online.md, "First Person") |
| `game.ball_forms(mask)` | the forms R's change may give every player's ball: a bit for each kind, as `game.ball_type` numbers them: 1 rubber, 2 bowling, 8 bearing, 64 crystal. Other bits are left out. A ball in a form that the mask leaves out becomes the first form allowed: the Power Ball, then rubber, bowling, bearing, crystal. With no form allowed, the ball is the rubber ball and R does nothing. `game.ball_forms()` gives the game's own rule back. The beach ball and the snowball stay as the game makes them |
| `game.power_ball(on)` | with `true`, the game's cheat POWERBALL is on for every player, without its flash and message, and stays on: a player who comes later gets it too. The host doesn't count it as a cheat. `false` turns it off again |
| `game.boost(p, speed, jump, ball)` | player `p`'s boosts, each a whole percent above the game's own, 0 to 100: `speed` for walking, running and rolling the ball, `jump` for the jump and the double jump, `ball` for throws, slaps, flips and bounces. `game.boost(p)` takes them away. They last until the script changes them, in this level only. Non-stop's `CATCH-UP` uses them |
| `game.enemy_count()` | the number of the level's enemies, those asleep, dead or gone too. It stays the same while the level runs |
| `game.enemy(k)` | enemy `k`, from 0: its place, three numbers, then its kind as the game numbers it, then `true` while it is alive. It gives `false` for an enemy that is asleep, dying or gone, and nothing when there is no enemy `k`. The game checks `k` on every call |
| `game.spawn_enemy(kind, x, y, z)` | a new enemy of that kind, as `game.enemy` gives kinds, at a place, as the Forge adds one. Gives its number, or nothing when the level can't take it: a kind that isn't a plain enemy, a kind whose model the level hasn't loaded, or a level with 30 enemies |
| `game.move_enemy(k, x, y, z)` | moves enemy `k`, with the path and the box it keeps to. Gives `true` when it did. A dead or sleeping enemy doesn't move |
| `game.remove_enemy(k)` | takes enemy `k` out of the level, with no death and no `on_enemy_death`. Gives `true` when it did. An enemy that a glove holds, or one that isn't a plain enemy, stays |
| `game.platform_count()` | the number of the level's platforms, in the order the level made them |
| `game.platform(k)` | platform `k`'s place and tag: four numbers, or nothing when it is gone or there is no platform `k` |
| `game.move_platform(k, x, y, z)` | moves platform `k`, with its path. Gives `true` when it did. The platforms that the Forge can't move, such as the level's ground, stay |
| `game.pickup_count()` | the number of the level's pick-ups, those that a script or the Forge made too |
| `game.pickup(k)` | pick-up `k`: its place, three numbers, then its kind, then `true` when a glove can take it now. Nothing when there is no pick-up `k` |
| `game.remove_pickup(k)` | takes pick-up `k` out of the level. Gives `true` when it did |
| `game.tint_garib(k, color)` | colors garib `k`. The color is `0xRRGGBB`. The game multiplies it into the garib's picture, which is red and yellow, and adds three quarters of the color's blue. `0xB040FF` makes a purple garib, and `0xFFFFFF` gives it its own colors back. Gives `true` when there is such a garib |

The enemies, platforms and pick-ups keep their numbers while the level runs. A new enemy or pick-up gets the next
number. The game checks a number on every call. The calls that add, move and remove use the Forge's own
([guide/The-level-editor.md](guide/The-level-editor.md)): in the Forge, what a script made counts as an edit.

The garibs are numbered in the order of the level's own lists. The numbers stay the same while the level runs: a
garib taken keeps its number. A Forge edit that adds or deletes a garib changes them.

A script can't change garibs. It can give lives (`game.add_life`); the game carries them from level to level as it
does lives from an extra life.

The random numbers start from the script's text and the level's number. Every machine draws the same ones, and a
level gives the same ones each time it starts. They don't touch the game's own random numbers.

The pick-ups' kinds, as the game numbers them, by the name of their object:

| Kind | Object | Kind | Object |
| --- | --- | --- | --- |
| 0 | `rblades` | 6 | `blades` |
| 1 | `death` | 8 | `power` |
| 2 | `frogspell` | 10 | `beach` |
| 3 | `sticky` | 13 | `boomer` |
| 4 | `hercules` | 14 | `vanish` |
| 5 | `fast` | | |

Kinds 7 and 9 are balls: `game.spawn_pickup` gives `false` for them, and a level file can't place them either.
Kinds 11 and 12 have no object. The game reads a level's objects from banks, which are blocks of the ROM that the
level loads. A level has the pick-ups of its world's banks; Atlantis 1, for example, has kind 0.

### Calls for extra game modes

These calls make the extra game modes Tethered, Hot Potato and Garib Race (`packs-extra/`). The custom options ONE HIT
and KEEP BALL use their state. What they set is part of the game's state, as with the calls above.

| Call | What it gives or does |
| --- | --- |
| `game.line(k, p, q)` | draws line `k`, 0 to 15, from player `p`'s glove to player `q`'s. `game.line(k, p, q, color)` gives it a color, `0xRRGGBB`; the default is white. `game.line(k)` takes it away. A line shows only while both players are in the level |
| `game.tint_ball(p, color)` | player `p`'s ball pulses in a color, `0xRRGGBB`, once a second. `game.tint_ball(p)` gives it its own colors back |
| `game.keep_ball(on)` | with `true`, no glove lets go of its ball by its own move: Z's release, B's throw and A's whack do nothing. The game can still take a ball away: an enemy, deep water, a jump off the ball |
| `game.checkpoints(on)` | with `false`, the level's checkpoints take no touch: a glove that dies comes back at the level's start, or at a checkpoint it reached before |
| `game.pause_row(name, on)` | with `false`, every player's pause menu hides the row `name`: `"checkpoint"` (**Checkpoint**) or `"hub"` (**Exit**, **Back to the hub**). The game also takes no such choice from a player's input. `true` shows it again. Hide and Seek, Prop Hunt, Tag and Hot Potato hide **Checkpoint**. See docs/pause-menu.md |
| `game.push(p, x, y, z)` | adds a speed to player `p`'s glove, and to its ball when the glove holds it or walks on it. Each part is from -200 to 200. The game's own moves and walls act on it as on any speed |
| `game.has_ball(p)` | `true` while player `p`'s glove holds its ball, bounces it or walks on it |
| `game.ball_place(p, x, y, z)` | puts player `p`'s free ball at a place, at rest. Each coordinate is from -100000 to 100000. A free ball is one that no glove holds or walks on, and that the game doesn't hold out of play. Gives `true` when it did |
| `game.ball_push(p, x, y, z)` | adds a speed to player `p`'s free ball. Each part is from -200 to 200. The game's own gravity, floors and walls act on it as on any speed. Gives `true` when it did |
| `game.ball_speed(p)` | the speed of player `p`'s ball: three numbers `x, y, z`, in the game's units a frame |
| `game.camera(p, x, y, z, ax, ay, az)` | player `p`'s camera is at the place `x, y, z` and looks at the place `ax, ay, az`, until the script moves it or lets go. Each coordinate is from -100000 to 100000. While a script holds a player's camera, that player's free camera is off. `game.camera(p)` gives the game's own camera back |
| `game.turn(p, angle)` | turns player `p`'s glove to an angle around the upright axis, in radians, from -1000 to 1000. At 0 the glove faces along z, and the angle grows toward x. Gives `true` when it did |
| `game.take_life(p)` | takes one of player `p`'s lives, down to 0. Gives `true` when it took one. Online, a death takes no life: this is the way a script takes one |
| `game.ball_text(p, text)` | shows a short text over player `p`'s ball for 10 frames, such as a countdown. `game.ball_text(p, text, frames)` shows it for that many frames, 1 to 1200. It follows the ball, and every player in the level sees it in their own view. A new text takes the old one's place, and an empty text takes it away. The text is cut to 8 characters of plain ASCII. The window draws it over the picture: the VR headset doesn't show it |

The lines, the balls' colors, the two rules and the hidden rows stay set until the script changes them. A level that ends takes the
lines and the colors away.
### Calls for hide-and-seek modes

These calls make the packs Hide and Seek, Prop Hunt and Tag (`packs-extra/`). What they set is game state, as with
the calls for game modes. The drawing follows from it on each machine.

| Call | What it gives or does |
| --- | --- |
| `game.seed()` | the session's seed: a whole number from 0 to 4294967295, the same on every machine. It stays the same from level to level |
| `game.freeze(p, on)` | with `true`, player `p`'s stick and buttons do nothing in the game. `false` gives them back |
| `game.blind(p, on)` | with `true`, player `p`'s screen is black. The game's text and the board still show |
| `game.hide_names(on)` | with `true`, no machine shows the name tags, or the other players' levels in the player list |
| `game.watch(p, q)` | player `p` sees what player `q` sees. `p`'s own glove and ball don't show. `game.watch(p)` ends it. While `p` watches, their stick and buttons do nothing in the game, as with `game.freeze` |
| `game.props()` | how many objects a player may look like in this level, 5 to 24: the level's garib when it has one, its platforms of about a glove's size, then 5 basic props that every level has |
| `game.prop_name(k)` | the name of object `k`, from 0, or nothing when there is no object `k` |
| `game.disguise(p, k)` | player `p` looks like object `k`: their glove and ball don't show, and the object stands where the glove is. Their stick and D-pad walk, and C-down, C-left and C-right move the camera. The game gets no other button: an object can't jump, slap, crawl or cartwheel. A raises the object up to 95 units above the glove, below any ceiling, and B lowers it. With Z held, the game gets no stick and no C button: the stick turns the object (yaw and pitch), C-up and C-down pitch it and C-left and C-right roll it. A frozen object doesn't rise or turn. `game.buttons` still reads every button. While the player looks like an object, their glove is a ghost: nothing hurts or kills it (`game.hurt` and `game.kill` do nothing to it), nothing touches it, it takes no garib, pick-up, exit or ball, it has no shadow, it walks over the ground without falling, and its ball is out of the game. In water it sinks and walks on the bottom, as a glove does. No puzzle condition, camera zone or tip of the level sees it. From the call, the glove is safe from hurts and kills, also before it becomes a ghost (while the level's opening holds it). A glove that falls into a pit becomes a ghost after it is back at its checkpoint, and loses no life. Gives `true` when there is an object `k`. `game.disguise(p)` gives the player their own look back, and the object's height and turn go back to 0. In the next frame the glove plays again on the ground under it, or on the last dry ground it stood on, with its ball beside it |
| `game.prop_pos(p)` | where player `p`'s object is (the glove's place raised by the object's height), or nothing when `p` doesn't look like an object |
| `game.call_out(p)` | player `p`'s object calls out with Glover's voice, heard near the object |
| `game.buttons(p)` | the buttons player `p` held in the frame before this one, a bit for each: A `0x8000`, B `0x4000`, Z `0x2000`, Start `0x1000`, D-Up `0x0800`, D-Down `0x0400`, D-Left `0x0200`, D-Right `0x0100`, L `0x0020`, R `0x0010`, C-Up `0x0008`, C-Down `0x0004`, C-Left `0x0002`, C-Right `0x0001`. A frozen player's buttons count here |
| `game.stick(p)` | the stick player `p` held in the frame before this one: two whole numbers `x` and `y`, each from -80 to 80. Right and up are positive. A frozen player's stick counts here |
| `game.legend(line, text)` | sets line 1 to 6 of a legend of controls, drawn in the lower right corner of the players who see it. The text is cut to 24 characters. An empty text takes the line away. A button written in brackets, such as `[A]`, is drawn as the name of what the player presses for it on the device they last used: a key, a controller's button, or the N64 button. The buttons are `[A]`, `[B]`, `[Z]`, `[L]`, `[R]`, `[S]` (Start), `[CU]`, `[CD]`, `[CL]`, `[CR]` (the C buttons) and `[DU]`, `[DD]`, `[DL]`, `[DR]` (the D-pad). Only the drawing changes: every machine's game holds the same text |
| `game.legend_show(p, on)` | with `true`, player `p` sees the legend. A black screen hides it |
| `game.board(line, text)` | sets line 1 to 8 of the board, which every player of the level sees at the top left. The text is cut to 40 characters. An empty text takes the line away. `{N}` in the text, where N is a player's number, shows that player's name, up to 12 letters |

Object 0 is the garib in a level that has garibs. The others are the level's platforms with a mesh, about a glove's
size or a little bigger, each kind once. The list is the same on every machine and stays the same while the level
runs.

### Calls for the extra game modes

These calls make the extra game modes Lava Waves, Hot Floor, Shrinking World and Chaos (`packs-extra/`). What they set
is part of the game's state, as with the calls above. The game's side is weemitt's `src/game/g64chaos.c`.

| Call | What it gives or does |
| --- | --- |
| `game.scale()` | the level's scale in hundredths, as the map scaler has it: three whole numbers `x, y, z`. 100 is the level as its file has it |
| `game.set_scale(s)`, `game.set_scale(x, y, z)` | asks the host for the session's scale, in hundredths, 25 to 300. One number sets all three. Every level of the session then starts again at that scale, as the chat's `/scale` does ([map-scaler.md](map-scaler.md)), and the script starts again with it. The level editor ignores it. Gives `false` in the script's first run, before the level's first frame |
| `game.on_ground(p)` | `true` while player `p`'s glove stands on something |
| `game.low_gravity(on)` | with `true`, the level's gravity is half, as with the LOW GRAVITY cheat. `false` gives it back |
| `game.reverse_stick(on)` | with `true`, every player's stick and d-pad point the other way |
| `game.slippery(on)` | with `true`, every ground is as slippery as the game's ice. Water, ground that kills and ground that hurts stay as they are. `false` gives every ground its own slip back |
| `game.fast_enemies(on)` | with `true`, the enemies run twice in each frame: they move, turn and attack faster |
| `game.big_glove(p, frames)` | gives player `p`'s glove the game's Hercules spell for that many frames, 1 to 30000: a bigger, heavier glove. Gives `true` when the spell began now; `false` while the glove has it already, while the level's opening runs, and when the game refuses the spell, as for a frog |
| `game.gravity(percent)` | the level's gravity in percent of its own: 25, 50, 100, 200 or 400. 100 gives it back. A puzzle that changes the gravity while it is set gets the same percent of its new value |
| `game.enemy_speed(kind)` | how fast the enemies run: `"normal"`, `"frozen"` (they don't run), `"slow"` (every other frame), `"fast"` (twice in each frame, as `game.fast_enemies(true)`) or `"hyper"` (three times) |
| `game.spell(p, kind, frames)` | gives player `p`'s glove one of the game's spells for that many frames, 1 to 30000: `"hercules"`, `"speed"`, `"frog"`, `"boomerang"` or `"vanish"`. 0 ends the spell now. Gives `true` when the spell began now, as `game.big_glove` does. The game refuses the frog in a boss level |
| `game.move_scale(speed, jump, ball)` | every glove's moves in percent of the game's own, each 25 to 200: its run, its jump, and the speed it gives its ball. A number left out is 100. `game.move_scale()` gives them back. It works with `game.boost`: the two multiply |
| `game.no_hurt(on)` | with `true`, nothing hurts a glove. A fall and a death still kill it |
| `game.cheat_effect(kind, on)` | one of the game's cheats for every player, without its flash and message: `"big_ball"`, `"fish_eye"` or `"mad_garibs"`. `false` turns it off, only when this call turned it on |
| `game.input(kind)` | changes every player's controller before the game reads it. The kinds: `"none"` (as it is), `"swap_ab"`, `"swap_bz"`, `"invert_x"` and `"invert_y"` (the stick and the d-pad), `"sideways"` (a quarter turn), `"drift"` (a push one way, from the seed), `"lag"` (10 frames late), `"ghost"` (buttons pressed at random), `"no_a"`, `"no_b"`, `"hiccups"` (A pressed at random), `"tiptoe"` (a third of the stick), `"full"` (any push is a full push), `"dpad"` (the stick does nothing), `"no_c"`, `"spin"` (the stick's directions turn), `"auto_run"` (no push is a push forward), `"sticky"` (a button held 15 frames longer), `"shuffle"` (A is B, B is Z, Z is A), `"stutter"` (2 frames of 6 get nothing), `"bunny"` (a held A is pressed again every 4 frames), `"eight"` (the stick in eight directions), `"red_light"` (nothing for 30 frames of every 80) and `"no_z"` (the game gets no Z, for a script that reads Z with `game.buttons` as its own button). The d-pad counts as the stick where the kind changes the stick. Start and the action button stay as they are. The random kinds come from the session's seed |
| `game.red_light()` | `true` while the `"red_light"` input gives nothing |
| `game.view(kind)`, `game.view("tint", color)` | what every machine draws. It doesn't change the game. The kinds: `"none"`, `"mirror"`, `"upside_down"`, `"roll"`, `"tilt"`, `"zoom"`, `"far"`, `"close"`, `"bird"`, `"worm"`, `"spin"`, `"shake"`, `"sway"`, `"tint"` (a color over the picture, `0xRRGGBB`, red unless given), `"no_hud"`, `"sleepy"` and `"lights_out"` change each machine's own view, and not in VR. `"tiny_gloves"`, `"huge_gloves"`, `"flat_gloves"`, `"long_gloves"`, `"tiny_balls"`, `"no_gloves"`, `"giant_enemies"`, `"tiny_enemies"`, `"no_enemies"`, `"flat_enemies"`, `"rainbow"` (the gloves' color) and `"wobbly"` change how gloves, balls and enemies are drawn |

What `game.gravity`, `game.enemy_speed`, `game.spell` with frames above 0, `game.move_scale`, `game.no_hurt`,
`game.cheat_effect`, `game.input` and `game.view` set ends when the script stops with an error. The next level's game
starts without it. A level that starts again in the same game keeps it.

The scale can't change while a level runs. The level's collision is built from its file once, when the level starts.
A script that asks for a scale ends with its level: what must last goes into the session's values (below).

### Calls for the hunter

These calls make the extra packs Hunter 1 to Hunter 6 and Horror (`packs-extra/`). A hunter is a large dark glove
with red eyes. It chases the nearest player who is in play. What they set is game state, as with the calls above.

| Call | What it gives or does |
| --- | --- |
| `game.hunter(k, d, x, y, z, wait)` | puts hunter `k`, 0 to 3, at a place, with difficulty `d`, 1 to 6 (docs/playing-online.md, "Hunter"). It stands there for `wait` frames, 0 to 1200 (0 when left out), then moves. A hunter that is there already starts again |
| `game.hunter(k)` | removes hunter `k` |
| `game.hunter_pos(k)` | the place of hunter `k`: three numbers, or nothing when it isn't there |
| `game.hunter_target(k)` | the player hunter `k` chases, or nothing |
| `game.hunter_touch(k)` | a player in play whose glove touches hunter `k` now, or nothing. What a touch does is the script's |
| `game.set_out(p, on)` | with `true`, player `p` is out: the game takes no input from them, the hunters don't chase them, and their glove is gray. `false` brings them back |
| `game.out(p)` | `true` while player `p` is out |
| `game.ground(x, y, z)` | the height of the ground under a place, or nothing with no ground under it |
| `game.set_fog(near, far, color)` | fog from `near` to `far`, 0 to 1000 as the game counts them, in a color `0xRRGGBB` (black when left out). `game.set_fog()` gives the level its own fog back |

The hunter moves by the game's frames alone. It uses the trail of each player's glove, the level's floors and walls,
and no random numbers. A hunter that falls or gets stuck comes back on its target's trail, but never nearer to a glove
than it was. With no such place on the trail, it goes straight at its target through walls, at its own speed, until
there is ground under it.

### Calls for basketball

These calls make the extra packs Basketball (`packs-extra/basketball`) and Basketball Sim (`packs-extra/basketball-sim`). The match runs in the game: weemitt's
`src/game/g64hoops.c`. It plays only in level 38 with the boss arenas off (`bosses=off`). In any other level it waits.
Its state is game state, as with the calls above. Times are in frames, 20 to a second.

| Call | What it gives or does |
| --- | --- |
| `game.hoops(on, size, minutes, difficulty, powerups, style, fouls)` | with `true`, the match runs: `size` places on each team, 1 to 5 (3 when left out; a team with fewer gets bots up to the other team's players, at most 4 bots, or 5 when `size` is 5), a game of `minutes`, 1 to 10 (3), bots of `difficulty` 1 (easy) to 3 (hard) (2), and power-ups on or off (`true`, `false`, 1 or 0; on when left out). `style` is 0 for the arcade match (when left out) or 1 for the sim (Basketball Sim). In the sim, `minutes` is a quarter's length, 1 to 5, the power-ups are off, and `fouls` turns fouls on or off (`true`, `false`, 1 or 0; on when left out). The same values every frame change nothing. New values apply during a tip-off, or else at the next game. `game.hoops(false)` stops the match: in level 38 the bots and the match ball go, every player's ball comes back beside the glove, and the view is the level's again. `game.hoops(true)` after it starts a new match |
| `game.hoops_score(team)` | the points of team 0 (RED) or 1 (BLUE) |
| `game.hoops_clock()` | the frames left in the game, or in the overtime (the sim: in the quarter or the overtime) |
| `game.hoops_shot_clock()` | the frames left on the shot clock |
| `game.hoops_phase()` | 0 off, 1 the tip-off, 2 play, 3 a dead ball after a basket or the shot clock, 4 the game's end, 5 play in the overtime, 6 free throws (the sim), 7 a break between periods (the sim) |
| `game.hoops_period()` | the sim's period: 1 to 4, then 5 and up for the overtimes; 0 in the arcade match or with the match off |
| `game.hoops_fouls(team)` | the fouls of team 0 or 1 in the sim's current period |
| `game.hoops_team(p)` | player `p`'s team: 0, 1, or -1 for a player on no team |
| `game.hoops_event()` | the latest event, as five numbers: its kind, its player (-1 for a bot or for no one), its team, its value and the match's frame it came in. The frame is the match's own count, not `game.frame()`. A new event has another kind or another frame |
| `game.hoops_has_ball(p)` | `true` while player `p` holds the match ball |

The events' kinds:

| Kind | Event | Team | Value |
| --- | --- | --- | --- |
| 0 | none yet | | |
| 1 | a basket | the scorers | 2 |
| 2 | a three | the scorers | 3 |
| 3 | a dunk | the scorers | 2 |
| 4 | a block | the blocker's | |
| 5 | a steal | the stealer's | |
| 6 | a power-up taken | the taker's | 1 FIRE (the pack shows it as HOT), 2 SPEED, 3 BIG, 4 MAGNET, 5 FREEZE |
| 7 | a hot streak: 3 baskets in a row | the scorer's | |
| 8 | the shot clock ran out | the team that had the ball | |
| 9 | the game's end | the winners | the winners |
| 10 | an overtime | | |
| 11 | a tip-off | | |
| 12 | a foul (the sim) | the fouler's | the free throws for a miss; 1 for a jump shot that goes in; 0 for an inbound |
| 13 | a free throw (the sim) | the shooter's | 1 made, 0 missed |
| 14 | out of bounds (the sim) | the team that gets the ball | |
| 15 | a period's end (the sim) | | the period that ended |

Players join a team when they come into the level: the team with fewer players, RED on a tie. Bots fill each team up
to its size, or to the other team's players when they are more. A player who joins takes a bot's place, and a player
who leaves gives it back. The match gives each player's game only the stick and A, and that A is the match's own: B
held without the ball, or the jump of a shot. It reads A, B, Z, R, the C buttons and the D-pad itself. A player
switches places with a bot of their own team (C-down, C-up): each entity keeps its number, and the event's player is
the number of whoever made the play. L does nothing in the match: the packs show their legend while it is held. The camera is the same for everyone. `game.buttons` still reads every button. While the match runs, the game's
own counts are hidden and `game.legend` sits lower in its corner. `game.board` is drawn centered at the top only on a
machine whose **Scorebug** is **Off**. On the others the scorebug shows the match in its place.

## A script and the level's puzzles

A level has 100 puzzle variables, whole numbers that start at 0. The level's puzzles test them and set them: in
Glovebox these are the conditions `RegEq`, `RegNe`, `RegGt` and `RegLt`, and the actions `RegSet`, `RegAdd` and
`RegSub`. A script reads and sets the same variables.

- To have a script start something in the level, give a puzzle a condition on a variable, and set that variable
  from the script. The puzzle's actions can be any the game has: a group of garibs, an enemy, a platform's move, a
  camera. The puzzle sees the new value in the same frame.
- To have the level tell the script something, give a puzzle an action that sets a variable, and read it in
  `on_frame`.
- Some of the game's own levels use a few variables. In a level of your own, the ones your puzzles use are yours.
- The variables belong to one level. They start at 0 each time the level starts.

## Values that last from level to level

The session has 16 values of its own, numbered 0 to 15. Each is a whole number of 32 bits, and all are 0 when the
session starts. Every level's script reads the same values, and a level that starts later starts with them. Values
16 to 31 are the pack's options ([Options](#options)). Values 32 to 47 hold one value for each player, 32 + `p` for
player `p`: only the host sets them, and a script reads them with `game.session`.

| Call | What it gives or does |
| --- | --- |
| `game.session(k)` | the session's value number `k`, 0 to 15 or 32 to 47, as this level has it now |
| `game.add_session(k, n)` | asks for `n` to be added to value `k`. `n` may be negative. A game's script may make 8 such requests a frame; the call gives `false` for one more. It also gives `false` in the script's first run, before the level's first frame: ask from `on_frame` or from an event |

- A script can't set a value. It can only ask for an amount to be added. Two levels may ask in the same moment,
  and both amounts count.
- The value doesn't change at once. The host adds the amount, and the new value comes to every level of the session
  a few frames later. Until then `game.session(k)` gives the old value.
- If the script has a function `on_session`, the game calls it with the value's number when a value has changed,
  before that frame's `on_frame`. It shares the list of 64 events a frame with `on_garib`, `on_death`,
  `on_checkpoint` and `on_pickup`: in a frame with more, the value still changes and the call is left out.
- The requests of the frame in which the script stops ([Limits](#limits)) don't count.
- A value that passes 2147483647 wraps to the negative numbers.
- In a session with a pack's script, the host adds 1 to value 15 for each cheat it takes: Checkpoint, Health, or a
  cheat of the list turned on. Level select doesn't count. A mode with a timer can mark a run with it. A script's own
  requests for value 15 add to it too.
- In Non-stop the host keeps the run's level wins in values 2 to 8 (`G64_NONSTOP_WINS_KEY` in src/client/imsg.h).
  Values 2 to 5 hold a byte for each player: player `p`'s wins are `(game.session(2 + p // 4) >> (8 * (p % 4))) &
  0xFF`. Value 6 has a bit for each level won, `level - 10`. A boss's end sets value 7 to its world, 1 to 6, and
  value 8 to the session's clock then, plus 1.
- With Non-stop's option EACH PLAYER FINISHES (option 5), value 9 has a bit for each player who has taken the end of
  every level the run needs: levels 1 to 3 and the boss of each world, and Space's three boss levels. Value 32 + `p`
  is the session's clock at player `p`'s finish, plus 1, or 0. The host sets both (`G64_NONSTOP_MAY_FINISH_KEY` and
  `G64_NONSTOP_FINISH_KEY` in src/client/imsg.h).
- Non-stop's script asks for value 14 once when its option `CATCH-UP` is on, and shows `CATCH-UP` after the time
  while it isn't 0.
- In Non-stop the host counts each player's deaths in the run in values 10 to 13, a byte for each player, as the wins:
  player `p`'s deaths are `(game.session(10 + p // 4) >> (8 * (p % 4))) & 0xFF`. They count from the run's start
  (value 0) and stop at 255 (`G64_NONSTOP_DEATHS_KEY` in src/client/imsg.h).

## Options

A game mode can have options that the host sets: how long a round lasts, how many lives a player has. Each option is
a whole number. The script declares and reads it with one call:

| Call | What it gives or does |
| --- | --- |
| `game.option(n, label, default, min, max)` | the value of option `n`, 0 to 15, as the host set it, or `default` while the host hasn't set it. The value is kept within `min` and `max`, from -1000000 to 1000000 |
| `game.option(n, label, default, min, max, step)` | the same, with values on steps of `step` from `min` |
| `game.option(n, label, default, min, max, step, unit)` | the same, with a short unit that the menu shows after the value, such as `"S"` |
| `game.option(n, label, default, min, max, step, names)` | the same, with a name for each value, a bar between two: the menu shows the names in place of the numbers. The script still reads the number |
| `game.option(n, label, default, 0, max, 1, flags)` | the same, with a name for each flag, a plus sign between two: the menu shows a box for each flag. The value is the sum of the flags that are on: the first is 1, the second 2, the third 4 |

    -- 30 seconds between two effects, 10 to 120 in steps of 5.
    local function every()
      return game.option(0, "EFFECT TIME", 30, 5, 120, 5, "S") * 20
    end

    -- OFF, LOW, MEDIUM or HIGH: 0 to 3.
    local function strength()
      return game.option(6, "CATCH-UP", 0, 0, 3, 1, "OFF|LOW|MEDIUM|HIGH")
    end

    -- Three flags: 0 to 7. SMALL is 1, FAST is 2, DARK is 4.
    local function extras()
      return game.option(7, "EXTRAS", 0, 0, 7, 1, "SMALL+FAST+DARK")
    end

- The menu reads the options from the script's text, without running it. Write each call's arguments as plain
  numbers and texts in quotes: a call with a name or a sum in them isn't shown. The label is 1 to 23 characters and
  the unit 1 to 7, without a backslash. The first call with a number counts; write the others the same.
- Names: one for each value from `min` to `max` in the steps, 16 at most, each 1 to 15 characters, 63 in all with
  the bars. A text with a bar is always a list of names. A call whose names don't fit isn't shown. An option with
  the two names of 0 and 1, such as `"OFF|ON"`, is a switch: the Esc menu shows it as one box.
- Flags: 2 to 16 names with the same lengths as value names. `min` is 0, `step` is 1 and `max` is the sum of all
  flags (3 for two flags, 7 for three). A text with a plus sign and no bar is always a list of flags. A call whose
  flags don't fit isn't shown.
- A label that starts with `_` is hidden: no menu shows the option. The program's own pages set such options.
- MODS shows each option as a bar on the pack's page, and each flag as a bar of its own with `ON` or `OFF`. `HOST
  GAME` has the bar `OPTIONS` for the chosen pack, with the same bars. The host changes them there before a game,
  and during a game in the Esc menu's **Mod options**, which shows boxes and lists. Only the host sets options. A player who downloaded the pack needs nothing.
- Every level starts without the options, also the first, and has them a few frames later. A level that starts
  after that starts with them. A change during a game reaches every level a few frames later. So read an option
  when you need it, in `on_frame`, and don't keep it in a variable from the script's first run.
- An option is one of the session's values (above), from number 16 on. A script can't ask to add to it, and
  `on_session` doesn't tell of it.

## Several scripts at once

A game can run up to 4 scripts, one for each pack of the session: the chosen pack and its add-ons
([playing-online.md](playing-online.md#several-packs-at-once)). Each runs as if it were alone, with these
differences.

- **Order:** the scripts run one after another in the order of the session's packs, on every machine. In each frame
  the first pack's script runs its events and `on_frame`, then the second's, and so on.
- **Variables:** each script has its own. A global variable of one script is not seen by another, even with the same
  name.
- **Values and options:** each script has its own 16 values and its own 16 options, and names them 0 to 15 and
  `game.option(0, ...)` to `game.option(15, ...)`, as it would alone. The players' values, 32 to 47, are the same for
  all. Non-stop's values and the cheat count (value 15) are the first script's.
- **Events:** each script hears of every event of the game. It hears `on_session` only for its own values.
- **Hooks:** a hook runs in the scripts' order. The first script whose hook stops or changes the action decides, and
  the scripts after it aren't asked about that action.
- **The screen:** what the scripts draw is shown together, the first script's items first. For the text that
  `game.show` and `game.ball_text` set, the last script that set it wins.
- **Limits:** the memory and the work are shared out equally ([Limits](#limits)). With two scripts, each has 1 MB and
  one million units of work a frame; with four, 512 KB and half a million.
- **Stops:** a script that stops stops alone, and the others go on. The log line names the script by its place in the
  order: `script 2: ...` for the second. The chat line names the pack.
- **Game modes:** a call that sets a game mode's rules, such as `game.set_scale` or `game.hoops`, changes the game for
  every script. Two packs that set the same rules fight over them: the last call wins.

## What is left out, and why

From Lua's own libraries a script has `table`, `string` and `math`, and the basic functions (`pairs`, `ipairs`,
`type`, `tonumber`, `select`, `pcall`, `error`, `assert`, `setmetatable` and the like), without the parts below.

| Left out | Why |
| --- | --- |
| `math.random`, `math.randomseed` | each machine would get other numbers. Use `game.random` |
| `math.tan`, `asin`, `acos`, `atan`, `exp`, `log` | their last digit may differ between Windows and Linux. `math.sin` and `math.cos` are the game's own |
| `x ^ y` with an exponent that is neither a whole number from -1024 to 1024 nor 0.5 | the same reason. Such a power is an error. Written with two plain numbers (`2 ^ 0.3`), it stops the script from starting |
| `print`, `tostring` | `tostring` of a table gives its address, which differs between machines. Use `game.log`; a number joins a text with `..` |
| `string.format` with `%p`, `%a` or `%q`, or with `%s` for anything but a text or a number | an address, or a number in a form that Windows and Linux write differently |
| `string.match`, `gmatch`, `gsub`, and patterns in `string.find` | one search with a pattern can take longer than any limit. `string.find` looks for plain text only |
| `string.pack`, `unpack`, `packsize` | their sizes follow the machine |
| `table.move` | one call can walk a range of any size |
| `table.insert`, `remove`, `sort`, `concat`, `unpack` on a table that has a metatable | such a table can claim any length |
| `__gc` in a metatable | Lua would run it outside the limit on work |
| `load`, `loadfile`, `dofile`, `require`, `string.dump` | a script is one file of source text |
| `collectgarbage` | the game runs Lua's memory by itself |
| `warn`, `io`, `os`, `debug`, `coroutine`, `utf8` | not there |

## Limits

- **Work:** in one frame the script may do about two million units of work, over all the functions the game calls. The hooks of one frame have a million more. A step of Lua is one unit, and a
  call of a function is 50. Each byte of memory the script asks for is one unit, and so is each byte a
  `string.find` searches. The script's first run,
  which also reads its text, may do 50 million.
- **Memory:** a game's script has 2 MB. A request that doesn't fit is an error ("not enough memory").
- **Several scripts:** with more than one script ([Several scripts at once](#several-scripts-at-once)), each gets an
  equal share of the 2 MB and of each kind of work above, the first run's work too.
- **A stopped script** stays stopped for that game: the game goes on without it, the same on every machine. The log
  says why (`script: ...`), and the online program shows that line with the chat's notices. A script stops when an
  error reaches the game, or when a call uses up its work. `pcall`
  can catch an error, a memory error too. It can't keep a script going that has used up its work.
- A script with an error in its text doesn't start. `g64pack make` and `g64pack check` compile the script as the
  game does, and say where its text is wrong.
- Do not let the game's course depend on a number turned into text. Such text gave the same result on Linux and
  under Wine in a trial, but that isn't proven on a real Windows machine
  ([discovery/lua-trial.md](discovery/lua-trial.md)).

## Errors and /reload

- A script with an error in its text doesn't load. `g64pack make`, `g64pack check` and MODS's `CHECK` say why, with
  the line: `script.lua:12: ...`.
- A script that fails while it runs stops for that game. The log line is `script: on_frame failed: script.lua:12:
  ...`, and the chat line names the pack in place of `script`.
- When you play a pack alone, from MODS's `PLAY`, `/reload` in the chat reads the scripts of the pack and its add-ons
  again from their folders, and the level starts again. With other players, or with a pack downloaded from a host,
  the chat says `Reload refused`. A script that doesn't load gives `Reload failed`, and nothing changes. The log
  says why.

## A first script

    -- Every 50 frames, the host's glove takes a step along x.
    function on_frame()
      local f = game.frame()
      if f > 0 and f % 50 == 0 and game.has_player(0) then
        local x, y, z = game.pos(0)
        game.place(0, x + 5, y, z)
      end
    end

A whole game mode with its own enemies, rules and HUD is `packs-extra/swarm/script.lua`, about 150 lines.

### Calls for Glod

These calls make the extra pack Glod (`packs-extra/glod`), a pod racing game. The race runs in the game: weemitt's
`src/game/g64pod.c`, with the physics in `src/game/g64podphys.h`. The design is `docs/podrace/plan.md`. The race's
state is game state, as with the calls above.

| Call | What it gives or does |
| --- | --- |
| `game.pod(on, laps, bots, difficulty)` | with `true`, the race runs in this level: the gloves and balls are parked, each player gets a pod on the grid, then `bots` computer racers, 0 to 15 (0 when left out), up to 16 pods. A countdown of 3 seconds, then the race of `laps`, 1 to 9 (3 when left out). `difficulty` is 1 rookie, 2 pro, 3 ace or 4 wizard (2 when left out). `game.pod(false)` stops it: each glove comes back where its pod was |
| `game.pod_line(points, loop)` | the racing line: a table of x, y, z and half width for each point, 2 to 256 points, each number within 1000000. `loop` is `true` for a lap track (the default) and `false` for a start-to-finish track. A race takes the line before its grid; a call later changes nothing. The bots drive along it, and it counts the laps, the checkpoints and the places |
| `game.pod_decks(decks)` | the track's decks, bridges and ramps: a table of 7 numbers for each deck, 0 to 48 decks: the x, y and z of one end, of the other end, then the half width (10 to 500). A deck is at most 5000 units long and rises at most its length. Pods drive on decks as on the floor, and each machine draws them. A race takes them before its grid; a call later changes nothing |
| `game.pod_road(on)` | the next racing line is a road (docs/podrace/redesign.md): the race's floor and walls are the line's, and the level's are not used. Each machine draws the road. A line is a road only when it has 3 points or more, each within 30000 of 0 on each axis, with a half width of 60 to 1000. Call it before `game.pod_line` |
| `game.pod_cuts(cuts)` | the track's shortcuts: a table of 3 numbers for each, 0 to 8 shortcuts: the line's point where it leaves the line and the point where it comes back (whole numbers, counted from 0), then its half width (10 to 500). It leaves at point 1 or later, rejoins before the line's last point, and skips at least 4 points and less than a quarter of the line's segments. Call it after `game.pod_line`: the line drops the shortcuts. A pod on a shortcut keeps its place in the race, and the best computer racers take them. The deck under a shortcut comes from `game.pod_decks` |
| `game.pod_pick(seconds, open)` | the racer select before the next grid: 0 to 60 seconds, 0 for none. Each player steps through the racers with the stick, picks with A and takes the pick back with B. The countdown starts once every player has picked, or when the time is up. `open` names the racers that may be picked, as bits of the roster's 24 (`docs/podrace/plan.md`, section 5); 0 or left out gives the 16 open from the start |
| `game.pod_racer(player, racer, bonus)` | player 0 to 15 drives racer 0 to 23 in the next race, without the select; -1 gives the player the select again. `bonus` is an optional table of 7 whole numbers, 0 to 60: what the player's parts add to each stat, in the order top speed, acceleration, turning, traction, air brake, cooling, repair. A stat with its bonus stops at 200 |
| `game.pod_mode(mode)` | the next race's mode, taken at its grid: 0 the race, 1 Garib Dash (garibs on the line; each cools both engines and fills the boost meter, and the most garibs wins), 2 Ball Run (each pod tows a ball; a hard hit or landing drops it, and a lap counts only with it), 3 Last Glove (when the leader starts a lap, the last pod is out; the last pod left wins), 4 a watched race (16 computer racers and no player's pod; each machine shows it with its own cameras) |
| `game.pod_parts(cap)` | the highest grade, 1 to 6, at which the parts of a player's pick from the session count (src/client/podpick.h). Online, each player's program sends the host their racer and parts from their Glod save, and the race gives them that racer. 1 makes every pick's parts stock |
| `game.pod_phase()` | 0 off, 1 the gloves are being parked, 2 the countdown, 3 the race, 4 its end, 5 the racer select |
| `game.pod_auto(seconds)` | the results board counts this many seconds down from the race's end, 0 to 120. 0 is no count |
| `game.pod_over()` | `true` once the seconds of `game.pod_auto` have passed since the race's end |
| `game.pod_next(level)` | asks the host to send every player to a level, 0 to 39. The players move a few frames later, and the script starts again there. Ask in each frame until then: the host takes the request once. It counts no cheat. The level editor ignores it. Gives `false` in the script's first run |
