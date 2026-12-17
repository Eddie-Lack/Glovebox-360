/* g64coopdx: playing alone from the start screen (g64models.h). The game starts as the console does: the logos, the
   fly-through, the title menu, and the attract demos when the player waits there. SINGLEPLAYER's SKIP TITLE option
   (G64SoloBoot) starts it at the file select instead, with no title menu before it.

   The save's second file may be CHOSIS, a complete game: every level done, every garib, every crystal in the cave.
   It's the only file whose name has more than 3 letters. The save keeps 3 letters of a name: the file holds CHO, and
   the file select draws the whole name (G64SlotName).

   Solo keeps its save in a file of its own, eeprom-solo.bin in the program's folder (platform.c, load_solo_save).
   The game writes it as it writes its EEPROM. CHOSIS is an option (SINGLEPLAYER's OPTIONS, G64SoloChosis), off by
   default. With it on, an empty second file becomes CHOSIS at each start, and a CHOSIS file is made complete again. A
   second file with the player's own game is never changed. Online, the save stays in memory.

   With the skip, solo has no title menu after the start either. When the game would show it again (B on the file
   select, or a quit from the game's pause menu), solo goes back to the start screen (G64SoloBack). With the boot, the
   title menu is the game's own, and the player leaves with the Esc menu's Leave. */
PORT_C_BEGIN
#include "common.h"
#include "libc.h"
#include "save.h"
#include "enums.h"
#include "game.h"
#include "g64players.h"
#include "g64models.h"
#include "g64ap.h"

extern SaveSlot blankSlot;
extern s32 curSoundFXVol;
extern s32 curSoundMUSVol;
extern s16 currentSaveSlot;
extern s16 musVol;
extern s16 sfxVol;
void MusSetMasterVolume(s32 flags, s32 volume);

static s32 soloSave;
/* SINGLEPLAYER's CHOSIS option (G64SoloChosis). */
static s32 soloChosis;
static s32 soloSkip;
static s32 soloArrived;
/* The title menu came back after the start (G64SoloBack). */
static s32 soloBack;
/* The file that Singleplayer's CONTINUE goes on with, or -1 (G64SoloContinue). */
static s32 soloContinue = -1;
/* CONTINUE's presses: 0 before the first, 1 between them, with the ticks since the first. */
static s32 continueStep, continueTicks;
/* Singleplayer's NEW GAME: the file select's NEW GAME is still to be pressed (G64SoloNewGame). */
static s32 soloNew;

#define CHOSIS_SLOT 1
/* Five bits a world for the six worlds: three levels, the boss and the bonus level. */
#define ALL_LEVELS 0x3FFFFFFF

void G64SoloStart(void) {
    soloSave = 1;
    soloSkip = 0;
    soloArrived = 0;
    soloBack = 0;
    soloContinue = -1;
    continueStep = 0;
    soloNew = 0;
}

/* After G64SoloStart: 1 shows the console's boot (the default), 0 goes straight to the file select. */
void G64SoloBoot(s32 on) {
    soloSkip = on == 0;
}

/* 1 when solo goes straight to the file select (G64SoloBoot), until it has arrived there. */
s32 G64SoloSkips(void) {
    return soloSkip;
}

/* Singleplayer's NEW GAME: as soon as the file select takes input, it presses the file select's NEW GAME for the
   player (G64SoloNewGameNow). The game then puts the glove on the first empty file. The player picks the file and
   types the name. */
void G64SoloNewGame(void) {
    soloNew = 1;
}

/* SlotSelRun, in a tick of its own step, before it reads the player's press: 1 once, when NEW GAME is pressed now. */
s32 G64SoloNewGameNow(void) {
    extern s32 inputOK;
    extern s32 fadeDone;
    if (!soloNew || !soloSave || !inputOK || !fadeDone) {
        return 0;
    }
    soloNew = 0;
    return 1;
}

/* Singleplayer's CONTINUE: solo goes on with file slot at once. The file select comes up, and as soon as it takes
   input it picks the file as the player would with its first row and A (G64SoloContinueNow). */
void G64SoloContinue(s32 slot) {
    soloContinue = slot >= 0 && slot < 6 ? slot : -1;
    continueStep = 0;
}

