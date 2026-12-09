/* Tests texlimit.c against fakeunity.c (built as UnityPlayer.dll next to this program).
 *   x86_64-w64-mingw32-gcc -O2 -shared -o UnityPlayer.dll fakeunity.c
 *   x86_64-w64-mingw32-gcc -O2 -I.. -o texlimittest.exe texlimittest.c ../texlimit.c
 *   wine texlimittest.exe 1      (the value of REBORN_TEXTURE_LIMIT; "-" leaves it unset)
 * Prints PASS or FAIL lines.
 *   wine texlimittest.exe --locate 'Z:\path\to\real\UnityPlayer.dll'
 * only finds the functions in the game's DLL (loaded without running it) and
 * hooks its imports; check the log lines. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "rebornmf.h"

void log_msg(const char *fmt, ...) { va_list a; va_start(a, fmt); printf("  log: "); vprintf(fmt, a); va_end(a); printf("\n"); fflush(stdout); }

BOOL readable(const BYTE *start, SIZE_T size)
{
    MEMORY_BASIC_INFORMATION mbi;
    for (const BYTE *p = start; p < start + size; p = (const BYTE *)mbi.BaseAddress + mbi.RegionSize)
        if (!VirtualQuery(p, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
            return FALSE;
    return TRUE;
}

static int *limit, *set_calls;
static void (*run_frames)(int);
static int failed;

static void expect(const char *what, int lim, int calls)
{
    BOOL ok = *limit == lim && *set_calls == calls;
    printf("%s %s: limit %d (want %d), set calls %d (want %d)\n", ok ? "PASS" : "FAIL", what, *limit, lim, *set_calls, calls);
    if (!ok) failed++;
}

static DWORD WINAPI other_thread(void *arg) { run_frames(80); return 0; }

int main(int argc, char **argv)
{
    HMODULE u;
    HANDLE t;
    int want = argc > 1 && argv[1][0] != '-' ? atoi(argv[1]) : 0;

    if (want < 0 || want > 3) want = 0;  /* refused: textures stay as they are */
    if (argc > 2 && !strcmp(argv[1], "--locate"))
    {
        SetEnvironmentVariableA("REBORN_TEXTURE_LIMIT", "1");
        if (!LoadLibraryExA(argv[2], NULL, DONT_RESOLVE_DLL_REFERENCES)) { printf("FAIL can't load %s\n", argv[2]); return 1; }
        RebornTextureLimitInstall();
        Sleep(3000);
        return 0;
    }
    if (argc > 1 && argv[1][0] != '-') SetEnvironmentVariableA("REBORN_TEXTURE_LIMIT", argv[1]);
    if (!(u = LoadLibraryA("UnityPlayer.dll"))) { printf("FAIL no UnityPlayer.dll\n"); return 1; }
    limit = (int *)GetProcAddress(u, "fake_limit");
    set_calls = (int *)GetProcAddress(u, "fake_set_calls");
    run_frames = (void *)GetProcAddress(u, "run_frames");

    RebornTextureLimitInstall();
    Sleep(500);
    run_frames(5);
    expect("first frames", want, want ? 1 : 0);
    if (!want) return failed;

    *limit = 0;  /* the game switched quality level */
    run_frames(20);  /* within a second of the last check */
    expect("reset, before the next check", 0, 1);
    run_frames(60);
    expect("reset, after the next check", want, 2);

    *limit = 3;  /* already smaller: left alone */
    run_frames(80);
    expect("smaller limit kept", 3, 2);

    *limit = 0;  /* calls from another thread are ignored */
    t = CreateThread(NULL, 0, other_thread, NULL, 0, NULL);
    WaitForSingleObject(t, INFINITE);
    expect("other thread", 0, 2);
    run_frames(80);
    expect("main thread again", want, 3);
    printf(failed ? "FAILED\n" : "ALL PASSED\n");
    return failed;
}
