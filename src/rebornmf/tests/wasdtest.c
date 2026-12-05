#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
void log_msg(const char *fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); printf("\n"); fflush(stdout); }
void RebornWasdInstall(HMODULE native);
static unsigned char fake_getkey(int key, void *m) { return key == 'w' || key == 306; }
static void *fake_obj(void *m) { return NULL; }
static unsigned char fake_bool(void *o, void *m) { return 0; }
int main(int argc, char **argv)
{
    HMODULE mod = LoadLibraryExA(argv[1], NULL, DONT_RESOLVE_DLL_REFERENCES);
    BYTE *b = (BYTE *)mod;
    DWORD slots[5] = { 0x1d41698, 0x1d416b0, 0x1d416c8, 0x1d416d8, 0x1d416e0 };
    void *fakes[5] = { fake_getkey, fake_obj, fake_obj, fake_bool, fake_bool };
    printf("module %p\n", mod); if (!mod) return 1;
    RebornWasdInstall(mod);
    printf("host check bytes:"); for (int i = 0; i < 12; i++) printf(" %02x", b[0x767c8 + i]); printf(" / stop:"); for (int i = 0; i < 16; i++) printf(" %02x", b[0x74ef8 + i]); printf("\n");
    Sleep(300);
    for (int i = 0; i < 5; i++) *(void **)(b + slots[i]) = fakes[i];   /* runtime fills them later */
    Sleep(1500);
    unsigned char (*gk)(int, void *) = *(void **)(b + slots[0]);
    printf("slot now %s\n", (void *)gk == (void *)fake_getkey ? "unwrapped" : "wrapped");
    for (int f = 0; f < 120; f++) { gk('w', 0); gk('a', 0); gk('s', 0); gk('d', 0); if (gk('w', 0)) { gk(305, 0); printf(f == 0 ? "LCtrl (stuck in fake Unity, up in Wine) -> %d\n" : "", gk(306, 0)); } Sleep(16); }
    Sleep(1200);
    return 0;
}
