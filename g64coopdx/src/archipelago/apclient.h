/* The Archipelago client in the program (docs/archipelago.md): the connection (apnet.h), the protocol (approto.h),
 * the save (apsave.h) and the game's side (weemitt's g64ap.h), put together.
 *
 * ap_client_begin starts a connection. The program calls ap_client_frame once per game update: it reads the server's
 * messages, gives the game its items, sends the game's checks, deaths and goal, keeps the save, and connects again
 * after a lost connection. */
#ifndef APCLIENT_H
#define APCLIENT_H

#define AP_CLIENT_OFF 0
#define AP_CLIENT_CONNECTING 1 /* the first connection is not ready yet */
#define AP_CLIENT_READY 2      /* connected, and the game has its mode */
#define AP_CLIENT_AWAY 3       /* the connection was lost: the game plays on, and the client connects again */
#define AP_CLIENT_FAILED 4     /* the first connection failed or was refused: see ap_client_reason */
#define AP_CLIENT_GONE 5       /* the room refused the run or holds another seed: the game plays on, and the client
                                  stays away until the player connects again from the start screen */

/* Reasons for AP_CLIENT_FAILED. */
#define AP_REASON_ADDRESS 1
#define AP_REASON_CONNECT 2
#define AP_REASON_TLS 3
#define AP_REASON_SLOT 4
#define AP_REASON_PASSWORD 5
#define AP_REASON_GAME 6
#define AP_REASON_VERSION 7
#define AP_REASON_PROTOCOL 8
#define AP_REASON_SAVE 9

#ifdef __cplusplus
extern "C" {
#endif

/* Starts a client. folder is where the saves go (it is made when missing). Returns 0, or -1 when one is running. */
int ap_client_begin(const char *address, const char *slot, const char *password, const char *folder);
/* The game is about to start: the game's mode and items are set again. The start screen gives the game back its
   memory as it was before the screen (weemitt's g64_title_end), and that clears them. Until this call the client
   gives the game no items and takes no events. */
void ap_client_game_start(void);
/* One game update's work. */
void ap_client_frame(void);
int ap_client_status(void);
int ap_client_reason(void);
/* The path of the game's own save file for this seed and slot, once the client is ready; NULL before. */
const char *ap_client_game_save(void);
/* The notice to show now: an arriving item's name and its sender's, such as "Fear 1 Drawbridge from Alex". Each shows
   for 4 seconds, in the order the items came. Writes it into out and its opacity, 0 to 1, into alpha (it fades in
   and out). Returns 0 when there is none. */
int ap_client_notice(char *out, int size, float *alpha);
/* 1 when a notice waits or shows. */
int ap_client_notice_waiting(void);
/* Writes the save and closes the connection. The game's mode goes off. */
void ap_client_end(void);
/* 1 when the page's SERVER text is an address the client can connect to. It connects to nothing. */
int ap_client_address_ok(const char *address);

#ifdef __cplusplus
}
#endif

#endif
