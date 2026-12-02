/* The Forge's side of the game (weemitt/src/game/g64forge.h), for the programs here, which don't use the game's
 * types. */
#ifndef G64_FORGEGAME_H
#define G64_FORGEGAME_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define G64_FORGE_PLATFORM 0
#define G64_FORGE_ENEMY 1
#define G64_FORGE_GARIB 2
#define G64_FORGE_PICKUP 3
#define G64_FORGE_MOVABLE 1
#define G64_FORGE_TURNABLE 2
#define G64_FORGE_PATH 4
#define G64_FORGE_STATIC 8
#define G64_FORGE_PARK_LIFT 1000000.0f

typedef struct {
    uint16_t ref;
    uint8_t kind;
    uint8_t flags;
    int32_t type;
    float anchor[3];
    float draw[3];
    float radius;
    float qy, qw;
    float yaw;
    char name[20];
} G64ForgeObject;

int G64ForgeParked(int player);
int G64ForgeCanPark(int player);
int G64ForgeMove(int player, uint16_t ref, float x, float y, float z);
int G64ForgeTurn(int player, uint16_t ref, float qy, float qw, float yaw);
int G64ForgeObjects(G64ForgeObject *out, int max);
int G64ForgeFind(uint16_t ref, G64ForgeObject *out);

#ifdef __cplusplus
}
#endif

#endif
