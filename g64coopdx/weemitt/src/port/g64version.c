#include "g64version.h"

#ifndef G64_VERSION
#define G64_VERSION "dev"
#endif

const char *g64_version(void) {
    return G64_VERSION;
}
