/* Shared between rebornmf.c and d3dbridge.c. */
#ifndef REBORNMF_H
#define REBORNMF_H
#include <windows.h>

void log_msg(const char *fmt, ...);
BOOL WINAPI RebornBridgeInstall(void);
void RebornWasdInstall(HMODULE native);

#endif
