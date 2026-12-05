/*
 * Reborn's WASD movement under Wine: diagnostics and a fix for stuck keys.
 *
 * Match3D.Native.dll moves the avatar in one function (+0x76640) that runs
 * every frame while the WASD setting is on. It reads the four movement keys
 * with Unity's Input.GetKey and gives up when:
 *  - Ctrl or Alt (left or right) is held, by Unity's account;
 *  - the free-fly camera, the home editor or a non-walking avatar is active;
 *  - a UI.InputField or TMP_InputField has keyboard focus.
 * It calls these through function pointers it stores in its .data section.
 *
 * Unity keeps its own key state (from raw input). If it misses a key release,
 * for example Alt after an Alt+Tab on X11, Unity thinks the key is still held.
 * The game seems fine, but WASD never moves. The wrappers here:
 *  - ignore a Ctrl/Alt that Unity reports as held while Wine says it is up;
 *  - report a movement key as held when Wine sees it held and the game window
 *    is in front, in case Unity misses it;
 *  - log once a second while a movement key is held: what Unity and Wine
 *    report, and which of the checks above the movement function reached.
 * They only change results for calls made from the movement function.
 *
 * The movement function also does nothing unless the game's "login" class
 * has its static byte +0x89 set. That byte is 0 while you host the room you
 * are in (in rooms hosted by others it is 1), so WASD never worked in your own
 * room. Nothing in the movement itself needs it: WASD sends the same
 * "~action2/walk" command as clicking the floor. The stop on key release
 * (a walk to the spot the avatar stands on) has the same check. Both are
 * skipped (skip_host_check). Set REBORN_WASD_HOSTFIX=0 in the environment to
 * keep them.
 *
 * All addresses are for one runtime build. Each one is checked against the
 * instruction that uses it, so after a runtime update this does nothing.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "rebornmf.h"

/* Match3D.Native.dll RVAs */
#define MOVE_START 0x76640  /* the WASD movement function */
#define MOVE_END   0x76ec8
#define GA_BASE_PTR 0x1d00f70  /* pointer to the variable holding GameAssembly's base */

/* GameAssembly RVAs of the IL2CPP class variables the movement function checks */
#define GA_WALK_CLASS    0x65a45c8  /* static field 0: the local avatar ("walk") */
#define GA_FLAG_CLASS    0x663f1e0  /* "login": static byte +0x89 must be set (0 while hosting) */
#define GA_FREEFLY_CLASS 0x663bab8  /* static field +8: the free-fly camera */

enum slot_id { SLOT_GETKEY, SLOT_CAMERA_MAIN, SLOT_ES_CURRENT, SLOT_TMP_FOCUSED, SLOT_UI_FOCUSED, SLOT_COUNT };

static const struct
{
    DWORD slot;     /* function pointer in .data */
    DWORD call;     /* a "call [rip+x]" in the movement function that uses it */
    const char *name;
} slots[SLOT_COUNT] =
{
    { 0x1d41698, 0x766d6, "Input.GetKey" },
    { 0x1d416b0, 0x76997, "Camera.main" },
    { 0x1d416c8, 0x76893, "EventSystem.current" },
    { 0x1d416d8, 0x768e6, "TMP_InputField.isFocused" },
    { 0x1d416e0, 0x76919, "InputField.isFocused" },
};

typedef unsigned char (*getkey_fn)(int key, void *method);
typedef void *(*static_obj_fn)(void *method);
typedef unsigned char (*bool_obj_fn)(void *obj, void *method);

static BYTE *base;
static BOOL host_check_skipped;
static void *volatile orig[SLOT_COUNT];
static void *hooks[SLOT_COUNT];

/* Counters for the current second (movement function calls only). */
static volatile LONG n_frames, n_modifier_checks, n_focus_checks, n_tmp_focused, n_ui_focused, n_camera;
static volatile LONG n_fix_modifier, n_fix_key;
static volatile LONG unity_key_true[6], unity_mod_true[4];

static const int move_keys[6] = { 'w', 'a', 's', 'd', 'z', 'q' };
static const int mod_keys[4] = { 305, 306, 307, 308 };  /* RightControl, LeftControl, RightAlt, LeftAlt */
static const int mod_vk[4] = { VK_RCONTROL, VK_LCONTROL, VK_RMENU, VK_LMENU };
static const int mod_vk_generic[4] = { VK_CONTROL, VK_CONTROL, VK_MENU, VK_MENU };
static const char *const mod_names[4] = { "RCtrl", "LCtrl", "RAlt", "LAlt" };

