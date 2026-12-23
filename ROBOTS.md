# Guide for agents

Glovebox-360 builds the Glover Forge: an in-game, third-person level editor for Glover (N64, USA, NGVE), modeled on
Halo: Reach's Forge. Read this file first.

The repository holds two programs:

| Folder | What it is | Its own rules |
| --- | --- | --- |
| `g64coopdx/` | g64coopdx, with its copy of weemitt in `g64coopdx/weemitt/`. This folder is g64coopdx's home now. The copy is the only weemitt: the [standalone weemitt](https://github.com/Eddie-Lack/weemitt) is archived, and `g64coopdx/weemitt/SOURCE` names its last commit. The [standalone repository](https://github.com/Eddie-Lack/g64coopdx) is no longer worked on: everything in it up to its commit 5cf0ca4 is here | `g64coopdx/ROBOTS.md` (and `g64coopdx/weemitt/ROBOTS.md` below it) |
| `glovebox/` | A copy of [Glovebox](https://github.com/Eddie-Lack/Glovebox), which stays its own repository | `glovebox/ROBOTS.md` |

`SOURCE` names the commit each folder started from. The first commit holds them unchanged.

## Rules

- **Inside a folder, its own ROBOTS.md applies.** The rules below add to them.
- **Never commit a ROM** or anything made from it: levels, banks, textures, sounds, memory dumps, savestates,
  recordings that hold memory, save files. The program reads the player's own ROM.
- **Never use leaked original source code**, the N64 SDK's source, or code from other ports or editors. The owner's
  projects (weemitt, gloveworld, Glovebox, g64coopdx) may be used.
- **The Forge lives in g64coopdx's game.** Game changes go in `g64coopdx/weemitt/`; online and session code in
  `g64coopdx/src/`. Glovebox changes (reading and writing what the Forge makes) go in `glovebox/`.
- **With the Forge off, the game plays as before.** `make regress` in `g64coopdx/` must show 0 differences. Its
  baseline is the commit named by `BASELINE_REF` in `g64coopdx/weemitt/tools/regress.py`: today the commit that
  made the camera and projection math follow the ROM's.
- **Every edit is a session event at a frame,** also with one player. The online game stays exact: two machines with
  the same inputs and edits give the same state hash every frame, on Linux and Windows.
- **Keep each change to a folder in its own commits,** with a message that names the folder (`g64coopdx: `,
  `glovebox: `). Changes to `glovebox/` are ported back to Glovebox later: `git diff <first commit>..HEAD --
  glovebox/` gives them as one patch. Changes to `g64coopdx/` stay here.
- **UI text:** labels and icons only. No tooltips, no hint lines and no advice in messages. List every new string in
  the pull request.
  Two exceptions, the owner's choice: an Archipelago run shows an arriving item's name and its sender's name for a
  few seconds. The practice menu keeps the practice ROM's help line, hints and messages.

## Writing

These rules apply to documentation, code comments, commit and pull request messages, and replies to the owner. They
also apply to subagents. Instructions to a subagent must not conflict with them, unless the owner says otherwise.

- No instructional prose.
- Write precisely in clear, complete sentences. Keep text concise and proportional to the task.
- Don't add eyebrow headers or kickers.
- Write for the end user, not for a reviewer.
- Stay focused. Avoid filler, repetition, over-the-top detail and tangents nobody asked for. Once a fact is stated,
  don't restate it for effect. Don't editorialize. Don't note whether something is local-only unless asked.
- Use ISO 24495-1:2023 plain language over dense technical jargon: short sentences, one idea per sentence, terms
  defined on first use. American English.
- When reporting your own mistake, give the cause and the fix in one sentence each. No apology, no framing, no
  post-mortem.
- No em dashes. No cataphoric teasers such as "Here's the thing" or "But there's a catch".
- Don't end a sentence with a purpose clause that explains why the preceding detail matters, such as "so that X
  instead of Y". No trailing elaboration. State the fact and stop.
- Write the way people speak when helping a friend. When a button, setting or step has no effect, use a negative
  contraction with an any- word ("doesn't change anything"), not an affirmative verb with a no- word ("changes
  nothing").
- No AI model names.
- No links to an AI session in commits, descriptions, comments or files.
- No `Co-Authored-By` lines in commits or pull requests.
- A Thanks section doesn't list projects that are also by the owner.
- Don't write UI strings unless absolutely necessary.
- Don't add hints to the UI.

## Archipelago

g64coopdx gets an Archipelago mode in Single Player. Archipelago is a multiworld randomizer (archipelago.gg).

- **Do not use the other Glover world.** An Archipelago world for Glover already exists, and its developer has asked
  for no AI involvement. Do not read, search for, fetch, quote or reuse that project in any form: its APWorld, its
  client, its docs, its item or location lists, or its repository. Do not contact its developer. Build from
  Archipelago's own public documentation and code (MIT), gloveworld, the game's code in `g64coopdx/weemitt/`, and
  tests in the game. Other games' APWorlds may be studied for design only. Write your own code.

## Builds for playtesting

`.github/workflows/forge.yml` builds the online program with the Forge for Windows and Linux on every push. A run
started by hand with a version (such as `v0.1.0`) publishes a pre-release. The owner playtests the Windows build.

Before a release, write `docs/releases/VERSION.md` (such as `docs/releases/v0.9.1.md`). It is the release's description:
a short list of what is new, the downloads, and a link to the wiki (https://github.com/Eddie-Lack/g64coopdx/wiki). The run fails
without it.

## Everyday work

```sh
cd g64coopdx && make client          # the online program with the Forge (weemitt/build/studio64/weemitt-studio)
cd g64coopdx && make test regress    # the tests without a ROM, then the logic against the baseline
cd glovebox && cargo test --workspace
```
