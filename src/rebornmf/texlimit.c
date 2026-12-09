/*
 * Smaller textures for computers with little memory: REBORN_TEXTURE_LIMIT.
 *
 * The game has no texture setting, and its quality presets keep textures at
 * full size. On a Mac with 8 GB the game needs more memory than there is, and
 * macOS swaps out graphics memory too, so the game stutters.
 *
 * Unity has the setting the game doesn't offer: QualitySettings.
 * masterTextureLimit (0 = full size, 1 = half, 2 = quarter, 3 = eighth). With
 * REBORN_TEXTURE_LIMIT=N in the environment, this sets it to N once the game
 * runs, and again whenever the game switches quality level (that resets it).
 * Textures with mipmaps load that many levels smaller; textures without
 * mipmaps (most of the interface) stay as they are. Nothing on disk changes.
 *
 * Finding the setting: UnityPlayer.dll registers the functions behind its
 * script API ("icalls") from two arrays of the same length in its .data
 * section, one of names ("UnityEngine.QualitySettings::set_masterTextureLimit"
 * and so on) and one of functions. The name's position in the first gives the
 * function's position in the second. The function array is the only run of
 * that many code pointers. The getter and setter must also look as expected:
 * both start by calling the same function (the one that returns the quality
 * settings).
 *
 * Unity's settings must change on its main thread, between frames. Its main
 * loop calls PeekMessageA(msg, NULL, 0, 0, PM_REMOVE) before each frame; its
 * other callers pass other flags (its waits take only sent messages). The DLL
 * wraps PeekMessageA in UnityPlayer.dll's import table and checks the setting
 * from there, once a second.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "rebornmf.h"

typedef int (*get_limit_fn)(void);
typedef void (*set_limit_fn)(int);
typedef BOOL (WINAPI *peek_fn)(MSG *, HWND, UINT, UINT, UINT);

static const char set_name[] = "UnityEngine.QualitySettings::set_masterTextureLimit";
static const char get_name[] = "UnityEngine.QualitySettings::get_masterTextureLimit";
static const char *const size_names[] = { "full size", "half size", "quarter size", "eighth size" };
#define MAX_LIMIT 3

static BYTE *base;  /* UnityPlayer.dll */
static get_limit_fn get_limit;
static set_limit_fn set_limit;
static peek_fn orig_peek;
static int want;
static DWORD main_tid, last_check;
static BOOL stopped;
static int changes;

static const char *size_name(int limit)
{
    return limit >= 0 && limit <= MAX_LIMIT ? size_names[limit] : "?";
}

