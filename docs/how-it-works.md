# How it works

Match3D Reborn is a Windows game: a .NET 10 launcher (`Match3D Reborn.exe`) that updates and
starts a Unity game whose code lives in `Match3D.Native.dll` (IL2CPP) and `GameAssembly.dll`. On
Linux it runs under Wine, but out of the box five things go wrong. This page explains each one and
what the patch does about it.

## 1. The game freezes at startup on current Wine and Proton

`GameAssembly.dll` has an anti-tamper TLS callback (the official 3DXChat has the same one, and
freezes the same way):

- It remaps its own image, locks the pages with `NtLockVirtualMemory` and removes itself from the
  loader's module list.
- Before doing that, it checks whether its pages are already locked, using the `Locked` bit of
  `MemoryWorkingSetExInformation`. Wine never reports that bit, and locking more than the 8 MB
  memlock limit fails anyway.
- Windows (and Wine 8.4 and newer) call TLS callbacks for DLLs loaded with `LoadLibrary` on every
  new thread. So the callback runs its whole routine again, then loops forever looking for its own
  (already removed) module-list entry while holding the loader lock. Every other thread waits.

Wine 8.1, 8.2 and 8.3 don't call TLS callbacks for DLLs loaded with `LoadLibrary`. Commit
`a30a5287` (Wine 8.1) inverted a check in `MODULE_InitDLL`. Commit `1833887` ("ntdll: Fix
inverted TlsIndex check", Wine 8.4, bug 54539) put it back. So the callback runs once and the game
starts. WineHQ bug 57162 reports the same pattern for 3DXChat: it works only on 8.3.

**What the patcher does:** it installs Kron4ek's `wine-8.3-amd64` build into Lutris (checksum
pinned in `manifest.json`) and makes the game's Lutris entry use it.

A proper fix for newer Wine would be for `ntdll` to report `Locked` for pages locked with
`NtLockVirtualMemory`, and to tolerate `RLIMIT_MEMLOCK`. A smaller one is to skip TLS callbacks for
`GameAssembly.dll` only (see [macos.md](macos.md)). Neither is done yet.

## 2. The launcher fails with crypto error 0x80090029

The launcher imports its EC P-256 update-signing key with `NCryptImportKey` and a curve-name
parameter. Wine supports that only from 11.20 on, so Wine 8.3 fails.

**What the patcher does:** `src/ncrypt/main.c` is Wine 11.23's `dlls/ncrypt/main.c`, unchanged,
built as a native Windows DLL with MinGW (`shim/` holds two small headers that replace Wine's
internal ones). The patcher copies it into the prefix's `system32` and the Lutris entry sets the DLL
override `ncrypt=n,b`.

## 3. Wine 8.3 needs a few prefix tweaks

| Setting | Why |
| --- | --- |
| `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` | Wine 8.3 has no `icu.dll`; .NET can't start without it otherwise |
| `DOTNET_EnableWriteXorExecute=0` | otherwise the .NET runtime crashes (0x80131506) |
| Launcher reports Windows 8.1 (`AppDefaults\Match3D Reborn.exe`) | WinForms otherwise calls `user32.GetThreadDpiHostingBehavior`, which Wine 8.3 lacks |
| A drive letter for the folder that holds the game | from `Z:\` the updater refuses: "Update paths cannot cross symbolic links or junctions" |
| DXVK 2.6.2 | Direct3D 11 over Vulkan. The patcher installs it into Lutris's runtime folder if Lutris doesn't have it |

The environment variables, DLL override and DXVK version are in the Lutris entry. The Windows
version and the drive letter are in the prefix.

## 4. TVs never play

Reborn's in-game TVs (and the login background video) use AVPro Video.

1. The Reborn runtime tells AVPro to use its **WinRT** backend. That backend needs Windows 10 media
   classes (`Windows.Media.Playback.MediaPlayer`, `AdaptiveMediaSource`, `Windows.Web.Http`) that no
   Wine version has, so the TV stays on "Loading video..." forever.
2. AVPro's **MediaFoundation** backend works in Wine 8.3, but Wine can't open `http://` URLs there
   (`MFCreateUrlmonSchemePlugin` is a stub), and no Wine version plays HLS (`.m3u8`), which is what
   YouTube links become.
3. AVPro hands every frame from its own D3D11 device to Unity's through a shared texture. DXVK
   needs `VK_KHR_external_memory_win32` for that, which Wine 8.3 doesn't have, so the picture stays
   blank even when the video plays.
4. Reborn keeps every TV in a room at the same position by seeking. Wine 8.3's media engine doesn't
   support seeking (`SetCurrentTime` returns `E_NOTIMPL`).

**What the patcher does:** it installs `rebornmf.dll` (`src/rebornmf/`) and registers it as
MediaFoundation's first `file:` and `http:`/`https:` scheme handler. Nothing in the game folder is
changed.

