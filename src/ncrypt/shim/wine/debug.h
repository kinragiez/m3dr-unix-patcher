/* Minimal stand-in for Wine's wine/debug.h so dlls/ncrypt/main.c builds as a native PE DLL.
 * FIXME/WARN/ERR go to OutputDebugStringA (visible with WINEDEBUG=+debugstr); TRACE is compiled out. */
#ifndef NCFIX_WINE_DEBUG_SHIM
#define NCFIX_WINE_DEBUG_SHIM
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <wchar.h>
#include <windef.h>
#include <winbase.h>

#define WINE_DEFAULT_DEBUG_CHANNEL(ch) static const char __attribute__((unused)) *ncfix_channel = #ch

static void __attribute__((unused)) ncfix_dbg(const char *level, const char *func, const char *fmt, ...)
{
    char buf[1024];
    int n;
    va_list ap;
    n = _snprintf(buf, sizeof(buf) - 1, "%s:ncrypt-native:%s ", level, func);
    if (n < 0) n = 0;
    va_start(ap, fmt);
    _vsnprintf(buf + n, sizeof(buf) - 1 - n, fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = 0;
    OutputDebugStringA(buf);
}

static const char __attribute__((unused)) *wine_dbgstr_w(const WCHAR *s)
{
    static char bufs[4][256];
    static unsigned int idx;
    char *b = bufs[idx++ & 3];
    if (!s) return "(null)";
    if ((ULONG_PTR)s >> 16 == 0) { _snprintf(b, 255, "#%04x", (unsigned int)(ULONG_PTR)s); b[255] = 0; return b; }
    _snprintf(b, 255, "L\"%ls\"", s);
    b[255] = 0;
    return b;
}

/* Not in mingw-w64 13 bcrypt.h (Windows 10 SDK name). */
#ifndef BCRYPT_ECDSA_ALGORITHM
#define BCRYPT_ECDSA_ALGORITHM L"ECDSA"
#endif

#define TRACE(...) do { } while (0)
#define WARN(...)  ncfix_dbg("warn",  __func__, __VA_ARGS__)
#define FIXME(...) ncfix_dbg("fixme", __func__, __VA_ARGS__)
#define ERR(...)   ncfix_dbg("err",   __func__, __VA_ARGS__)
#endif
