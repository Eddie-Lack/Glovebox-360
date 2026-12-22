# Hosting and joining

_Back to the [guide](README.md)_

2 to 16 players play together over the internet or a local network

Nobody forwards a port. Every player connects out to the relay, the project's own server, and it passes the game on inside the room.

## Everyone needs the same version!

The host refuses a player with another build. That player sees "the host has another version".

Download the same release as the host. Everyone plays on the normal download, or everyone on the `-mods` one.

Everyone also needs the same ROM

## Host a game

1. `MULTIPLAYER`, then `HOST GAME`
2. Set the bars (below)
3. Press `START`
4. The screen shows a room code, such as `F3J7WZ`. Press `COPY CODE` and send it to your friends
5. The game starts when you press `START NOW`, also with fewer players than `PLAYERS`. The cursor starts on it

Below the code, the screen shows how many players are in

A full room waits for `START NOW` too. Change the game while your friends wait (below)

You're player 1

### The bars on HOST GAME

| Bar | What it does |
| --- | --- |
| `PLAYERS` | The most players the game takes |
| `LEVEL` | The level everyone starts in. It starts at `HUB 1` |
| `PACK` | A pack: a custom level or a game mode, or `NONE` |
| `START` | Hosts the game |
| `SOLO` | Below `START`: plays the chosen pack alone, at once, in its level |
| `BALL CONTROLS` | Easy (the default) or `NORMAL`, the game's own. Every player gets the host's choice |
| `BALLS` | Each glove takes only its own ball, or shared |
| `WORLDS` | One world at a time (the default), or any |
| `LISTED` | `YES` puts the game on the list of open games |
| `TITLE` | Shows while `LISTED` is `YES`: the game's name on the list, up to 32 letters |
| `CUSTOM` | Gravity, speeds, balls and more for everyone. `DEFAULT` or `CHANGED`. See _[Custom](Custom.md)_ |

The screen keeps your choices for next time

`HOST GAME` has more bars than the screen shows at once. Scroll down.

### Change the game while you wait

On `HOSTING`, below `CANCEL`: `LEVEL`, `PACK`, `OPTIONS` (when the pack has some), `BALL CONTROLS`, `BALLS`, `WORLDS` and `CUSTOM`

Change them with your friends in the room. Nobody has to leave

- This works before the first game, and after `Back to the lobby`
- `PACK` skips packs that hold a level of the game
- Your friends get the new pack once you stop on it for a moment, or leave the bar, or press `START NOW`
- A new pack: each player without it is asked on `JOINING`. The next game starts without a player who's still downloading. They come in once they have it
- Only `START NOW` starts, also when the room is full
- `CUSTOM` opens the `CUSTOM` page. `B` goes back
- `START NOW` starts with your latest choices

### LEVEL

Left and Right step through the hub's stages and the game's levels, by name

Every player starts there, and a player who joins later comes into it

### PACK

Left and Right step through every pack the game finds

- A custom level shows when you go into the level it takes the place of
- `START` with a pack starts in the `LEVEL` bar's level. Set `LEVEL` to the pack's level to start everyone in it
- Some game modes set `LEVEL` to Atlantis 1 when you choose them. You can change it after
- A pack that doesn't load says why, and isn't chosen
- A pack's name in orange holds game data from your ROM. `START` is gray: play it with `SOLO`

See _[Game modes](Game-modes.md)_ for the packs that come with the game

### BALLS

With shared balls, the balls belong to no one

- Touch another player's free ball and it's yours. That player gets the ball you left, where it lies
- Stand under a ball that someone flipped or threw and you catch it in the air. Then throw it, slap it, bounce it or roll on it as your own
- Holding a ball? You can't take another one
- Power-up balls stay with their player

Either way, a lost ball kills the player it first belonged to, whoever has it

### WORLDS

With one world at a time, the session is in one world

When a player goes through a portal to a world, the hub's portals to the other worlds shut for everyone. They open again when every player is back in the hub.

The portal to the world the others are in stays open

## Join a game

1. `MULTIPLAYER`, then `JOIN GAME`
2. Type the code on the `CODE` bar. `Ctrl`+`V` pastes it
3. Press `JOIN`

A room code has no I, O, 0 or 1. The `CODE` bar skips them.

While you wait on `JOINING`, the `PLAYERS` panel lists who's in, the host first

The `NEXT GAME` panel shows the host's choices: the level, the pack, the ball rules, and each custom option that's changed

### The list of open games

Listed games show on `JOIN GAME`, below the code, by their host's title. Press one to join. No code needed.

- The panel shows the chosen game's `PLAYERS` (in, and wanted), whether it has `STARTED`, and its `PING`
- The ping is the time in milliseconds a message takes to the host and back
- `NO GAMES`: nobody has listed a game
- `OFFLINE`: the list can't be reached
- You only see games of the same version as yours

### Join a game that has started

You can join while the game has a free place

- You come into the level the game started in. If it started in the hub, you come into the hub stage where the others are
- The picture waits a moment while your game catches up. It takes longer the longer the level has run

A player who leaves frees their place

## Invite more players

Anyone can find the room code in a game: `Esc`, `Online game`, `Players`, with `Copy`

## Packs from the host

When the host plays a pack you don't have, the start screen shows its name and size, and asks: `DOWNLOAD AND PLAY` or `LEAVE`

Nothing downloads before you say yes. If you say no, you leave the game.

- A pack with models also shows the size of its models. They can be up to 4 MB
- Over the internet, 1 MB often takes about 13 seconds. On a home network, about 5 seconds
- It takes longer when several players download at once
- The host keeps your place while you download: 5 minutes, or up to about 12.5 minutes for a large pack
- The game keeps the pack in `packs` in your own folder. Next time it asks, then uses the kept copy

### Take a pack only from a host you trust!

The game checks a downloaded pack before it uses it, but the check can't catch everything

### Some packs never travel

A pack that holds a level from the ROM is never sent, such as a Forge save of one of the game's levels

The host's log says why a pack wasn't sent. A player then needs the pack's folder.

## The relay

An address can have at most 4 open games at the relay. A fifth gets "your address has 4 open games".

### "No answer from the relay"?

Open _[the lobby's info page](https://g64coopdx-lobby.fly.dev/v1/info)_ in a browser

A line such as `"relay":{"port":27065,"rooms":1,"players":2}` means the relay runs

If the page opens but the game still can't reach the relay, your firewall or network blocks UDP. Allow the program through the firewall, or try another network.

## A removed player

The host has `Remove` beside each player in `Esc`, `Online game`, `Players`. It asks once more first.

The removed player's picture stops with the reason. `Start` takes them back to the start screen. Their address can't come back to that game, and neither can anyone else at that address.

## When the host leaves

The game ends. Each player's picture stops with the reason in it, until they leave the online game. `Start` leaves it too

---

_[← Controls](Controls.md)_ · _[Contents](README.md)_ · _[Playing together →](Playing-together.md)_