static IMAGE_NT_HEADERS *nt_headers(void)
{
    return (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
}

static IMAGE_SECTION_HEADER *section_of(ULONG_PTR addr)
{
    IMAGE_NT_HEADERS *nt = nt_headers();
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    ULONG_PTR rva = addr - (ULONG_PTR)base;

    if (addr < (ULONG_PTR)base || rva >= nt->OptionalHeader.SizeOfImage) return NULL;
    for (unsigned int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (rva >= sec[i].VirtualAddress && rva < sec[i].VirtualAddress + sec[i].Misc.VirtualSize) return &sec[i];
    return NULL;
}

/* A pointer into read-only data (where the names are). */
static BOOL is_const_ptr(ULONG_PTR v)
{
    IMAGE_SECTION_HEADER *sec = section_of(v);
    return sec && !(sec->Characteristics & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_WRITE));
}

static BOOL is_code_ptr(ULONG_PTR v)
{
    IMAGE_SECTION_HEADER *sec = section_of(v);
    return sec && (sec->Characteristics & IMAGE_SCN_MEM_EXECUTE);
}

/* Loops over the readable sections with all of the flags in need and none in avoid. */
#define FOR_SECTIONS(sec, need, avoid) \
    for (IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt_headers()), \
         *sec##_end = sec + nt_headers()->FileHeader.NumberOfSections; sec < sec##_end; sec++) \
        if ((sec->Characteristics & (need)) == (need) && !(sec->Characteristics & (avoid)) && \
            readable(base + sec->VirtualAddress, sec->Misc.VirtualSize))

static const BYTE *find_string(const char *s)
{
    size_t len = strlen(s) + 1;

    FOR_SECTIONS(sec, IMAGE_SCN_MEM_READ, IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_WRITE)
    {
        const BYTE *p = base + sec->VirtualAddress, *end = p + sec->Misc.VirtualSize;
        for (p++; p + len <= end; p++)
            if (*p == (BYTE)s[0] && !p[-1] && !memcmp(p, s, len)) return p;
    }
    return NULL;
}

/* The 8-aligned slot in a writable section holding ptr. */
static ULONG_PTR *find_pointer(const void *ptr, IMAGE_SECTION_HEADER **found_sec)
{
    FOR_SECTIONS(sec, IMAGE_SCN_MEM_WRITE, IMAGE_SCN_MEM_EXECUTE)
    {
        ULONG_PTR *p = (ULONG_PTR *)(base + ((sec->VirtualAddress + 7) & ~7));
        ULONG_PTR *end = (ULONG_PTR *)(base + sec->VirtualAddress + sec->Misc.VirtualSize) - 1;
        for (; p <= end; p++)
            if (*p == (ULONG_PTR)ptr) { *found_sec = sec; return p; }
    }
    return NULL;
}

/* The only run of exactly count code pointers in a writable section. */
static ULONG_PTR *find_code_run(size_t count)
{
    ULONG_PTR *found = NULL;
    int runs = 0;

    FOR_SECTIONS(sec, IMAGE_SCN_MEM_WRITE, IMAGE_SCN_MEM_EXECUTE)
    {
        ULONG_PTR *p = (ULONG_PTR *)(base + ((sec->VirtualAddress + 7) & ~7));
        ULONG_PTR *end = (ULONG_PTR *)(base + sec->VirtualAddress + sec->Misc.VirtualSize);
        while (p < end)
        {
            ULONG_PTR *q = p;
            while (q < end && is_code_ptr(*q)) q++;
            if ((size_t)(q - p) == count) { found = p; runs++; }
            p = q > p ? q : p + 1;
        }
    }
    return runs == 1 ? found : NULL;
}

static BOOL find_functions(void)
{
    const BYTE *name = find_string(set_name), *code_get, *code_set;
    IMAGE_SECTION_HEADER *sec = NULL;
    ULONG_PTR *slot, *first, *last, *funcs, sec_start, sec_end;
    size_t index;
    LONG rel_get, rel_set;

    if (!name) { log_msg("textures: UnityPlayer.dll has no %s, nothing changed", set_name); return FALSE; }
    if (!(slot = find_pointer(name, &sec)))
    {
        log_msg("textures: UnityPlayer.dll's script function names not found, nothing changed");
        return FALSE;
    }
    /* The names array: the run of pointers to read-only data around the slot. */
    sec_start = (ULONG_PTR)base + sec->VirtualAddress;
    sec_end = sec_start + sec->Misc.VirtualSize;
    for (first = slot; (ULONG_PTR)(first - 1) >= sec_start && is_const_ptr(first[-1]); first--) ;
    for (last = slot + 1; (ULONG_PTR)(last + 1) <= sec_end && is_const_ptr(*last); last++) ;
    index = slot - first;
    if (!index || !is_const_ptr(slot[-1]) || strcmp((const char *)slot[-1], get_name))
    {
        log_msg("textures: UnityPlayer.dll's script function names differ, nothing changed");
        return FALSE;
    }
    if (!(funcs = find_code_run(last - first)))
    {
        log_msg("textures: UnityPlayer.dll's script function table (%lu entries) not found, nothing changed",
                (unsigned long)(last - first));
        return FALSE;
    }
    /* get:  sub rsp,0x28; call quality_settings
       set:  push rbx; sub rsp,0x20; mov ebx,ecx; call quality_settings */
    code_get = (const BYTE *)funcs[index - 1];
    code_set = (const BYTE *)funcs[index];
    if (!readable(code_get, 9) || !readable(code_set, 13) ||
        memcmp(code_get, "\x48\x83\xec\x28\xe8", 5) || memcmp(code_set, "\x40\x53\x48\x83\xec\x20\x8b\xd9\xe8", 9))
    {
        log_msg("textures: Unity's texture limit functions look different (UnityPlayer.dll+%#lx, +%#lx), "
                "nothing changed", (unsigned long)(code_get - base), (unsigned long)(code_set - base));
        return FALSE;
    }
    memcpy(&rel_get, code_get + 5, 4);
    memcpy(&rel_set, code_set + 9, 4);
    if (code_get + 9 + rel_get != code_set + 13 + rel_set)
    {
        log_msg("textures: Unity's texture limit functions don't match, nothing changed");
        return FALSE;
    }
    get_limit = (get_limit_fn)code_get;
    set_limit = (set_limit_fn)code_set;
    log_msg("textures: Unity's texture limit at UnityPlayer.dll+%#lx (get) and +%#lx (set), entry %lu of %lu",
            (unsigned long)(code_get - base), (unsigned long)(code_set - base),
            (unsigned long)index, (unsigned long)(last - first));
    return TRUE;
}

/* Main thread, between frames. */
static void check_limit(void)
{
    int cur = get_limit(), now;

    if (cur < 0 || cur > 15)
    {
        stopped = TRUE;
        log_msg("textures: Unity reports texture limit %d, which can't be right; stopped", cur);
        return;
    }
    if (cur >= want) return;
    set_limit(want);
    now = get_limit();
    if (changes++ < 50)
        log_msg("textures: limit was %d (%s), now %d (%s)", cur, size_name(cur), now, size_name(now));
    if (now < want)
    {
        stopped = TRUE;
        log_msg("textures: Unity didn't take the limit; stopped");
    }
}

static BOOL WINAPI hook_peek(MSG *msg, HWND hwnd, UINT min, UINT max, UINT flags)
{
    if (flags == PM_REMOVE && !hwnd && !min && !max && !stopped)
    {
        DWORD tid = GetCurrentThreadId(), now = GetTickCount();

        if (!main_tid) main_tid = tid;
        if (tid == main_tid && now - last_check >= 1000)
        {
            last_check = now;
            check_limit();
        }
    }
    return orig_peek(msg, hwnd, min, max, flags);
}

/* UnityPlayer.dll's import slot for user32!PeekMessageA. */
static void **find_import_slot(void)
{
    IMAGE_DATA_DIRECTORY *dir = &nt_headers()->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    void *target = GetProcAddress(GetModuleHandleA("user32.dll"), "PeekMessageA");

    if (!dir->VirtualAddress) return NULL;
    for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress); d->Name; d++)
    {
        IMAGE_THUNK_DATA *names, *slots = (IMAGE_THUNK_DATA *)(base + d->FirstThunk);

        if (lstrcmpiA((const char *)base + d->Name, "user32.dll")) continue;
        if (!d->OriginalFirstThunk)
        {
            /* No name table: find the slot by its address. */
            for (; slots->u1.Function; slots++)
                if ((void *)slots->u1.Function == target) return (void **)&slots->u1.Function;
            continue;
        }
        names = (IMAGE_THUNK_DATA *)(base + d->OriginalFirstThunk);
        for (; names->u1.AddressOfData; names++, slots++)
        {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            if (!strcmp((const char *)((IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData))->Name, "PeekMessageA"))
                return (void **)&slots->u1.Function;
        }
    }
    return NULL;
}