static BOOL from_move(void *ret)
{
#ifdef WASD_TEST_ALL_CALLERS
    return TRUE;
#endif
    return (BYTE *)ret >= base + MOVE_START && (BYTE *)ret < base + MOVE_END;
}

static BOOL wine_down(int vk)
{
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

/* For the per-frame checks: Wine's state, read at most every 10 ms per key. */
static BOOL wine_down_cached(int vk)
{
    static DWORD stamp[256];
    static BOOL val[256];
    DWORD now = GetTickCount();

    if (!stamp[vk] || now - stamp[vk] >= 10)
    {
        val[vk] = wine_down(vk);
        stamp[vk] = now | 1;
    }
    return val[vk];
}

static BOOL game_in_front(void)
{
    DWORD pid = 0;
    HWND hwnd = GetForegroundWindow();
    if (!hwnd) return FALSE;
    GetWindowThreadProcessId(hwnd, &pid);
    return pid == GetCurrentProcessId();
}

static unsigned char hook_getkey(int key, void *method)
{
    unsigned char ret = ((getkey_fn)orig[SLOT_GETKEY])(key, method);

    if (!from_move(__builtin_return_address(0))) return ret;
    for (int i = 0; i < 6; i++)
    {
        if (key != move_keys[i]) continue;
        if (i == 0 || i == 4) InterlockedIncrement(&n_frames);  /* the forward key is read first */
        if (ret) InterlockedIncrement(&unity_key_true[i]);
        else if (wine_down_cached(move_keys[i] - 'a' + 'A') && game_in_front())
        {
            InterlockedIncrement(&n_fix_key);
            ret = 1;
        }
        return ret;
    }
    for (int i = 0; i < 4; i++)
    {
        if (key != mod_keys[i]) continue;
        if (i == 0) InterlockedIncrement(&n_modifier_checks);
        if (ret)
        {
            InterlockedIncrement(&unity_mod_true[i]);
            if (!wine_down_cached(mod_vk[i]) && !wine_down_cached(mod_vk_generic[i]))
            {
                InterlockedIncrement(&n_fix_modifier);
                ret = 0;
            }
        }
        return ret;
    }
    return ret;
}

static void *hook_camera_main(void *method)
{
    if (from_move(__builtin_return_address(0))) InterlockedIncrement(&n_camera);
    return ((static_obj_fn)orig[SLOT_CAMERA_MAIN])(method);
}

static void *hook_es_current(void *method)
{
    if (from_move(__builtin_return_address(0))) InterlockedIncrement(&n_focus_checks);
    return ((static_obj_fn)orig[SLOT_ES_CURRENT])(method);
}

static unsigned char hook_tmp_focused(void *obj, void *method)
{
    unsigned char ret = ((bool_obj_fn)orig[SLOT_TMP_FOCUSED])(obj, method);
    if (ret && from_move(__builtin_return_address(0))) InterlockedIncrement(&n_tmp_focused);
    return ret;
}

static unsigned char hook_ui_focused(void *obj, void *method)
{
    unsigned char ret = ((bool_obj_fn)orig[SLOT_UI_FOCUSED])(obj, method);
    if (ret && from_move(__builtin_return_address(0))) InterlockedIncrement(&n_ui_focused);
    return ret;
}

/* ---------- the movement function's avatar checks, read from memory ---------- */

static BOOL rd(ULONG_PTR addr, void *out, SIZE_T size)
{
    SIZE_T got = 0;
    return addr >= 0x10000 && ReadProcessMemory(GetCurrentProcess(), (void *)addr, out, size, &got) && got == size;
}

static ULONG_PTR rdp(ULONG_PTR addr)
{
    ULONG_PTR v = 0;
    return rd(addr, &v, sizeof(v)) ? v : 0;
}

/* Il2CppObject -> class name ("ns.name") */
static void class_name(ULONG_PTR obj, char *out, int size)
{
    ULONG_PTR klass = rdp(obj), name = klass ? rdp(klass + 0x10) : 0, ns = klass ? rdp(klass + 0x18) : 0;
    char n[64] = "", s[64] = "";

    if (name) rd(name, n, sizeof(n) - 1);
    if (ns) rd(ns, s, sizeof(s) - 1);
    n[63] = s[63] = 0;
    for (char *c = n; *c; c++) if (*c < 32 || *c > 126) { *c = 0; break; }
    for (char *c = s; *c; c++) if (*c < 32 || *c > 126) { *c = 0; break; }
    wsprintfA(out, "%s%s%s", s, s[0] ? "." : "", n[0] ? n : "?");
    (void)size;
}

/* The class's static fields block (class + 0xb8) */
static ULONG_PTR class_statics(ULONG_PTR ga, DWORD class_var, char *name, int size)
{
    ULONG_PTR klass = rdp(ga + class_var), statics = 0;

    name[0] = 0;
    if (!klass || (klass & 1)) return 0;
    {
        ULONG_PTR n = rdp(klass + 0x10);
        if (n) { rd(n, name, size - 1); name[size - 1] = 0; }
        for (char *c = name; *c; c++) if (*c < 32 || *c > 126) { *c = 0; break; }
    }
    statics = rdp(klass + 0xb8);
    return statics;
}

/* Describes each check in the order the movement function makes them; the
   first one marked "STOP" is where it gives up. */
static void describe_checks(char *out)
{
    ULONG_PTR ga = rdp(rdp((ULONG_PTR)base + GA_BASE_PTR)), statics, player = 0, str, ff = 0;
    char cname[64], pname[96], ffname[96], mode[80] = "";
    BYTE flag = 0, p70 = 0, ff30 = 0, ff40 = 0;
    int len = 0;
    BOOL stop = FALSE;

    out[0] = 0;
    if (!ga) { lstrcpyA(out, "GameAssembly base unknown"); return; }

    statics = class_statics(ga, GA_WALK_CLASS, cname, sizeof(cname));
    if (statics) player = rdp(statics);
    pname[0] = 0;
    if (player) class_name(player, pname, sizeof(pname));
    if (!player || !rdp(player + 0x10) || lstrcmpA(pname, "walk"))
    {
        wsprintfA(out, "avatar STOP (%s.static[0] = %s %s)", cname, player ? pname : "null",
                  player && !rdp(player + 0x10) ? "destroyed" : "");
        return;
    }
    lstrcatA(out, "avatar ok");

    statics = class_statics(ga, GA_FLAG_CLASS, cname, sizeof(cname));
    if (!statics || !rd(statics + 0x89, &flag, 1))
    {
        wsprintfA(out + lstrlenA(out), ", %s statics STOP (not set)", cname);
        return;
    }
    stop = !flag && !host_check_skipped;
    wsprintfA(out + lstrlenA(out), ", %s+0x89 %s (%u)", cname,
              flag ? "ok" : stop ? "STOP" : "skipped (host fix)", flag);
    if (stop) return;

    rd(player + 0x70, &p70, 1);
    wsprintfA(out + lstrlenA(out), ", walk+0x70 %s (%u)", p70 ? "ok" : "STOP", p70);
    if (!p70) return;

    str = rdp(player + 0x100);
    if (str && rd(str + 0x10, &len, 4) && len >= 0 && len <= 64)
    {
        WCHAR w[65] = { 0 };
        rd(str + 0x14, w, len * sizeof(WCHAR));
        WideCharToMultiByte(CP_UTF8, 0, w, len, mode, sizeof(mode) - 1, NULL, NULL);
        CharLowerA(mode);
        stop = strstr(mode, "editor") != NULL;
    }
    else stop = TRUE;
    wsprintfA(out + lstrlenA(out), ", mode \"%s\"%s %s", mode, str ? "" : " (null)", stop ? "STOP" : "ok");
    if (stop) return;

    statics = class_statics(ga, GA_FREEFLY_CLASS, cname, sizeof(cname));
    if (statics) ff = rdp(statics + 8);
    ffname[0] = 0;
    if (ff && rdp(ff + 0x10))
    {
        class_name(ff, ffname, sizeof(ffname));
        rd(ff + 0x30, &ff30, 1);
        rd(ff + 0x40, &ff40, 1);
    }
    stop = !lstrcmpA(ffname, "freeFly") && ff30 && !ff40;
    wsprintfA(out + lstrlenA(out), ", %s free-fly %s (%s +0x30 %u +0x40 %u)", cname, stop ? "STOP" : "ok",
              ffname[0] ? ffname : "none", ff30, ff40);
}

/* Skips Reborn's "login+0x89" check (see the top of this file) in the two
 * places WASD needs:
 *
 * 1. Moving, in the movement function:
 *      +0x76799  mov ecx,0x663f1e0            ; the "login" class
 *      +0x767c8  cmp byte ptr [rax+0x89],bl   ; bl = 0
 *      +0x767ce  je  +0x76ea7                 ; leave
 *    The cmp becomes "test rsp,rsp; nop", so the je is never taken.
 *
 * 2. Stopping. When the keys are released, +0x74eb0 sends a walk to the spot
 *    the avatar stands on, but only if +0x75ce0 says the flag is set:
 *      +0x74efa  call +0x75ce0                ; mov ecx,0x663f1e0 ... [rax+0x89]
 *      +0x74eff  test al,al
 *      +0x74f01  je  +0x74f93                 ; don't stop
 *    The call becomes "mov al,1; nop". Without this the avatar keeps walking
 *    after the keys are released.
 *
 * Each patch swaps one aligned 8-byte block in a single atomic write that
 * also checks it still holds the original code. */
static const struct
{
    DWORD rva;               /* 8-aligned block that is replaced */
    BYTE orig[8], repl[8];
    DWORD check_rva;         /* more original code that must match */
    BYTE check[12];
    int check_len;
    const char *what;
} host_patches[] =
{
    { 0x767c8, { 0x38, 0x98, 0x89, 0x00, 0x00, 0x00, 0x0f, 0x84 }, { 0x48, 0x85, 0xe4, 0x0f, 0x1f, 0x00, 0x0f, 0x84 },
      0x76799, { 0xb9, 0xe0, 0xf1, 0x63, 0x06 }, 5, "moving" },
    { 0x74ef8, { 0x00, 0x00, 0xe8, 0xe1, 0x0d, 0x00, 0x00, 0x84 }, { 0x00, 0x00, 0xb0, 0x01, 0x0f, 0x1f, 0x00, 0x84 },
      0x75ce0, { 0x48, 0x83, 0xec, 0x28, 0xb9, 0xe0, 0xf1, 0x63, 0x06 }, 9, "stopping" },
};
#define HOST_PATCHES (sizeof(host_patches) / sizeof(host_patches[0]))

static void skip_host_check(void)
{
    char env[8];
    int done = 0;

    if (GetEnvironmentVariableA("REBORN_WASD_HOSTFIX", env, sizeof(env)) && env[0] == '0')
    {
        log_msg("wasd: REBORN_WASD_HOSTFIX=0, WASD stays off in rooms you host");
        return;
    }
    /* Patch all or nothing: moving without stopping is worse than not moving. */
    for (int i = 0; i < HOST_PATCHES; i++)
    {
        if (memcmp(base + host_patches[i].rva, host_patches[i].orig, 8) ||
            memcmp(base + host_patches[i].check_rva, host_patches[i].check, host_patches[i].check_len) ||
            (i == 0 && memcmp(base + 0x767ce, "\x0f\x84\xd3\x06\x00\x00", 6)) ||
            (i == 1 && memcmp(base + 0x74eff, "\x84\xc0\x0f\x84\x8c\x00\x00\x00", 8)))
        {
            log_msg("wasd: runtime build differs (host check, %s), WASD stays off in rooms you host",
                    host_patches[i].what);
            return;
        }
    }
    for (int i = 0; i < HOST_PATCHES; i++)
    {
        LONG64 *code = (LONG64 *)(base + host_patches[i].rva), want, repl;
        DWORD old;

        memcpy(&want, host_patches[i].orig, 8);
        memcpy(&repl, host_patches[i].repl, 8);
        if (!VirtualProtect(code, 8, PAGE_EXECUTE_READWRITE, &old))
        {
            log_msg("wasd: can't unprotect the host check (%s, error %lu)", host_patches[i].what, GetLastError());
            continue;
        }
        if (InterlockedCompareExchange64(code, repl, want) == want) done++;
        VirtualProtect(code, 8, old, &old);
        FlushInstructionCache(GetCurrentProcess(), code, 8);
    }
    host_check_skipped = done > 0;
    if (done == HOST_PATCHES)
        log_msg("wasd: host check skipped (moving at Match3D.Native.dll+0x767c8, stopping at +0x74efa), "
                "WASD works in rooms you host");
    else
        log_msg("wasd: host check skipped in %d of %d places", done, (int)HOST_PATCHES);
}

/* The call at [call] must be "call qword ptr [rip+x]" reaching [slot]. */
static BOOL check_call(DWORD call, DWORD slot)
{
    BYTE *p = base + call;
    LONG disp;

    if (p[0] != 0xff || p[1] != 0x15) return FALSE;
    memcpy(&disp, p + 2, 4);
    return (DWORD)(call + 6 + disp) == slot;
}

/* Wraps any slot that holds a function other than our hook. */
static int wrap_slots(void)
{
    int wrapped = 0;

    for (int i = 0; i < SLOT_COUNT; i++)
    {
        void *volatile *slot = (void *volatile *)(base + slots[i].slot);
        void *cur = *slot;

        if (!cur || cur == hooks[i]) continue;
        orig[i] = cur;
        if (InterlockedCompareExchangePointer((void **)slot, hooks[i], cur) == cur) wrapped++;
    }
    return wrapped;
}

static void flags_str(char *buf, const char *const *names, const volatile LONG *counts, int n, const BOOL *wine)
{
    buf[0] = 0;
    for (int i = 0; i < n; i++)
    {
        char part[32];
        wsprintfA(part, "%s%s%s", buf[0] ? " " : "", names[i], counts ? (counts[i] ? "+" : "-") : (wine[i] ? "+" : "-"));
        lstrcatA(buf, part);
    }
}

static DWORD WINAPI wasd_thread(void *arg)
{
    static const char *const key_names[6] = { "W", "A", "S", "D", "Z", "Q" };
    int lines = 0, rewraps = 0;

    /* The runtime fills the pointers when its WASD module installs. */
    for (int i = 0; i < 600; i++)
    {
        BOOL ready = TRUE;
        for (int j = 0; j < SLOT_COUNT; j++) if (!*(void *volatile *)(base + slots[j].slot)) ready = FALSE;
        if (ready) break;
        Sleep(100);
    }
    if (wrap_slots() != SLOT_COUNT)
    {
        log_msg("wasd: runtime's key functions not set, not watching");
        return 0;
    }
    log_msg("wasd: watching the runtime's WASD movement (Unity key reads at Match3D.Native.dll+%#lx)",
            (unsigned long)slots[SLOT_GETKEY].slot);

    for (;;)
    {
        BOOL wkeys[6], wmods[4], any = FALSE;
        LONG frames, mods, focus, tmp, ui, cam, fixm, fixk, ukeys[6], umods[4];
        char s_ukeys[64], s_wkeys[64], s_umods[64], s_wmods[64];

        Sleep(1000);
        if (wrap_slots() && rewraps++ < 5) log_msg("wasd: runtime reset its key functions, watching again");

        for (int i = 0; i < 6; i++) { wkeys[i] = wine_down(key_names[i][0]); any |= wkeys[i]; }
        for (int i = 0; i < 4; i++) wmods[i] = wine_down(mod_vk[i]);
        frames = InterlockedExchange(&n_frames, 0);
        mods = InterlockedExchange(&n_modifier_checks, 0);
        focus = InterlockedExchange(&n_focus_checks, 0);
        tmp = InterlockedExchange(&n_tmp_focused, 0);
        ui = InterlockedExchange(&n_ui_focused, 0);
        cam = InterlockedExchange(&n_camera, 0);
        fixm = InterlockedExchange(&n_fix_modifier, 0);
        fixk = InterlockedExchange(&n_fix_key, 0);
        for (int i = 0; i < 6; i++) { ukeys[i] = InterlockedExchange(&unity_key_true[i], 0); any |= ukeys[i] != 0; }
        for (int i = 0; i < 4; i++) umods[i] = InterlockedExchange(&unity_mod_true[i], 0);

        if (!any || lines >= 400) continue;
        lines++;
        flags_str(s_ukeys, key_names, ukeys, 6, NULL);
        flags_str(s_wkeys, key_names, NULL, 6, wkeys);
        flags_str(s_umods, mod_names, umods, 4, NULL);
        flags_str(s_wmods, mod_names, NULL, 4, wmods);
        log_msg("wasd: keys unity [%s] wine [%s]; ctrl/alt unity [%s] wine [%s]; game in front %d; "
                "movement runs %ld, past keys %ld, past avatar checks %ld, text focused %ld/%ld, moved %ld; "
                "fixed: ctrl/alt %ld, keys %ld",
                s_ukeys, s_wkeys, s_umods, s_wmods, game_in_front(), frames, mods, focus, tmp, ui, cam, fixm, fixk);
        if (mods && !focus && lines < 400)
        {
            char checks[512];
            describe_checks(checks);
            log_msg("wasd: avatar checks: %s", checks);
        }
    }
    return 0;
}

void RebornWasdInstall(HMODULE native)
{
    HANDLE thread;

    base = (BYTE *)native;
    hooks[SLOT_GETKEY] = hook_getkey;
    hooks[SLOT_CAMERA_MAIN] = hook_camera_main;
    hooks[SLOT_ES_CURRENT] = hook_es_current;
    hooks[SLOT_TMP_FOCUSED] = hook_tmp_focused;
    hooks[SLOT_UI_FOCUSED] = hook_ui_focused;
    for (int i = 0; i < SLOT_COUNT; i++)
    {
        if (!check_call(slots[i].call, slots[i].slot))
        {
            log_msg("wasd: runtime build differs (%s), not watching", slots[i].name);
            return;
        }
    }
    skip_host_check();
    if ((thread = CreateThread(NULL, 0, wasd_thread, NULL, 0, NULL))) CloseHandle(thread);
}
