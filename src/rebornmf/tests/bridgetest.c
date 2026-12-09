/* Mimics AVPro's MF-MediaEngine-Hardware texture hand-off: the media engine
   renders into a keyed-mutex shared texture on its own device; a second
   ("Unity") device opens it with OpenSharedResource1. Optionally loads
   rebornmf.dll's bridge first. Reports whether the second device sees video. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <initguid.h>
#include <d3d11.h>
#include <d3d11_1.h>
#include <d3d10.h>
#include <dxgi1_2.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfmediaengine.h>
#include <stdio.h>
static volatile LONG loaded, err;
typedef struct { IMFMediaEngineNotify iface; } notify;
static HRESULT WINAPI n_qi(IMFMediaEngineNotify *i, REFIID r, void **o) { if (IsEqualIID(r, &IID_IUnknown) || IsEqualIID(r, &IID_IMFMediaEngineNotify)) { *o = i; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI n_ar(IMFMediaEngineNotify *i) { return 2; }
static ULONG WINAPI n_rel(IMFMediaEngineNotify *i) { return 1; }
static HRESULT WINAPI n_ev(IMFMediaEngineNotify *i, DWORD ev, DWORD_PTR a, DWORD b) { if (ev == MF_MEDIA_ENGINE_EVENT_LOADEDMETADATA) loaded = 1; if (ev == MF_MEDIA_ENGINE_EVENT_ERROR) err = 1; return S_OK; }
static IMFMediaEngineNotifyVtbl vt = { n_qi, n_ar, n_rel, n_ev };

static ID3D11Device *mkdev(ID3D11DeviceContext **c, BOOL mt) {
    ID3D11Device *d = NULL;
    D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT | (mt ? D3D11_CREATE_DEVICE_VIDEO_SUPPORT : 0), NULL, 0, D3D11_SDK_VERSION, &d, NULL, c);
    if (mt) { ID3D10Multithread *m; if (SUCCEEDED(ID3D11Device_QueryInterface(d, &IID_ID3D10Multithread, (void **)&m))) { ID3D10Multithread_SetMultithreadProtected(m, TRUE); ID3D10Multithread_Release(m); } }
    return d;
}
static void sample(ID3D11Device *d, ID3D11DeviceContext *c, ID3D11Texture2D *tex, UINT w, UINT h, const char *tag) {
    D3D11_TEXTURE2D_DESC sd = { w, h, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0 };
    ID3D11Texture2D *st; D3D11_MAPPED_SUBRESOURCE m; double s[3] = {0}; int n = 0, nz = 0;
    ID3D11Device_CreateTexture2D(d, &sd, NULL, &st);
    ID3D11DeviceContext_CopyResource(c, (ID3D11Resource *)st, (ID3D11Resource *)tex);
    if (SUCCEEDED(ID3D11DeviceContext_Map(c, (ID3D11Resource *)st, 0, D3D11_MAP_READ, 0, &m))) {
        for (UINT y = 0; y < h; y += 16) for (UINT x = 0; x < w; x += 16) { BYTE *p = (BYTE *)m.pData + y * m.RowPitch + x * 4; s[0] += p[0]; s[1] += p[1]; s[2] += p[2]; if (p[0] | p[1] | p[2]) nz++; n++; }
        ID3D11DeviceContext_Unmap(c, (ID3D11Resource *)st, 0);
    }
    printf("  %s: consumer texture mean B=%.1f G=%.1f R=%.1f nonblack=%d/%d\n", tag, s[0]/n, s[1]/n, s[2]/n, nz, n);
    ID3D11Texture2D_Release(st);
}
int main(int argc, char **argv) {
    WCHAR url[2048]; notify nt = { { &vt } }; IMFMediaEngineClassFactory *f; IMFAttributes *a; IMFMediaEngine *e; HRESULT hr;
    ID3D11DeviceContext *cm, *cu; ID3D11Device *dm, *du; ID3D11Device1 *du1; IMFDXGIDeviceManager *mgr; UINT token;
    if (argc < 3) { printf("usage: bridgetest plain|bridge URL\n"); return 1; }
    MultiByteToWideChar(CP_ACP, 0, argv[2], -1, url, 2048);
    CoInitializeEx(NULL, COINIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_FULL);
    du = mkdev(&cu, FALSE);   /* "Unity" device, created first */
    if (!strcmp(argv[1], "bridge")) {
        HMODULE m = LoadLibraryA("rebornmf.dll"); BOOL (WINAPI *inst)(void) = m ? (void *)GetProcAddress(m, "RebornBridgeInstall") : NULL;
        printf("bridge install: %d\n", inst ? inst() : -1);
    }
    dm = mkdev(&cm, TRUE);    /* AVPro's own MF device */
    MFCreateDXGIDeviceManager(&token, &mgr); IMFDXGIDeviceManager_ResetDevice(mgr, (IUnknown *)dm, token);
    CoCreateInstance(&CLSID_MFMediaEngineClassFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IMFMediaEngineClassFactory, (void **)&f);
    MFCreateAttributes(&a, 3);
    IMFAttributes_SetUnknown(a, &MF_MEDIA_ENGINE_CALLBACK, (IUnknown *)&nt.iface);
    IMFAttributes_SetUnknown(a, &MF_MEDIA_ENGINE_DXGI_MANAGER, (IUnknown *)mgr);
    IMFAttributes_SetUINT32(a, &MF_MEDIA_ENGINE_VIDEO_OUTPUT_FORMAT, DXGI_FORMAT_B8G8R8A8_UNORM);
    IMFMediaEngineClassFactory_CreateInstance(f, 0, a, &e);
    IMFMediaEngine_SetSource(e, SysAllocString(url)); IMFMediaEngine_Play(e);
    const char *mode = argc > 5 ? argv[5] : "";
    if (!strcmp(mode, "early")) printf("early seek to 100: hr=%08lx time %.2f\n", IMFMediaEngine_SetCurrentTime(e, 100.0), IMFMediaEngine_GetCurrentTime(e));
    for (int i = 0; i < 200 && !loaded && !err; i++) Sleep(50);
    DWORD w = 0, h = 0; IMFMediaEngine_GetNativeVideoSize(e, &w, &h); printf("size %lux%lu\n", w, h); if (!w) return 1;
    D3D11_TEXTURE2D_DESC td = { w, h, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0,
                                D3D11_RESOURCE_MISC_SHARED_NTHANDLE | D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX };
    ID3D11Texture2D *src, *dst = NULL; IDXGIResource1 *r; HANDLE hs = NULL; IDXGIKeyedMutex *ks, *kd;
    hr = ID3D11Device_CreateTexture2D(dm, &td, NULL, &src); printf("producer texture hr=%08lx\n", hr);
    ID3D11Texture2D_QueryInterface(src, &IID_IDXGIResource1, (void **)&r);
    hr = IDXGIResource1_CreateSharedHandle(r, NULL, 0x10000000, NULL, &hs); printf("CreateSharedHandle hr=%08lx\n", hr);
    ID3D11Device_QueryInterface(du, &IID_ID3D11Device1, (void **)&du1);
    hr = ID3D11Device1_OpenSharedResource1(du1, hs, &IID_ID3D11Texture2D, (void **)&dst); printf("OpenSharedResource1 hr=%08lx\n", hr);
    if (hs) CloseHandle(hs);
    if (!dst) return 1;
    ID3D11Texture2D_QueryInterface(src, &IID_IDXGIKeyedMutex, (void **)&ks);
    ID3D11Texture2D_QueryInterface(dst, &IID_IDXGIKeyedMutex, (void **)&kd);
    {   /* the same keyed mutex through IDXGIResource1 (DXVK-macOS has none: the bridge's own) */
        IDXGIKeyedMutex *k2 = NULL; IUnknown *u1 = NULL, *u2 = NULL;
        hr = IDXGIResource1_QueryInterface(r, &IID_IDXGIKeyedMutex, (void **)&k2);
        if (k2) { IDXGIKeyedMutex_QueryInterface(k2, &IID_IUnknown, (void **)&u1); ID3D11Texture2D_QueryInterface(src, &IID_IUnknown, (void **)&u2); }
        printf("keyed mutex via IDXGIResource1: hr=%08lx, same as the texture's %d, same object %d\n", hr, k2 == ks, u1 && u1 == u2);
        if (u1) IUnknown_Release(u1); if (u2) IUnknown_Release(u2); if (k2) IDXGIKeyedMutex_Release(k2);
    }
    if (!ks || !kd) { printf("no keyed mutex: producer %p, consumer %p\n", (void *)ks, (void *)kd); return 1; }
    RECT rc = { 0, 0, w, h }; MFARGB bk = { 0, 0, 0, 255 }; LONGLONG pts; int frames = 0;
    int iv = argc > 3 ? atoi(argv[3]) : 50, n = 4000 / iv;
    for (int i = 0; i < n; i++) {
        Sleep(iv);
        if (argc > 4 && i == n / 2) { double before = IMFMediaEngine_GetCurrentTime(e); if (!strcmp(mode, "paused")) { IMFMediaEngine_Pause(e); Sleep(200); printf("paused at %.2f\n", IMFMediaEngine_GetCurrentTime(e)); }
            hr = IMFMediaEngine_SetCurrentTime(e, atof(argv[4]));
            if (!strcmp(mode, "paused")) { Sleep(300); printf("still paused: time %.2f\n", IMFMediaEngine_GetCurrentTime(e)); IMFMediaEngine_Play(e); } printf("seek to %s from %.2f: hr=%08lx\n", argv[4], before, hr); }
        if (argc > 4 && i == n / 2 + 500 / iv) printf("0.5s after seek: time %.2f seeking %d\n", IMFMediaEngine_GetCurrentTime(e), IMFMediaEngine_IsSeeking(e));
        if (IMFMediaEngine_OnVideoStreamTick(e, &pts) == S_OK) {
            IDXGIKeyedMutex_AcquireSync(ks, 0, 100);
            if (SUCCEEDED(IMFMediaEngine_TransferVideoFrame(e, (IUnknown *)src, NULL, &rc, &bk))) frames++;
            IDXGIKeyedMutex_ReleaseSync(ks, 1);
        }
        IDXGIKeyedMutex_AcquireSync(kd, 1, 100);   /* consumer side (render thread in AVPro) */
        if (i > n / 2 - 30 && i % (250 / iv) == 0) { LONGLONG p2 = 0; HRESULT h2 = IMFMediaEngine_OnVideoStreamTick(e, &p2); printf("  i=%d time %.2f frame %.2f (%08lx)\n", i, IMFMediaEngine_GetCurrentTime(e), p2 / 1e7, h2); }
        if (i == n / 2 - 1) sample(du, cu, dst, w, h, "t=2s");
        IDXGIKeyedMutex_ReleaseSync(kd, 0);
    }
    sample(du, cu, dst, w, h, "t=4s");
    printf("frames transferred on the producer device: %d\n", frames);
    IMFMediaEngine_Shutdown(e); IMFMediaEngine_Release(e);
    IDXGIKeyedMutex_Release(ks); IDXGIKeyedMutex_Release(kd); IDXGIResource1_Release(r);
    printf("src refs left: %lu, dst refs left: %lu\n", ID3D11Texture2D_AddRef(src) - 2, ID3D11Texture2D_AddRef(dst) - 2);
    ID3D11Texture2D_Release(src); ID3D11Texture2D_Release(dst);
    ID3D11DeviceContext_ClearState(cu); ID3D11DeviceContext_Flush(cu); ID3D11DeviceContext_ClearState(cm); ID3D11DeviceContext_Flush(cm);
    Sleep(1500); printf("released\n");
    ID3D11Texture2D_Release(dst); ID3D11Texture2D_Release(src);   /* watchers fire here */
    Sleep(200);
    return 0;
}
