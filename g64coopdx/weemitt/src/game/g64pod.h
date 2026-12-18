/* g64coopdx: Glod, a pod racing game mode (g64pod.c; the pack Glod in packs-extra/glod of the repository around this
   copy of weemitt). Each player drives a pod: a cockpit pulled by two engines on cables. The physics is in
   g64podphys.h. The design is docs/podrace/plan.md. */
#ifndef G64POD_H
#define G64POD_H

#define G64_POD_MAX 16

/* The race's phases, as a script reads them (game.pod_phase). */
enum {
    G64_POD_OFF,
    G64_POD_WAIT,  /* the gloves are being parked */
    G64_POD_GRID,  /* the countdown */
    G64_POD_RACE,
    G64_POD_DONE
};

/* The script's call. on 0 stops the race: the gloves come back where their pods are. laps is 1 to 9. */
void G64SetPod(s32 on, s32 laps);
s32 G64PodPhase(void);
/* 1 while the race runs in this level. */
s32 G64PodRunning(void);
/* A player's pod: 1 with its place, its facing (fx, fz), its speed and its state, else 0. */
s32 G64PodState(s32 player, f32 *x, f32 *y, f32 *z, f32 *fx, f32 *fz, f32 *speed);
/* A player's pod's engines: heat and wear of each (0 to 100), and 1 for each burning engine in *fire (bits). */
s32 G64PodEngines(s32 player, f32 heat[2], f32 wear[2], s32 *fire);

/* The online game's side, as for basketball (src/rollback/engine_game.c). */
u32 G64PodInput(const u16 *buttons, const s8 *stickX, const s8 *stickY, s32 players);
void G64PodGameInput(s32 player, u16 *buttons, s8 *stickX, s8 *stickY);

/* The view of a player's pod: the chase camera's eye and the point it looks at, behind the pod while the player holds
   C-down. 1 when the player has a pod. It reads the race and changes nothing. */
s32 G64PodView(s32 player, f32 eye[3], f32 look[3]);

/* The game's side: the pods in the world's drawing, the level's end, the hash (0 while no script used the mode). */
void G64PodDraw(void);
void G64PodFree(void);
u32 G64PodHash(void);

/* For tests: the frames raced, the respawns so far, and the hardest wall hit seen; a player's way driven. */
s32 G64PodTestCount(s32 which);
f32 G64PodTestDistance(s32 player);

#endif
