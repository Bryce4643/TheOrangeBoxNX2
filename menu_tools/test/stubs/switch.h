#pragma once
#include <stdio.h>
typedef unsigned int Result;
#define R_FAILED(r) ((r) != 0)
typedef enum { AppletOperationMode_Handheld, AppletOperationMode_Console } AppletOperationMode;
static inline int romfsInit(void) { return 0; }
static inline void romfsExit(void) {}
static inline AppletOperationMode appletGetOperationMode(void) { return AppletOperationMode_Console; }
static inline int envSetNextLoad(const char *path, const char *argv) { (void)argv; fprintf(stderr, "envSetNextLoad(%s)\n", path); return 0; }
