# Glover PC setup

## What you need

- g64coopdx, the PC program, for Windows or Linux. Its downloads are the releases of
  https://github.com/Eddie-Lack/Glovebox-360, and its guide is https://github.com/Eddie-Lack/g64coopdx/wiki.
- Your own Glover ROM (N64, USA). The program asks for it the first time it starts.
- Archipelago, with `glover_pc.apworld` in its `custom_worlds` folder.

## Make a game

1. Put a yaml file for Glover PC in Archipelago's `Players` folder. The options page of the Archipelago launcher
   makes one.
2. Generate the game and host it, or have someone host it.

## Play

1. Start g64coopdx and open SINGLEPLAYER, then ARCHIPELAGO.
2. Type the server's address with its port, your slot's name and the password, if there is one. The room's page
   shows the address and port. Capitals count in the slot's name.
3. Connect. The game starts at the hub, in its own file AP, at Normal.

Archipelago's Text Client can join the same slot beside the game, for hints and chat.

## When CONNECT fails

The page shows a reason under CONNECT.

- BAD ADDRESS: the address has no port, or a character an address can't have.
- NO SERVER: nothing answers at that address and port.
- SECURE CONNECTION FAILED: the server's certificate was not accepted.
- NO SUCH SLOT: the room has no slot with that name. Check its capitals.
- WRONG PASSWORD: the room has a password, and this is not it.
- SLOT IS NOT GLOVER PC: the slot belongs to another game.
- WRONG VERSION: the server and the program don't fit each other.
- SAVE DAMAGED: the run's save could not be read. Move its two files out of the `archipelago` folder.
- SERVER ERROR: the server gave an answer the program does not know.

The program keeps an Archipelago save for each game and slot. It does not touch your other saves.
