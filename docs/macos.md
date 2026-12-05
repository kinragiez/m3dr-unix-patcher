# Match3D Reborn on macOS

Research notes, December 2026. **Nothing here has been tested on a Mac.** Each claim is marked as
*verified* (backed by a source listed at the end) or *expected* (our reasoning from the Linux work).

## Summary

The startup freeze is not limited to Wine 9 and newer. WineHQ bug 57162 (3DXChat, same anti-tamper)
reports that the game fails on Wine 7.0, 7.0.2 and 7.22, hangs on 8.4 and 9.17, and works only on 8.3
*(verified)*. The Wine source explains why. Wine has called TLS callbacks for DLLs loaded later with
`LoadLibrary` for a long time. Commit `a30a5287` (first in Wine 8.1) inverted the check in
`MODULE_InitDLL`, so 8.1, 8.2 and 8.3 skipped every DLL TLS callback. Commit `1833887` ("ntdll: Fix
inverted TlsIndex check", first in Wine 8.4, bug 54539) restored them *(verified)*. **Only Wine 8.1–8.3
can start the game without a patch.** Every packaged Wine for macOS uses a version outside that range,
so all of them are expected to freeze.

| Route | Intel Mac | Apple Silicon | Wine base | Expected result |
|---|---|---|---|---|
| Boot Camp + Windows 10/11 | yes | no | none (real Windows) | Works. One 3DXChat user report; best option on Intel |
| Parallels Desktop (Windows VM) | PD 26 only | PD 27, Windows 11 ARM | none | Expected to work. DX 11.1 virtual GPU. Untested |
| VMware Fusion (Windows VM) | yes | yes, Windows 11 ARM | none | Expected to work. DX11. Untested |
| CrossOver 26.x (current) | yes (last version for Intel) | yes | Wine 11.0 | Freezes (TLS callback) |
| CrossOver 23.x | yes | yes | Wine 8.0.1 | Freezes (Wine 7.x–8.0 fail too) |
| CrossOver 27 (due early 2027) | no | yes | not published | Freezes unless CodeWeavers changes the loader |
| Whisky (archived 2025) | no | yes | CrossOver 22.1.1 (Wine 7.7) | Freezes |
| Apple Game Porting Toolkit / D3DMetal | no | yes | CrossOver 22.1.1 (Wine 7.7) | Freezes |
| Sikarugir (ex Kegworks / Wineskin) | yes | yes | engines: CX 19–24 (≤ Wine 9.0), Wine 10.0, 11.0 | Freezes with stock engines |
| Gcenx WineHQ builds (wine-devel 11.23) | yes | yes (Rosetta 2) | Wine 11.x | Freezes as shipped. **Best Wine base for a patched ntdll.dll** |
| Self-built Wine 8.3 for macOS | yes | yes (Rosetta 2) | Wine 8.3 | Expected to start the game. No binary exists; you must build it |
| UTM / VirtualBox | no | no | none | No usable D3D11 acceleration |

## Routes

### Boot Camp (Intel only)

Real Windows on the Mac hardware, so the anti-tamper, the D3D11 shared textures and AVPro's WinRT
video backend all behave as on a Windows PC. None of the Linux fixes are needed. Apple supports
Windows 10 only. Windows 11 needs a TPM workaround, and Windows 10 is out of mainstream support.
A CodeWeavers forum user ran 3DXChat on Windows 10 through Boot Camp "with no performance issues"
and called it the best option *(verified, 3DXChat)*. Not available on Apple Silicon.

### Parallels Desktop / VMware Fusion (Windows VM)

- **Apple Silicon:** Windows 11 ARM runs x64 programs through Microsoft's emulator. Parallels states
  3D support "at the level of DirectX 11.1" and warns that some recent AAA games won't start
  *(verified)*. Parallels Desktop 27 runs on Apple Silicon only. VMware Fusion advertises DirectX 11
  for Windows 11 on Arm guests *(verified)*. The game needs DX11 with Shader Model 5.0
  (3DXChat requirement), which is within those limits.
- **Intel:** Parallels Desktop 26 (the last version for Intel) or VMware Fusion with Windows 10/11 x64.
- Anti-tamper: this is the real Windows kernel, so `NtLockVirtualMemory` and the `Locked` bit work
  *(expected)*. Nobody has reported 3DXChat or Match3D Reborn under x64 emulation on Windows ARM
  *(not found)*. A CodeWeavers forum user reported serious slowness with VirtualBox *(verified,
  3DXChat)*.
- In-game TV: AVPro's WinRT backend should work as on Windows. Whether the virtual GPU driver
  supports keyed-mutex shared textures is unknown *(open)*.

### CrossOver (CodeWeavers, paid)

| Version | Wine base | Mac support |
|---|---|---|
| 22.1 | 7.7 | Intel + Apple Silicon |
| 23.x | 8.0.1 | Intel + Apple Silicon; D3DMetal added in 23.5 |
| 24.x | 9.0 | Intel + Apple Silicon |
| 25.x | 10.0 | adds DXMT and D3DMetal 2.1 |
| 26.x (current, 26.3.0) | 11.0 | Intel + Apple Silicon; D3DMetal 3.0, DXMT 0.72 |
| 27 (preview, release expected early 2027) | not published | Apple Silicon + macOS 14 or newer only, 64-bit bottles only, native ARM64 builds |

None of these use Wine 8.1–8.3, so all are expected to freeze. CrossOver 23 (Wine 8.0.1) is no
exception: Wine 8.0 has the same `TlsIndex != -1` check as 7.x, and bug 57162 shows 7.x failing.
CodeWeavers lists 3DXChat as "Unrated" on Mac *(verified)*. CrossOver bundles its own hacks, so a
CrossOver trial is cheap to try, but don't expect it to work.

### Whisky (discontinued)

Archived on GitHub. The developer stopped work in April 2025. Built on CrossOver 22.1.1 (Wine 7.7)
plus GPTK, Apple Silicon and macOS 14+ only *(verified)*. Wine 7.7 runs the TLS callback, so
Whisky is expected to freeze. The archived Mythic Engine was a WhiskyWine derivative too.

### Apple Game Porting Toolkit (D3DMetal)

Apple's Wine sources are the CrossOver 22.1.1 tarball (Wine 7.7). Gcenx's binary GPTK releases,
including 3.0-3 from March 2026, still use that source *(verified)*. Requires Apple Silicon and
macOS 14+. D3DMetal translates D3D11/D3D12 to Metal, 64-bit only. Expected to freeze. D3DMetal is
closed source and only ships inside CrossOver, GPTK and Sikarugir, so it can't be combined with a
self-built Wine 8.3.

### Sikarugir (formerly Kegworks, successor of Wineskin)

Wrapper maker by Gcenx and others. Requires macOS 14.6+, and Rosetta 2 on Apple Silicon. Graphics
options: DXMT (default for D3D10/11), DXVK (toggle), and D3DMetal (toggle, Apple Silicon only).
The current engine list is CX 19.0.2–24.0.7 (≤ Wine 9.0), Sikarugir 10.0 and 11.0. Older release
assets add CX 23.7.1 (Wine 8.0.1), WhiskyWine and GPTK 1.1 *(verified)*. None of these are 8.1–8.3,
so all are expected to freeze. A wrapper is a plain folder, though, so it is a good container for a
custom engine or a patched `ntdll.dll` (see below).

### Plain Wine builds (Gcenx / WineHQ, Homebrew)

- Gcenx publishes the official WineHQ macOS builds (`wine-devel-11.23-macos-x64.tar.xz`, Dec 2026).
  These are x86_64 and run under Rosetta 2 on Apple Silicon. The GitHub releases page now only
  holds 11.x builds. No 8.x build is published there or on dl.winehq.org, which stops at 5.7
  *(verified)*.
- Homebrew disabled the `wine-stable`, `wine@devel` and `wine@staging` casks on 2026-09-01
  because they fail the Gatekeeper check. Download the tarball by hand and clear the quarantine
  attribute *(verified)*.
- The wine-devel build is upstream Wine plus one win32u Vulkan patch (MacPorts overlay), built
  with GStreamer and MoltenVK *(verified)*. This matters for swapping in a patched `ntdll.dll`.
- **Self-built Wine 8.3:** you can build it with Gcenx's MacPorts overlay or by hand. Current Xcode
  needs at least the "Fix macOS build errors with Xcode 16" backport (Wine MR 5871) *(verified
  that the fix exists; expected that 8.3 needs it)*. Old Wine builds can also break on new macOS
  point releases. One report has Wine 8.0.1 crashing after macOS 26.5 *(anecdotal)*.

### D3D11 options on macOS

| Backend | Intel | Apple Silicon | Notes |
|---|---|---|---|
| DXVK-macOS 1.10.3 (Gcenx fork) + MoltenVK | yes | yes | Pinned at 1.10.3. Upstream DXVK 2.x (our 2.6.2) needs Vulkan features MoltenVK lacks (geometry shaders, transform feedback). Regressions with Wine ≥ 10.7 / MoltenVK 1.3 on some GPUs (bug 58265) |
| DXMT (Metal) | experimental: AMD 5000/6000, UHD 630, Iris Plus | yes | Needs macOS 14+ and Wine 8+. Needs `winemac.so` symbols visible (patch or build flag). Intel support planned for removal after macOS 28 ships |
| D3DMetal (Apple) | no | yes | Only inside CrossOver, GPTK and Sikarugir. Feature level 11.x is fine for Unity, but the Wine base freezes |
| wined3d (OpenGL) | yes | yes | macOS stops at OpenGL 4.1, which is not enough for full feature level 11. Not recommended *(expected)* |
| KosmicKrisp (Mesa Vulkan on Metal 4) | no | macOS 26+ | Vulkan 1.3/1.4 conformant. No reports of DXVK 2.x on it yet *(open)* |

Unity's D3D11 renderer runs on feature level 11.0. The TV picture bridge in `rebornmf.dll` uses only
standard D3D11/DXGI calls and only steps in when the backend can't create a real shared texture, so
it should work on any of these backends *(expected)*. The TV seeking hook is the Wine-specific part:
it hooks Wine 8.3's media engine and checks that engine's layout at startup. On another Wine version it
switches itself off (seeking then stays whatever that Wine provides) until someone checks it there.

### Rosetta 2 and the Intel cutoff

All Wine options above run x86_64 Wine through Rosetta 2 on Apple Silicon. CrossOver 27's ARM64
build is the exception. Apple: "macOS 27: Final release to support Rosetta". After that, only "older,
unmaintained gaming titles that rely on Intel-based frameworks" keep it *(verified)*. Whether x86_64
Wine qualifies is unclear. macOS 26 Tahoe is the last macOS for Intel Macs. CrossOver 27 and
Parallels 27 have dropped Intel *(verified)*.

## What carries over from the Linux setup

| Linux fix | Wine on macOS | Windows VM / Boot Camp |
|---|---|---|
| Wine 8.3 base (TLS callbacks skipped) | must self-build 8.3, or patch `ntdll.dll` in a newer Wine | not needed |
| `ncrypt.dll` (Wine 11.23 source, `ncrypt=n,b`) | carries over to 8.3 (PE DLL). Expected not to be needed on Wine 11.23, its source version | not needed |
| `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1`, `DOTNET_EnableWriteXorExecute=0` | carry over | not needed |
| Launcher reports Windows 8.1 | carries over (winecfg per-app) | not needed |
| Game folder on a non-Z: drive letter | carries over (`dosdevices/m:` symlink) | not needed |
| DXVK 2.6.2 | does not carry over. Use DXVK-macOS 1.10.3 or DXMT | not needed |
| `rebornmf.dll` WinRT→MF switch for AVPro | carries over (in-memory patch, PE) | not needed (WinRT works) |
| `rebornmf.dll` shared-texture bridge | carries over: standard D3D11/DXGI calls only (see above) | not needed |
| MF→GStreamer playback, TV seeking hook | GStreamer: Gcenx builds link it; a self-built 8.3 must too. The seeking hook is tied to Wine 8.3's media engine (see above) | not needed |
| ffmpeg/python HLS→MP4 helper | needs a macOS port (Homebrew `ffmpeg`, `python3`, macOS paths) | not needed |

## Recommended steps

### Intel Mac

1. **Boot Camp (most likely to work).** Run Boot Camp Assistant, install Windows 10 (Apple's
   supported version) or Windows 11 with a TPM workaround, install the Boot Camp drivers, then
   install the launcher from match3d.top as on any Windows PC.
2. **Windows VM, if you can't dual-boot.** Parallels Desktop 26 or VMware Fusion with Windows 11
   x64. Turn on 3D acceleration, give the VM 8 GB RAM, install the launcher. Expected to work,
   untested. Expect lower GPU performance than Boot Camp.
3. **Wine (experimental, unverified).** Use the patched-ntdll recipe below with DXVK-macOS 1.10.3.
   DXMT is an alternative on Radeon Pro 5000/6000 GPUs.

### Apple Silicon Mac

1. **Parallels Desktop 27 + Windows 11 ARM (most likely to work).** Create the VM from Parallels'
   built-in Windows 11 download and keep 3D acceleration on. Install the x64 launcher; Windows
   emulates it. Untested, but no Wine-specific problem applies. VMware Fusion (free for personal
   use) is the fallback.
2. **Wine (experimental, unverified).** The patched-ntdll recipe below, under Rosetta 2, with
   DXVK-macOS or DXMT for D3D11. CrossOver, Whisky, GPTK and stock Sikarugir engines are expected
   to freeze. Don't spend money on CrossOver for this game until the TLS problem is solved.

### Wine recipe (both architectures; needs a file the project does not ship yet)

1. **Build a patched `ntdll.dll`.** Use the same Wine 11.23 source tree we already use for
   `ncrypt.dll`. In `MODULE_InitDLL` (`dlls/ntdll/loader.c`), skip `call_tls_callbacks()` for
   `GameAssembly.dll` only. Optionally gate it on an env var such as
   `WINE_SKIP_TLS_CALLBACKS=GameAssembly.dll`. This copies what 8.1–8.3 did for every DLL.
   **Test on Linux first.** If Wine 11.23 plus this one change runs the game there, the Mac route
   is viable.
2. Apple Silicon only: `softwareupdate --install-rosetta --agree-to-license`.
3. Download `wine-devel-11.23-macos-x64.tar.xz` from Gcenx/macOS_Wine_builds and install the
   GStreamer runtime from gstreamer.freedesktop.org. Move `Wine Devel.app` to `/Applications`, then run
   `xattr -dr com.apple.quarantine "/Applications/Wine Devel.app"`.
4. Replace `ntdll.dll` under `Wine Devel.app/Contents/Resources/wine/lib/wine/x86_64-windows/`
   (check the path in your copy) with the patched build. The Wine versions must match exactly.
   Use wine-devel, not wine-staging, which patches ntdll.
5. `export WINEPREFIX=~/m3dr; wineboot -u`. Link the game folder as a drive:
   `ln -s ~/Games/Match3D-Reborn "$WINEPREFIX/dosdevices/m:"`.
6. D3D11: copy DXVK-macOS 1.10.3 `x64/*.dll` to `system32`, set `d3d11,d3d10core` to native (both
   are required).
7. In winecfg, set the launcher exe to Windows 8.1. Then run from `M:` with
   `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1 DOTNET_EnableWriteXorExecute=0`.
   Wine 11.23 has the EC `NCryptImportKey`, so our `ncrypt.dll` should not be needed.
8. Copy `rebornmf.dll` and the TV helper over only after the game itself starts.

Fallback if Wine 11 has other problems: build Wine 8.3 on macOS (x86_64, with GStreamer and the
Xcode 16 fix) and use the Linux file set unchanged, except DXVK.

## Open questions / untested

- Does Match3D Reborn's anti-tamper match 3DXChat's in every respect? Bug 57162 fits our Linux
  diagnosis (critical-section timeout, TLS callback), but nobody has tested it on a Mac.
- Quick Linux check of the version window: Wine 8.0 (or Proton 8.0) and 8.4 should both freeze;
  8.1, 8.2 and 8.3 should work.
- Does Wine 11.x run the game once the TLS callback is skipped? Untested anywhere.
- Does the anti-tamper's image remap work under Rosetta 2? On Windows ARM x64 emulation?
- CrossOver 26 with a patched `ntdll.dll` built from CrossOver 26 sources would add D3DMetal and DXMT.
  Unknown: whether CrossOver's own patches change `loader.c`, and whether editing the signed app
  bundle trips Gatekeeper.
- Does Gcenx's wine-devel build expose the `winemac.so` symbols DXMT needs?
- An in-process fix that removes the Wine dependency: hook `NtQueryVirtualMemory` from
  `rebornmf.dll` to report `Locked` for ranges passed to `NtLockVirtualMemory`. Only works if the
  anti-tamper calls ntdll exports rather than raw syscalls, and if our DLL loads before
  `GameAssembly.dll`.
- Parallels/VMware: do keyed-mutex shared textures (AVPro TV) work on their virtual GPU drivers?
- 3DXChat official Mac support: none found. The FAQ on 3dxchat.com says "macOS, Android and iOS
  are not supported". The 3dxforum "Big Sur" thread linked from CodeWeavers could not be read.

## Sources

- WineHQ bug 57162, 3DXChat fails on Wine 8.4+: https://bugs.winehq.org/show_bug.cgi?id=57162
- WineHQ bug 54539, TlsIndex regression fixed in 8.4: https://bugs.winehq.org/show_bug.cgi?id=54539
- Wine commit a30a5287 (in 8.1): https://github.com/wine-mirror/wine/commit/a30a5287f06ccf56a1d7184e8c22ea9e79e9efaf
- Wine commit 1833887 (in 8.4): https://github.com/wine-mirror/wine/commit/1833887428f7539681ebbc1c893a4ec85cc1ea88
- `loader.c` at wine-7.7 / 8.0 / 8.1 / 8.3 / 8.4 / 9.0 tags: https://github.com/wine-mirror/wine/blob/wine-8.3/dlls/ntdll/loader.c
- CrossOver versions and Wine bases: https://en.wikipedia.org/wiki/CrossOver_(software)
- CrossOver 26 (Wine 11.0, D3DMetal 3.0, DXMT 0.72): https://phoronix.com/news/crossover-26
- CrossOver 27 plans: https://www.codeweavers.com/blog/mjohnson/2026/6/11/whats-in-and-whats-out-for-crossover-27
- CrossOver ARM64 preview: https://www.iphonote.com/actu/386041/crossover-27-arm64-natif-mac-apple-silicon
- CrossOver 3DXChat page (Mac: Unrated): https://www.codeweavers.com/compatibility/crossover/3dxchat
- CrossOver 3DXChat forum (Boot Camp / VirtualBox reports; read through search excerpts only): https://www.codeweavers.com/compatibility/crossover/forum/3dxchat?msg=269158
- Whisky repo (archived, CrossOver 22.1.1): https://github.com/Whisky-App/Whisky
- Whisky shutdown: https://www.macrumors.com/2025/04/23/whisky-ends-mac-gaming-tool-crossover/
- Apple GPTK formula (crossover-sources-22.1.1): https://github.com/apple/homebrew-apple/blob/2bc44284e24d39ed64d6f492a0e1f4c47a5ced08/Formula/game-porting-toolkit.rb
- Gcenx GPTK binary releases: https://github.com/Gcenx/game-porting-toolkit/releases
- Sikarugir: https://github.com/Sikarugir-App/Sikarugir
- Sikarugir engines: https://github.com/Sikarugir-App/Engines
- Gcenx WineHQ macOS builds: https://github.com/Gcenx/macOS_Wine_builds
- Gcenx MacPorts overlay (wine-devel Portfile): https://github.com/Gcenx/macports-wine
- Homebrew wine-stable cask (disabled): https://formulae.brew.sh/cask/wine-stable
- WineHQ bug 58946, Homebrew casks disabled: https://bugs.winehq.org/show_bug.cgi?id=58946
- MacPorts Xcode 16 build fix (MR 5871): https://github.com/macports/macports-ports/commit/d2b0ec2f4f49
- WineHQ macOS package pool (ends at 5.7): https://dl.winehq.org/wine-builds/macosx/pool/
- DXMT requirements: https://github.com/3Shain/dxmt/wiki/Device-System-Runtime-Specifications
- DXMT install guide: https://github.com/3Shain/dxmt/wiki/DXMT-Installation-Guide-for-Geeks
- DXVK-macOS: https://github.com/Gcenx/DXVK-macOS
- WineHQ bug 58265, DXVK-macOS on Wine ≥ 10.7: https://bugs.winehq.org/show_bug.cgi?id=58265
- KosmicKrisp: https://docs.mesa3d.org/drivers/kosmickrisp.html
- Apple Rosetta notice: https://developer.apple.com/news/?id=w5ngl9k2
- Parallels limitations on Apple Silicon (DirectX 11.1): https://kb.parallels.com/en/129497
- Parallels Desktop 27 drops Intel: https://kb.parallels.com/en/131175
- VMware Fusion DX11 on Windows 11 Arm: https://blogs.vmware.com/teamfusion/?p=3072
- Apple Boot Camp (Windows 10): https://support.apple.com/102622
- 3DXChat FAQ (macOS not supported) and requirements: https://www.3dxchat.com/ , https://3dxchat.com/support/
- Wine 8.0.1 on macOS 26.5 report (anecdotal): https://www.mql5.com/en/forum/509934