static DWORD WINAPI texlimit_thread(void *arg)
{
    HMODULE self;
    void **slot;
    DWORD old;

    if (!find_functions()) return 0;
    if (!(slot = find_import_slot()))
    {
        log_msg("textures: UnityPlayer.dll doesn't import PeekMessageA, nothing changed");
        return 0;
    }
    /* The hook lives in this DLL: keep it loaded. */
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                       (const WCHAR *)hook_peek, &self);
    orig_peek = (peek_fn)*slot;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old))
    {
        log_msg("textures: can't change UnityPlayer.dll's imports (error %lu), nothing changed", GetLastError());
        return 0;
    }
    InterlockedExchangePointer(slot, (void *)hook_peek);
    VirtualProtect(slot, sizeof(*slot), old, &old);
    log_msg("textures: REBORN_TEXTURE_LIMIT=%d, textures %s from the next frame on", want, size_name(want));
    return 0;
}

/* Game process only, with UnityPlayer.dll loaded. */
void RebornTextureLimitInstall(void)
{
    char env[16];
    DWORD len = GetEnvironmentVariableA("REBORN_TEXTURE_LIMIT", env, sizeof(env));
    HMODULE unity;
    HANDLE thread;

    if (!len || len >= sizeof(env))
    {
        log_msg("textures: full size (REBORN_TEXTURE_LIMIT not set)");
        return;
    }
    if (len != 1 || env[0] < '0' || env[0] > '0' + MAX_LIMIT)
    {
        log_msg("textures: REBORN_TEXTURE_LIMIT=%s isn't 0 to %d, textures stay full size", env, MAX_LIMIT);
        return;
    }
    if (!(want = env[0] - '0'))
    {
        log_msg("textures: full size (REBORN_TEXTURE_LIMIT=0)");
        return;
    }
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN, L"UnityPlayer.dll", &unity))
    {
        log_msg("textures: UnityPlayer.dll not loaded, nothing changed");
        return;
    }
    base = (BYTE *)unity;
    if ((thread = CreateThread(NULL, 0, texlimit_thread, NULL, 0, NULL))) CloseHandle(thread);
    else log_msg("textures: could not start thread (error %lu)", GetLastError());
}
