/* Shim: lets Wine's "ntstatus.h first, then windef.h" include order work with mingw-w64 headers. */
#ifndef NCFIX_NTSTATUS_SHIM
#define NCFIX_NTSTATUS_SHIM
#define WIN32_NO_STATUS
#include <windef.h>
#include <winbase.h>
#undef WIN32_NO_STATUS
#include_next <ntstatus.h>
#endif