/* SlotSelRun, in a tick of its own step, before it reads the player's press: what CONTINUE presses now. First A on
   the file select's first row (spot is the chosen row, 1 for CONTINUE): G64_SOLO_PRESS. The game then chooses among
   the files. A few frames later the file and A: its number. An empty file is not picked: the file select then stays
   for the player. -1 for nothing. */
#define CONTINUE_WAIT 10

s32 G64SoloContinueNow(s32 spot) {
    s32 slot = soloContinue;
    extern s32 inputOK;
    extern s32 fadeDone;
    if (slot < 0 || !soloSave || !inputOK || !fadeDone) {
        return -1;
    }
    if (saveSlot[slot].name[0] == 13) {
        soloContinue = -1;
        return -1;
    }
    if (continueStep == 0) {
        if (spot != 1) {
            soloContinue = -1;
            return -1;
        }
        continueStep = 1;
        continueTicks = 0;
        return G64_SOLO_PRESS;
    }
    if (spot != 0 || ++continueTicks < CONTINUE_WAIT) {
        return -1;
    }
    continueStep = 0;
    soloContinue = -1;
    return slot;
}

/* The file that solo plays now, 0 to 5, or -1 outside a game (the file select, the title, the demo). The program
   keeps it as the file that CONTINUE goes on with. */
s32 G64SoloSlot(void) {
    s32 GameBeingPlayed(void);
    if (!soloSave || currentSaveSlot < 0 || currentSaveSlot > 5 || !GameBeingPlayed()) {
        return -1;
    }
    return currentSaveSlot;
}

/* The game's cartridge id: the first 4 bytes of a save file that the game takes as its own (EepromValid). */
void G64SoloCartId(char out[4]) {
    extern PTR32(char) cartID;
    s32 i;
    for (i = 0; i < 4; i++) {
        out[i] = cartID[i];
    }
}

void G64SoloChosis(s32 on) {
    soloChosis = on != 0;
}

/* The file holds CHOSIS: its 3 letters and every level and garib. */
static s32 is_chosis(const SaveSlot *s) {
    return s->name[0] == 'C' && s->name[1] == 'H' && s->name[2] == 'O' && s->levels == ALL_LEVELS &&
           s->allGaribs == ALL_LEVELS;
}

void G64SoloModels(unsigned glove, unsigned ball) {
    g64PlayerColor[0][0] = glove & G64_MODEL_MASK;
    g64PlayerColor[0][1] = ball & G64_MODEL_MASK;
}

/* RunGameInit, after the game has read the save: with the CHOSIS option on, an empty second file, or a CHOSIS file,
   becomes CHOSIS as new. The game writes it to disk with the other files at its next save. A file that the game read
   as damaged is empty by now (CheckCRC). */
void G64SoloFillSave(void) {
    SaveSlot *s = &saveSlot[CHOSIS_SLOT];
    s32 i;
    if (!soloSave) {
        return;
    }
    /* g64coopdx: an Archipelago run's save has one file, AP, at Normal: the bonus levels need it (g64ap.c). The
       game makes it the first time, and CONTINUE goes on with it. CHOSIS is not in this save. */
    if (G64ApOn()) {
        s = &saveSlot[0];
        if (s->name[0] == blankSlot.name[0]) {
            memcpy(s, &blankSlot, sizeof(SaveSlot));
            s->name[0] = 'A';
            s->name[1] = 'P';
            s->name[2] = 0;
            s->unk03 = 0;
            s->difficultyLevel = DIFFICULTY_MEDIUM;
            s->sfxVolume = curSoundFXVol;
            s->musicVolume = curSoundMUSVol;
        }
        return;
    }
    if (!soloChosis || (s->name[0] != blankSlot.name[0] && !is_chosis(s))) {
        return;
    }
    memcpy(s, &blankSlot, sizeof(SaveSlot));
    s->name[0] = 'C';
    s->name[1] = 'H';
    s->name[2] = 'O';
    /* The byte after the name ends it where the file select draws it. */
    s->unk03 = 0;
    s->levels = ALL_LEVELS;
    s->allGaribs = ALL_LEVELS;
    s->score = 250000;
    s->lives = 9;
    s->difficultyLevel = DIFFICULTY_MEDIUM;
    /* The cave has all seven crystals: one for the first visit, and one for each world. */
    s->hubTarget = 7;
    s->hubLevel = 7;
    s->visited = 0;
    for (i = 0; i < PRESENT; i++) {
        if (levelInfo[i].bit >= 0 && levelInfo[i].bit < 32) {
            s->visited |= 1 << levelInfo[i].bit;
        }
    }
    s->sfxVolume = curSoundFXVol;
    s->musicVolume = curSoundMUSVol;
}

