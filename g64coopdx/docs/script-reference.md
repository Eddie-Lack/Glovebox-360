# The script reference

This page is made from the game's code by `tools/scriptref.py` (`make scriptref`). Don't change it by hand: change the comment above the call in `weemitt/src/port/g64lua.c`, then run `make scriptref`. `make test` checks that the page and the code agree.

[scripts.md](scripts.md) says how a script runs, with examples. This page lists what a script may call and define.

## Calls

Every call is a field of the table `game`. A call marked *hook* may be made inside a hook too.

### The game

- **`game.frame`** *hook*: game.frame(): the number of frames this game has run.
- **`game.custom`**: game.custom(): true when the host's custom options (weemitt's g64custom.c) change the game.
- **`game.clock`** *hook*: game.clock(): the session's clock: the host's frame when this game started, plus the frames it has run. It counts on through moves between levels, and is the same on every machine.
- **`game.clock_stop`**: game.clock_stop(): the session's frame at which the timer stopped in this level, and with Non-stop's EACH PLAYER FINISHES the player whose finish it was. Nothing while it runs.
- **`game.level`** *hook*: game.level(): the level's number, 0 to 47, as g64pack levels lists them.
- **`game.has_player`**: game.has_player(p): true when player p is in this level. Players are numbered 0 to 15, the same on every machine; the host is 0. The window's title and the list of players count from 1.
- **`game.pos`**: game.pos(p): the place of player p's glove: three numbers x, y, z. Nothing when the player isn't in this level.
- **`game.place`**: game.place(p, x, y, z): puts player p's glove at a place. Each coordinate is from -100000 to 100000.
- **`game.log`** *hook*: game.log(text): a line for the program's log, cut to one line of printable characters. It's for the eyes only: nothing in the game reads it.
- **`game.ball_pos`**: game.ball_pos(p): the place of player p's ball: three numbers x, y, z. Nothing when the player isn't in this level.
- **`game.ball_type`**: game.ball_type(p): the kind of player p's ball, as the game numbers it: 1 rubber, 2 bowling, 8 bearing, 64 crystal and the others. Nothing when the player isn't in this level.
- **`game.garibs`**: game.garibs(p): player p's garibs. Nothing when the player isn't in this level.
- **`game.health`**: game.health(p): player p's health. Nothing when the player isn't in this level.
- **`game.lives`**: game.lives(p): player p's lives. Nothing when the player isn't in this level.
- **`game.level_garibs`**: game.level_garibs(): the garibs that the level holds, as the game's own count shows them after the slash. A Forge edit that adds or deletes a garib changes it.
- **`game.enemy_count`**: game.enemy_count(): the number of the level's enemies, alive or not.
- **`game.enemy`**: game.enemy(k): enemy k's place, its kind and whether it is alive: x, y, z, kind, true or false. Nothing for no enemy k. The game checks k on every call.
- **`game.hud_text`**: game.hud_text(p, x, y, text, color, size): a line of text on player p's screen, or every player's with -1. x and y are its middle, in the screen's 320 by 240 points. The color is 0xRRGGBB, white by default, and the size 1 to 3, 1 by default. The text is cut to 40 characters of plain ASCII. It stays until game.hud_clear. Gives false when the screens already hold 32 items.
- **`game.hud_box`**: game.hud_box(p, x, y, w, h, color, alpha): a box on player p's screen, or every player's with -1, with its middle at x, y and its size w by h, in the screen's points. The color is 0xRRGGBB, black by default, and alpha 0 to 255, 160 by default. It stays until game.hud_clear. Gives false when the screens already hold 32 items.
- **`game.hud_clear`**: game.hud_clear(): takes every item away. game.hud_clear(p): only those for player p's screen alone.
- **`game.spawn_enemy`**: game.spawn_enemy(kind, x, y, z): a new enemy of that kind, as game.enemy gives kinds. Gives its number, or nothing when the level can't take it.
- **`game.move_enemy`**: game.move_enemy(k, x, y, z): moves enemy k, its path and the box it keeps to. Gives true when it did.
- **`game.remove_enemy`**: game.remove_enemy(k): takes enemy k out of the level, with no death. Gives true when it did.
- **`game.platform_count`**: game.platform_count(): the number of the level's platforms, in the order the level made them.
- **`game.platform`**: game.platform(k): platform k's place and tag: x, y, z, tag. Nothing when it is gone or there is no platform k.
- **`game.move_platform`**: game.move_platform(k, x, y, z): moves platform k, with its path. Gives true when it did.
- **`game.pickup_count`**: game.pickup_count(): the number of the level's pick-ups, those that a script or the Forge made too.
- **`game.pickup`**: game.pickup(k): pick-up k's place, its kind and whether a glove can take it now: x, y, z, kind, true or false. Nothing when there is no pick-up k.
- **`game.remove_pickup`**: game.remove_pickup(k): takes pick-up k out of the level. Gives true when it did.
- **`game.random`** *hook*: game.random(): a number from 0 up to, not including, 1. game.random(n): a whole number from 1 to n. game.random(a, b): a whole number from a to b. Both ends are within 31 bits.
- **`game.hurt`**: game.hurt(p): one point of harm to the player's glove, by the game's own rules. A glove at its last point dies, and on_death follows at the next frame.
- **`game.set_health`**: game.set_health(p, n): the player's health, 1 to 3.
- **`game.show`**: game.show(p, text): a line of text on player p's screen for three seconds. game.show(p, text, frames): for that many frames, 1 to 1200. An empty text takes the line away. The text is cut to 60 characters, and a character that is not plain printable ASCII becomes a question mark.
- **`game.add_life`**: game.add_life(p): one more life for the player, as an extra life gives it. A player keeps at most 99.
- **`game.spawn_pickup`**: game.spawn_pickup(kind, x, y, z [, frames]): one of the game's pick-ups at a place. Gives true when it's there: false for a kind the level's banks lack, and when the level holds 128 pick-ups.
- **`game.session`** *hook*: game.session(k): the session's value number k, as this game has it: 0 to 15, or one of the players' values, 32 to 47.
- **`game.add_session`**: game.add_session(k, n): asks for n to be added to the session's value number k. The value changes a few frames later, in every level of the session, and on_session tells of it. Returns false when the frame's 8 requests are used up, and in the script's first run, before the game's first frame.
- **`game.option`** *hook*: game.option(n, label, default, min, max[, step[, unit]]): the value of the pack's option n, 0 to 15, as the host set it, or default while it isn't set. The menu reads the label, the range, the step and the unit from the script's text (packopts.c), and the value comes from the network: it is kept within min and max, and on the steps from min, as the menu keeps it.
- **`game.var`** *hook*: game.var(n): the level's puzzle variable number n.
- **`game.set_var`**: game.set_var(n, v): sets it. The level's puzzles see the new value in this frame's step.
- **`game.kill`**: game.kill(p): the player's glove dies now, by the game's own death. Gives true when it died: false for a glove that is dying or coming back already, or that the game holds out of play (edit mode, a cameo, a tip).
- **`game.dying`**: game.dying(p): true while the player's glove dies or comes back at its checkpoint.
- **`game.checkpoint`**: game.checkpoint(p): where the player's glove comes back after a death.
- **`game.to_start`**: game.to_start(p): the player starts the level again: back to its first checkpoint, with the later ones new again.
- **`game.exit_pos`**: game.exit_pos(): where the level's exit is, the one that finishes the level. Nothing for a level without one.
- **`game.lock_exit`**: game.lock_exit(on): while on, the level's exits take no player.
- **`game.set_surface`**: game.set_surface(kind, y): a flat surface over the whole level at height y: "water", "lava", or "none".
- **`game.clone`**: game.clone(k, p, frames): clone k follows player p's path from now on, that many frames behind, 1 to 599: it shows once p has gone on for that long. game.clone(k) takes the clone away.
- **`game.clone_pos`**: game.clone_pos(k): where clone k is, while it shows.
- **`game.garib_count`**: game.garib_count(): the level's ordinary garibs, the taken ones too.
- **`game.garib`**: game.garib(k): garib k's place and whether it can be taken now: x, y, z, true or false.
- **`game.tint_garib`**: game.tint_garib(k, color): garib k's color as 0xRRGGBB. 0xFFFFFF is its own.
- **`game.first_person`**: game.first_person(kind): every player sees their own view from their glove's eyes: "always" turns it with the glove, "steady" with the way the glove goes, "off" gives the game's camera back.
- **`game.look`**: game.look(p): the direction of player p's first-person view: the yaw and the pitch in radians. Nothing while the game has none for p. From the first call, each machine sends its view's direction with its input.
- **`game.ball_forms`**: game.ball_forms(mask): the forms R's change may give, a bit for each kind as game.ball_type numbers them: 1 rubber, 2 bowling, 8 bearing, 64 crystal. game.ball_forms() gives the game's own rule back. The other bits are left out.
- **`game.power_ball`**: game.power_ball(on): with true, the game's cheat POWERBALL is on, without its flash and message.
- **`game.boost`**: game.boost(p, speed, jump, ball): player p's boosts, each a percent above the game's own, 0 to 100: a faster glove (walking, running, rolling), a higher jump, and more power in the ball (throws, slaps, bounces). game.boost(p) takes them away.

