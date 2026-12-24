/* The online game's audible sound: the real sound player, in a second copy of the game's library built with it
 * (weemitt's make lib64-sound or lib-windows64-sound, shipped as g64coopdx-sound.so or g64coopdx-sound.dll next to the
 * program), and an SDL audio device. The library's own game never runs; only its sound player does, on the clock that
 * soundout_tick gives it. Its memory is apart from the online game's, so nothing it does reaches the game's state.
 * The reader (sound.h) tells it what to play through soundout_backend. Without the library or a device there's no
 * sound, and the game plays on. */
#ifndef G64_SOUNDOUT_H
#define G64_SOUNDOUT_H

#include "sound.h"
#include "podsound.h"
#include "soundswap.h"

/* Loads the library and opens the device. rom is the player's ROM. Returns 0, or -1 when there's no sound. */
int soundout_open(const unsigned char *rom, unsigned long romSize);
void soundout_close(void);
/* Why there's no sound, for the Audio window: empty while the sound plays, or before the first open. */
const char *soundout_problem(void);
/* The backend for the reader, or NULL when there's no sound. */
const g64_sound_backend *soundout_backend(void);
/* Once per window frame: runs the player ahead of the device. */
void soundout_tick(void);
/* The delay from a sound's request to the device: on 1, short (about 45 ms, solo's), else long (about 200 ms, the
 * online game's and the start screen's). soundout_delay_ms gives it, the device's buffer included. */
void soundout_short(int on);
int soundout_delay_ms(void);
/* The device's calls that found no sound ready since the device opened. */
unsigned soundout_underruns(void);
/* The player's own volumes, in percent: the master volume of the device, and the songs and the effects. */
void soundout_volumes(int master, int music, int effects);
/* The start screen's music: the game's menu theme (its song G64_MENU_SONG) as the game plays it, or none. Any other
 * song stops. The values are the ones settings.ini keeps (menu_music); 0, once a remix, reads as G64_MENU_ORIGINAL. */
enum { G64_MENU_ORIGINAL = 1, G64_MENU_OFF = 2 };
#define G64_MENU_SONG 60 /* the game's TITLE2_TRACK, which its title menu plays */
void soundout_menu_music(int mode);
/* Stops every effect and song, and sets the game's master volumes to full: a game has ended. */
void soundout_stop_all(void);
/* The basketball mode's arena sound (crowdsound.h), on this machine only. running and level (0 to 1000) set the
 * crowd's murmur; with running 0 it all fades out. soundout_crowd_event starts a cheer, a horn or a cancel (kind is
 * G64_CROWD_*), from the fans of side -1 (RED), 1 (BLUE) or 0 (both). Its volume follows the effects volume. */
/* The crossfade between songs, for Non-stop: with on, a new song rises over a second and a half while the old one
 * falls. */
void soundout_crossfade(int on);
void soundout_crowd(int running, int level);
void soundout_crowd_event(int kind, int side);
/* The Deluxe pause menu's slot machine (slotsound.h), on this machine only: how many reels spin, and a start of one
 * of its kinds (G64_SLOTSND_*). Its volume follows the effects volume. */
void soundout_slots(int spin);
void soundout_slots_event(int kind, int arg);
/* Glod's race sound (podsound.h), on this machine only: what plays, and a start of one of its kinds. */
void soundout_pod(const g64_podsnd_mix *m);
/* Swap packs' sounds (soundswap.h): the table takes the place of the one before, which is freed. NULL for none.
 * Each effect and song with a swap plays the swap's sound, on this machine only. */
void soundout_swaps(g64_snd_swaps *t);
void soundout_pod_event(int kind);

#endif
