/* The program's version, as the build names it: the last release's, then a plus sign and the commit of a build that
   is not a release (v0.17.0+219e8ec). The Makefile gives it (G64_VERSION). */
#ifndef G64VERSION_H
#define G64VERSION_H
#ifdef __cplusplus
extern "C" {
#endif
const char *g64_version(void);
#ifdef __cplusplus
}
#endif
#endif