### Extra game modes: lines, balls and rules

- **`game.line`**: game.line(k, p, q [, color]): line k, 0 to 15, between player p's and player q's gloves. game.line(k) takes it away.
- **`game.tint_ball`**: game.tint_ball(p, color): player p's ball pulses in a color. game.tint_ball(p) takes the color away.
- **`game.keep_ball`**: game.keep_ball(on): while on, no glove lets go of its ball by its own move.
- **`game.checkpoints`**: game.checkpoints(on): with false, the level's checkpoints take no touch.
- **`game.pause_row`**: game.pause_row(name, on): with false, every player's pause menu hides the row "checkpoint" (Checkpoint) or "hub" (Back to the hub), and the game takes no such choice.
- **`game.push`**: game.push(p, x, y, z): adds a speed to player p's glove, each part from -200 to 200.
- **`game.has_ball`**: game.has_ball(p): true while player p's glove holds its ball, bounces it or walks on it.
- **`game.take_life`**: game.take_life(p): one life fewer for player p, down to 0. Gives true when a life was taken.
- **`game.ball_text`**: game.ball_text(p, text): a short text over player p's ball, for every player in the level to see, for 10 frames. game.ball_text(p, text, frames): for that many frames, 1 to 1200. An empty text takes it away. The text is cut to 8 characters, and a character that is not plain printable ASCII becomes a question mark.
- **`game.ball_place`**: game.ball_place(p, x, y, z): puts player p's free ball at a place, at rest. Each coordinate is from -100000 to 100000. Gives true when it did: false for a ball that a glove holds or walks on, and for one the game holds out of play.
- **`game.ball_push`**: game.ball_push(p, x, y, z): adds a speed to player p's free ball, each part from -200 to 200. Gives true when it did: false for a ball that a glove holds or walks on, and for one the game holds out of play.
- **`game.ball_speed`**: game.ball_speed(p): the speed of player p's ball: three numbers x, y, z, in the game's units a frame. Nothing when the player isn't in this level.
- **`game.camera`**: game.camera(p, x, y, z, ax, ay, az): player p's camera is at the place x, y, z and looks at the place ax, ay, az, until the script moves it or lets go. game.camera(p) gives the game's own camera back. Each coordinate is from -100000 to 100000.
- **`game.turn`**: game.turn(p, angle): turns player p's glove to an angle around the upright axis, in radians, from -1000 to 1000. At 0 the glove faces along z, and the angle grows toward x. Gives true when it did.