/* The name the file select draws for a file. */
const char *G64SlotName(s32 slot) {
    const SaveSlot *s = &saveSlot[slot];
    if (soloSave && slot == CHOSIS_SLOT && is_chosis(s)) {
        return "CHOSIS";
    }
    return (const char *)s->name;
}

/* DrawScreen, at the title menu's start: 1 once, when the game should go to the file select in its place. Each later
   start of the title menu in solo marks the way back to the start screen (G64SoloBack). */
s32 G64SoloSkipTitle(void) {
    if (!soloSkip) {
        if (soloSave && soloArrived) {
            soloBack = 1;
        }
        return 0;
    }
    soloSkip = 0;
    soloArrived = 1;
    /* The logos and the fly-through leave the game's master volumes at 0. The title menu raises them to the player's
       volumes (UpdatePause), and the file select keeps them. Solo skips the title menu: they go where it takes
       them. */
    musVol = (curSoundMUSVol * 0x7FFF) / 160;
    sfxVol = (curSoundFXVol * 0x7FFF) / 160;
    MusSetMasterVolume(2, musVol);
    MusSetMasterVolume(1, sfxVol);
    return 1;
}

/* 1 once the game has gone to the file select in place of the title menu. */
s32 G64SoloArrived(void) {
    return soloArrived;
}

/* What the game shows now, for the log (platform.c): G64_SOLO_SHOWS_. The tests follow the boot with it. */
s32 G64SoloShows(void) {
    extern s32 currentScreen;
    extern s32 autoPlayback;
    if (gameInfo.mode == 1) {
        /* The title menu's screens, as the game numbers them: its START leads to the file select (2), OPTIONS to
           the options (3), and the options' HI SCORES to the high scores (4). */
        switch (currentScreen) {
            case 1: return G64_SOLO_SHOWS_TITLE;
            case 2: return G64_SOLO_SHOWS_FILES;
            case 3: return G64_SOLO_SHOWS_OPTIONS;
            case 4: return G64_SOLO_SHOWS_HISCORES;
            default: return G64_SOLO_SHOWS_MENU;
        }
    }
    if (gameInfo.mode != 4) {
        return G64_SOLO_SHOWS_OTHER;
    }
    if (gameInfo.level == PRESENT) {
        return G64_SOLO_SHOWS_LOGOS;
    }
    if (gameInfo.level == FLYTHRU) {
        return G64_SOLO_SHOWS_FLYTHRU;
    }
    /* A demo plays the level from its recorded keys, in the level select's file (title.c, DemoKeyRun). */
    if (autoPlayback == 2 && currentSaveSlot == 6) {
        return G64_SOLO_SHOWS_DEMO;
    }
    return G64_SOLO_SHOWS_GAME;
}

/* 1 once the game has started its title menu again after solo's start: the player pressed B on the file select, or
   quit a game from the game's pause menu. The program then goes back to the start screen (platform.c). */
s32 G64SoloBack(void) {
    return soloBack;
}

/* Solo's name screen: the keys typed and not yet taken, and the count of the screen's updates (G64SoloType). */
static s32 typed[8], typedCount;
static u32 nameUpdates;

void G64SoloType(int c) {
    if (typedCount < 8) {
        typed[typedCount++] = c;
    }
}

int G64NameTyped(void) {
    s32 c, i;
    nameUpdates++;
    if (typedCount == 0) {
        return 0;
    }
    c = typed[0];
    for (i = 1; i < typedCount; i++) {
        typed[i - 1] = typed[i];
    }
    typedCount--;
    return c;
}

unsigned G64NameScreenOpen(void) {
    return nameUpdates;
}

PORT_C_END
