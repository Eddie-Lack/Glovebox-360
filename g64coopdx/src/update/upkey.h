/* The public key that release builds trust for updates (docs/updates.md). It checks the signature of a release's
   SHA256SUMS: Monocypher's EdDSA, curve25519 with BLAKE2b. The private key is the repository secret G64_UPDATE_KEY.
   Its hex form: 66214e01d802c2b5ad559df753c1a29df9f9282388c3c7be8b1f68ac0b7c5999 */
#ifndef G64_UPKEY_H
#define G64_UPKEY_H

#include <stdint.h>

static const uint8_t g64UpdatePublicKey[32] = {
    0x66, 0x21, 0x4e, 0x01, 0xd8, 0x02, 0xc2, 0xb5,
    0xad, 0x55, 0x9d, 0xf7, 0x53, 0xc1, 0xa2, 0x9d,
    0xf9, 0xf9, 0x28, 0x23, 0x88, 0xc3, 0xc7, 0xbe,
    0x8b, 0x1f, 0x68, 0xac, 0x0b, 0x7c, 0x59, 0x99,
};

#endif