### Hide-and-seek modes

- **`game.seed`**: game.seed(): the session's seed, a whole number from 0 to 4294967295, the same on every machine.
- **`game.freeze`**: game.freeze(p, on): while on, player p's stick and buttons do nothing in the game.
- **`game.blind`**: game.blind(p, on): while on, player p's screen is black.
- **`game.hide_names`**: game.hide_names(on): while on, no machine shows the name tags or the levels of the player list.
- **`game.watch`**: game.watch(p, q): player p watches player q. game.watch(p) ends it.
- **`game.props`**: game.props(): how many objects a hider may look like in this level.
- **`game.prop_name`**: game.prop_name(k): prop k's name, or nothing when there's no prop k.
- **`game.disguise`**: game.disguise(p, k): player p looks like prop k. game.disguise(p) gives them their own look back.
- **`game.buttons`**: game.buttons(p): the buttons player p held in the frame before this one, as a number with a bit for each.
- **`game.stick`**: game.stick(p): the stick player p held in the frame before this one: two whole numbers x and y, each from -80 to 80. Right and up are positive. A frozen player's stick counts here. Nothing when the player isn't in this level.
- **`game.board`**: game.board(line, text): line 1 to 8 of the score board that every player of the level sees. The text is cut to 40 characters. An empty text takes the line away.
- **`game.legend`**: game.legend(line, text): line 1 to 6 of a legend of controls, in the lower right corner of the players who see it. The text is cut to 24 characters. An empty text takes the line away.
- **`game.legend_show`**: game.legend_show(p, on): shows the legend to player p, or takes it away.
- **`game.prop_pos`**: game.prop_pos(p): where player p's prop is, while p looks like a prop: the glove's place raised by the prop's height.
- **`game.call_out`**: game.call_out(p): player p's prop calls out with Glover's voice, heard near the prop.