- **Backend switch** (`rebornmf.c`). The `file:` handler passes every request on to Wine's own
  handler, but it makes the game load the DLL. Inside the game process the DLL waits for
  `Match3D.Native.dll` and changes the runtime's two "`videoApi = WinRT`" instructions to
  "`videoApi = MediaFoundation`" in memory. It patches only if it finds exactly those two
  instructions (a byte pattern). After a runtime update that changes them, it logs a warning and
  does nothing.
- **http/HLS.** For each TV URL the `http:` handler asks `reborn_tv_helper.py` (on
  `127.0.0.1:47851`) for a local file. The helper downloads the URL once with ffmpeg and remuxes it
  into an MP4 without re-encoding (HLS, including separate audio and video playlists, and plain MP4).
  The DLL then opens that file with Wine's MP4 support (GStreamer). The DLL starts the helper itself
  with the command stored in `HKCU\Software\Match3DRebornTV\HelperCommand`. Files are cached in
  `~/.cache/match3d-reborn-tv/` for a day (4 GB at most).
- **Picture** (`d3dbridge.c`). When DXVK can't create a shared texture, the DLL returns a stand-in
  handle, gives Unity's device its own texture, and copies each finished frame across, using AVPro's
  keyed-mutex calls as the signal. Copies go through three staging textures, so they don't stall the
  game, and unchanged frames aren't copied again. Only standard D3D11/DXGI calls are used.
- **Seeking** (`d3dbridge.c`). The DLL hooks Wine's media engine: a seek stops the media session
  and restarts it at the new position, and the player reports "seeking", then "seeked", as on
  Windows. A seek after the video ended plays on from the new position, and joining a room whose
  video has finished shows its last frame. The hook checks Wine 8.3's media engine layout on a test
  engine first and stays off if it doesn't match.

Limits: a TV starts once its whole video is downloaded (usually 2 to 3 seconds), and live streams
don't play.

## 5. WASD doesn't move you (in rooms you host)

Two separate problems, both fixed in `wasd.c`:

- **Stuck modifier keys.** Reborn's WASD movement reads keys through Unity's `Input.GetKey` and
  doesn't move while Ctrl or Alt counts as held. Unity keeps its own key state, so a missed key
  release under Wine (Alt after Alt+Tab, for example) blocked WASD. The DLL wraps the runtime's
  pointers to these Unity functions: a Ctrl/Alt that Unity reports held while Wine says it's up is
  ignored, and a movement key Wine sees held (with the game window in front) counts as held.
- **Rooms you host.** The movement code also refuses to run unless a flag in the game's `login`
  class is set, and that flag is 0 while you host the room you are in. This is Reborn's own check,
  not a Wine problem, and it blocks both moving and stopping. Moving doesn't need it: WASD sends the
  same walk command as clicking the floor. The DLL skips the check in both places in memory, or in
  neither if the code doesn't match. To keep Reborn's check, start the game with
  `REBORN_WASD_HOSTFIX=0` in the environment (Lutris: Configure > System options > Environment
  variables).

All addresses are for one runtime build and are checked against the code first. After a runtime
update that moves them, the DLL logs "runtime build differs" and does nothing.

## What the patcher writes where

| What | Where |
| --- | --- |
| Wine 8.3 | `<Lutris data>/runners/wine/wine-8.3-amd64/` |
| DXVK 2.6.2 (if Lutris doesn't have it) | `<Lutris data>/runtime/dxvk/v2.6.2/` |
| Lutris entry | a row in `<Lutris data>/pga.db` (backed up first as `pga.db.m3dr-backup-<time>`) and `<Lutris config>/games/match3d-reborn-<time>.yml` |
| Wine prefix | `~/Games/match3d-reborn-prefix/` by default; `ncrypt.dll` and `rebornmf.dll` in its `system32`, registry keys, a drive letter, and `m3dr-patch.json` (patch version) |
| Patch files and TV helper | `~/.local/share/m3dr-linux-patcher/` |

`<Lutris data>` is `~/.local/share/lutris` (Flatpak: `~/.var/app/net.lutris.Lutris/data/lutris`).
`<Lutris config>` is `~/.config/lutris` when that exists, otherwise `<Lutris data>`. The patcher
reads `lutris.conf` for a custom runner folder.

With the Flatpak Lutris, the game can't start host programs directly, so the TV helper is started
with `flatpak-spawn --host python3 ...`. That needs `python3` and `ffmpeg` on the host system.

## How "check" knows whether a game update broke something

`m3dr-patcher check` (and the end of every install and update) reads the game files and looks for
everything the DLL patches, without starting the game:

- the release ID and the SHA-256 of `Match3D.Native.dll`, compared with the builds listed under
  `tested_runtime` in `manifest.json`;
- the two `videoApi = WinRT` instructions (the same byte pattern the DLL uses);
- the five Unity function pointers the WASD fix wraps, and the call sites that use them;
- the bytes of the two host checks the WASD fix skips.

It then reads the newest game session in `rebornmf.log` and reports what the DLL actually did:
"TV video backend switched", "video picture bridge installed", "seeking added", "WASD works in rooms
you host", how many TV links opened and how many failed. If the game changed so that a fix no longer
applies, the DLL leaves that part alone (the game keeps working, just without that fix) and `check`
says which part.
