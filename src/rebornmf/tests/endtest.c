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
/* Scenarios from the 17:54 game session: a TV whose video already ended.
   endtest URL rewind|scrub|startend */
static IMFMediaEngine *e; static ID3D11Texture2D *src; static IDXGIKeyedMutex *ks; static RECT rc; static MFARGB bk = { 0, 0, 0, 255 };
static int newframes; static LONGLONG lastpts = -1;
static void pump(int ms, const char *tag) {
    for (int t = 0; t < ms; t += 20) {
        LONGLONG pts;
        if (IMFMediaEngine_OnVideoStreamTick(e, &pts) == S_OK) {
            IDXGIKeyedMutex_AcquireSync(ks, 0, 100);
            if (SUCCEEDED(IMFMediaEngine_TransferVideoFrame(e, (IUnknown *)src, NULL, &rc, &bk)) && pts != lastpts) { newframes++; lastpts = pts; }
            IDXGIKeyedMutex_ReleaseSync(ks, 1);
        }
        Sleep(20);
    }
    printf("  %-14s time %7.2f paused %d ended %d seeking %d frame %7.2f new frames %d\n", tag, IMFMediaEngine_GetCurrentTime(e),
           IMFMediaEngine_IsPaused(e), IMFMediaEngine_IsEnded(e), IMFMediaEngine_IsSeeking(e), lastpts / 1e7, newframes);
    newframes = 0;
}
int main(int argc, char **argv) {
    WCHAR url[2048]; notify nt = { { &vt } }; IMFMediaEngineClassFactory *f; IMFAttributes *a; ID3D11DeviceContext *cm, *cu; ID3D11Device *dm, *du;
    IMFDXGIDeviceManager *mgr; UINT token; const char *mode = argv[2];
    MultiByteToWideChar(CP_ACP, 0, argv[1], -1, url, 2048);
    CoInitializeEx(NULL, COINIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_FULL);
    du = mkdev(&cu, FALSE);
    { HMODULE m = LoadLibraryA("rebornmf.dll"); BOOL (WINAPI *inst)(void) = m ? (void *)GetProcAddress(m, "RebornBridgeInstall") : NULL; printf("bridge install: %d\n", inst ? inst() : -1); }
    dm = mkdev(&cm, TRUE);
    MFCreateDXGIDeviceManager(&token, &mgr); IMFDXGIDeviceManager_ResetDevice(mgr, (IUnknown *)dm, token);
    CoCreateInstance(&CLSID_MFMediaEngineClassFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IMFMediaEngineClassFactory, (void **)&f);
    MFCreateAttributes(&a, 3);
    IMFAttributes_SetUnknown(a, &MF_MEDIA_ENGINE_CALLBACK, (IUnknown *)&nt.iface);
    IMFAttributes_SetUnknown(a, &MF_MEDIA_ENGINE_DXGI_MANAGER, (IUnknown *)mgr);
    IMFAttributes_SetUINT32(a, &MF_MEDIA_ENGINE_VIDEO_OUTPUT_FORMAT, DXGI_FORMAT_B8G8R8A8_UNORM);
    IMFMediaEngineClassFactory_CreateInstance(f, 0, a, &e);
    IMFMediaEngine_SetSource(e, SysAllocString(url));
    if (strcmp(mode, "startend")) IMFMediaEngine_Play(e);
    for (int i = 0; i < 200 && !loaded && !err; i++) Sleep(50);
    DWORD w = 0, h = 0; IMFMediaEngine_GetNativeVideoSize(e, &w, &h); printf("size %lux%lu\n", w, h); if (!w) return 1;
    D3D11_TEXTURE2D_DESC td = { w, h, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0 };
    ID3D11Device_CreateTexture2D(dm, &td, NULL, &src); ks = NULL;
    { static IDXGIKeyedMutex *dummy; (void)dummy; }
    td.MiscFlags = D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX; ID3D11Texture2D_Release(src); ID3D11Device_CreateTexture2D(dm, &td, NULL, &src);
    ID3D11Texture2D_QueryInterface(src, &IID_IDXGIKeyedMutex, (void **)&ks);
    rc.right = w; rc.bottom = h;
    double dur = IMFMediaEngine_GetDuration(e);
    printf("duration %.2f, mode %s\n", dur, mode);
    if (!strcmp(mode, "startend")) {
        pump(500, "loaded");
        IMFMediaEngine_SetCurrentTime(e, dur);
        IMFMediaEngine_Play(e);
        for (int i = 0; i < 8; i++) pump(500, "after start");
        return 0;
    }
    pump(1000, "playing");
    IMFMediaEngine_SetCurrentTime(e, dur - 1.5);
    for (int i = 0; i < 8 && !IMFMediaEngine_IsEnded(e); i++) pump(500, "near end");
    pump(500, "ended?");
    IMFMediaEngine_SetCurrentTime(e, dur);
    pump(300, "seek to end");
    if (!strcmp(mode, "rewind")) IMFMediaEngine_SetCurrentTime(e, 10.0);
    else for (int i = 0; i < 65; i++) { IMFMediaEngine_SetCurrentTime(e, 125.91 - i * 125.91 / 60 > 0 ? 125.91 - i * 125.91 / 60 : 0); Sleep(15); }
    for (int i = 0; i < 8; i++) pump(500, "after rewind");
    return 0;
}