### The map's scale, Chaos and the other extra modes

- **`game.scale`**: game.scale(): the level's scale in hundredths, as the map scaler has it: three whole numbers x, y, z.
- **`game.gravity`**: game.gravity(percent): the level's gravity in percent of its own: 25, 50, 100, 200 or 400.
- **`game.enemy_speed`**: game.enemy_speed(kind): how often the enemies run in each frame. The names are in g64chaos.h's order.
- **`game.spell`**: game.spell(p, kind, frames): one of the game's spells for player p, 1 to 30000 frames, or 0 to end it now. Gives true when it began now.
- **`game.move_scale`**: game.move_scale(speed, jump, ball): every glove's moves in percent of the game's own. game.move_scale() gives them back.
- **`game.no_hurt`**: game.no_hurt(on): while on, nothing hurts a glove. A fall still kills it.
- **`game.cheat_effect`**: game.cheat_effect(kind, on): BIG BALL, FISH EYE or MAD GARIBS of the game's cheats, for everyone, quietly. Off turns it off only when this call turned it on.
- **`game.input`**: game.input(kind): how every player's controller reaches the game. The names are in g64chaos.h's order.
- **`game.red_light`**: game.red_light(): true while Red Light's light is red.
- **`game.view`**: game.view(kind), game.view("tint", color): what every machine draws. The names are in g64chaos.h's order.
- **`game.set_scale`**: game.set_scale(s) or game.set_scale(x, y, z): asks the host for the session's scale, in hundredths. Every level of the session starts again at it, as the map scaler's /scale does. Gives false in the script's first run.
- **`game.on_ground`**: game.on_ground(p): true while player p's glove stands on something.
- **`game.low_gravity`**: game.low_gravity(on), game.reverse_stick(on), game.slippery(on), game.fast_enemies(on): an effect for the whole level, on or off.
- **`game.reverse_stick`**: game.reverse_stick(on): with true, every player's stick and d-pad point the other way.
- **`game.slippery`**: game.slippery(on): with true, every ground is as slippery as the game's ice. Water, ground that kills and ground that hurts stay as they are. false gives every ground its own slip back.
- **`game.fast_enemies`**: game.fast_enemies(on): with true, the enemies run twice in each frame: they move, turn and attack faster.
- **`game.big_glove`**: game.big_glove(p, frames): the game's Hercules spell for player p, 1 to 30000 frames. Gives true when it began.

### The hunter

- **`game.hunter`**: game.hunter(k, difficulty, x, y, z, wait): hunter k, with a difficulty from 1 to 6, starts at a place and waits there for wait frames, 0 (the default) to 1200. game.hunter(k) takes it away.
- **`game.hunter_pos`**: game.hunter_pos(k): where hunter k is, while it is there.
- **`game.hunter_target`**: game.hunter_target(k): the player hunter k chases.
- **`game.hunter_touch`**: game.hunter_touch(k): the player in play whose glove touches hunter k now.
- **`game.set_out`**: game.set_out(p, out): with true, player p is out: the game takes no input from them, the hunters don't chase them, and their glove is gray.
- **`game.out`**: game.out(p): true while player p is out.
- **`game.set_fog`**: game.set_fog(near, far, color): fog from near to far, 0 to 1000 as the game counts them, in a color 0xRRGGBB. game.set_fog() gives the level its own fog back.
- **`game.ground`**: game.ground(x, y, z): the height of the ground under a place, or nothing with no ground under it.

### Basketball

- **`game.hoops`**: game.hoops(on, teamSize, minutes, difficulty, powerups, style, fouls): with true, the match runs in the canvas with these settings: 1 to 4 places a team (3), a game of 1 to 10 minutes (3), bots 1 easy to 3 hard (2), power-ups on or off (on), the style 0 arcade or 1 sim (0), and the sim's fouls on or off (on). In the sim, minutes is a quarter's length, 1 to 5, and there are no power-ups. The same values every frame change nothing. With false the match stops.
- **`game.hoops_score`**: game.hoops_score(team): the team's points.
- **`game.hoops_clock`**: game.hoops_clock(): the frames left in the game.
- **`game.hoops_shot_clock`**: game.hoops_shot_clock(): the frames left on the shot clock.
- **`game.hoops_phase`**: game.hoops_phase(): 0 off, 1 tip-off, 2 play, 3 after a basket, 4 game over, 5 play in overtime, 6 free throws and 7 a break between periods (the sim).
- **`game.hoops_team`**: game.hoops_team(p): player p's team, 0 or 1, or -1 for a player on no team.
- **`game.hoops_event`**: game.hoops_event(): the latest event's kind, player (-1 for a bot), team, value and frame. Kind 0 is none.
- **`game.hoops_has_ball`**: game.hoops_has_ball(p): true while player p holds the match ball.
- **`game.hoops_period`**: game.hoops_period(): the sim's period, 1 to 4, then 5 and up for the overtimes; 0 in the arcade or off.
- **`game.hoops_fouls`**: game.hoops_fouls(team): the team's fouls in this period (the sim).

### Pod racing

- **`game.pod_auto`**: game.pod_auto(seconds): the results board counts this many seconds down from the race's end, 0 to 120; 0 for no count.
- **`game.pod_over`**: game.pod_over(): true once the seconds of game.pod_auto have passed since the race's end.
- **`game.pod_next`**: game.pod_next(level): asks the host to send every player to the level, 0 to 39. The players move a few frames later. Gives false in the script's first run.
- **`game.pod`**: game.pod(on, laps, bots, difficulty): with true, the race runs in this level, with 1 to 9 laps (3), 0 to 15 computer racers (0) of difficulty 1 to 4 (2). With false it stops, and the gloves come back where their pods are.
- **`game.pod_phase`**: game.pod_phase(): 0 off, 1 the gloves are parked, 2 the countdown, 3 the race, 4 its end, 5 the racer select.
- **`game.pod_line`**: game.pod_line(points, loop): the racing line, as x, y, z and half width for each point, 2 to 256 points. loop is true for a lap track (the default). A race takes the line before its grid; later calls change nothing.
- **`game.pod_decks`**: game.pod_decks(decks): the track's bridges and ramps, 7 numbers each: both ends' x, y, z, then the half width. 0 to 48 decks. A race takes them before its grid; later calls change nothing.
- **`game.pod_road`**: game.pod_road(on): the next racing line is a road. The race's floor and walls are the line's, not the level's. A line is a road only when each point is within 30000 of 0 on each axis and has a half width of 60 to 1000. Call it before game.pod_line.
- **`game.pod_cuts`**: game.pod_cuts(cuts): the track's shortcuts, 3 numbers each: the line's point where one leaves the line and the point where it comes back (counted from 0, whole numbers), then its half width. 0 to 8 shortcuts. A race takes them after the line and before its grid; later calls change nothing.
- **`game.pod_pick`**: game.pod_pick(seconds, open): the racer select before the next grid, 0 to 60 seconds (0 for none). open is the racers that may be picked, as bits of the roster's 24 (0 or left out for the roster's open racers).
- **`game.pod_racer`**: game.pod_racer(player, racer, bonus): fixes a player's racer (0 to 23, or -1 for none) for the next grid. bonus is left out or a table of 7 numbers, each stat's bonus from the parts, 0 to 60 (the roster's order: top speed, acceleration, turning, traction, air brake, cooling, repair). The racer select skips that player.
- **`game.pod_mode`**: game.pod_mode(mode): the next race's mode: 0 the race, 1 Garib Dash, 2 Ball Run, 3 Last Glove, 4 a watched race of 16 computer racers.
- **`game.pod_parts`**: game.pod_parts(cap): the highest grade, 1 to 6, at which a part of a player's pick from the session counts. 1 makes every pick's parts stock; 6 counts them as they are.
- **`game.pod_cheats`**: game.pod_cheats(bits): the players' cheats, 0 to 31. 1 engines that take no wear, 2 boost without heat, 4 the autopilot, 8 big pilots, 16 the racing line drawn ahead.
- **`game.pod_mirror`**: game.pod_mirror(on): true mirrors the track.
- **`game.pod_bag`**: game.pod_bag(on): true hides a garib bag off the line in the next race.

### The calls' version

This game has version 2 of the calls. A pack names the version it was made for with `api=` in its `pack.txt`, and a game with a lower version refuses the pack. Version 1 is every call that is not listed here.

- Version 2: `game.ball_place`, `game.ball_push`, `game.ball_speed`, `game.camera`, `game.turn`, `game.stick`, `game.look`.

### Lua's own math

`math.sin` and `math.cos` are the game's own, the same on every machine. The other calls of `math` that are left out are listed below.

## Functions a script defines

The game calls these when the script has them:

- `on_action`
- `on_ball`
- `on_checkpoint`
- `on_death`
- `on_enemy_death`
- `on_enemy_spawn`
- `on_exit`
- `on_frame`
- `on_garib`
- `on_join`
- `on_leave`
- `on_pickup`
- `on_puzzle`
- `on_session`
- `on_start`

The names that `on_action` gives: `jump`, `double_jump`, `throw`, `slap`, `air_slap`, `bounce`, `slam`, `lob`, `catch`, `cartwheel`, `climb`, `spell`, `frog_jump`.

The hooks, which run inside the game's step and may stop or change an action: `before_death`, `before_exit`, `before_hurt`, `before_pickup`.

## Left out of Lua's libraries

- The basic functions: `collectgarbage`, `dofile`, `load`, `loadfile`, `print`, `tostring`, `warn`.
- `math`: `random`, `randomseed`, `tan`, `asin`, `acos`, `atan`, `exp`, `log`.
- `string`: `dump`, `pack`, `unpack`, `packsize`, `match`, `gmatch`, `gsub`.
- `table.move`.

## Limits

- Scripts in one game: 4, one for each pack of the session. Each gets an equal share of the limits below.
- Work in one frame's call: 2000000 units. In the hooks of one frame: 1000000. In the first run: 50000000.
- A call of a function costs 50 units, and a step of Lua 1.
- Memory: 2097152 bytes.
- Events a script hears of in one frame: 64.
- Requests to add to the session's values in one frame: 8.
- Items on the screens: 32, each text up to 40 characters.
