# Match3D Reborn on a Mac

`m3dr-patcher-macos` sets up the Windows version of Match3D Reborn on a Mac with Wine 11.23 and the
same patch as on Linux. It works on Intel Macs and on Apple Silicon (through Rosetta 2).

**This is a test version.** On the first Mac test (Apple Silicon, A18 Pro) the game ran and
rooms loaded, but their lighting was darker than on Linux and the game stuttered. More tests,
especially on other Macs, show how much of that is the setup and how much the hardware.
[docs/macos.md](../docs/macos.md) explains the setup, what's known not to work, and the other ways
to play on a Mac.

## What it does

1. Checks the Mac: macOS 10.15 or newer, and Rosetta 2 on Apple Silicon (it offers to install it).
2. Gets python3: if the Mac has none, a private copy of Python 3.13 (python-build-standalone,
   25 MB, checksum-pinned) goes into the patcher's own folder. No installer, no password.
3. Finds the game: it opens match3d.top and waits until the ZIP is in Downloads (or Safari has
   unpacked it), then unpacks it to `~/Games/Match3D-Reborn`.
4. Downloads Wine 11.23 for macOS (Gcenx's WineHQ build, 220 MB) and puts the patch's
   `ntdll.dll` into it. Without that file the game freezes at startup.
5. Downloads DXVK-macOS 1.10.3 (Direct3D 11 through Vulkan and MoltenVK).
6. Creates the Wine prefix `~/Games/match3d-reborn-prefix` and applies the patch: the TV video
   fixes, the WASD fixes, the launcher settings, and a drive letter for the game folder.
7. Creates the app **Match3D Reborn** in `~/Applications` (find it in Launchpad or Spotlight).

Your game folder is never changed. The patcher's own files are in
`~/Library/Application Support/m3dr-unix-patcher` (Wine, DXVK, the TV helper, logs, settings).

## Install

1. Open Terminal (Applications > Utilities), paste this line and press Enter:

   ```bash
   curl -fLO https://github.com/kinragiez/m3dr-unix-patcher/releases/latest/download/m3dr-patcher-macos && bash m3dr-patcher-macos
   ```

2. When match3d.top opens in your browser, click **Download for Windows**. The patcher notices
   the download by itself. If you downloaded the game before, it finds it straight away.
3. Answer its questions; Enter takes the suggested answer. It may:
   - on Apple Silicon, offer to install Rosetta 2 (asks for your Mac password);
   - make macOS ask whether Terminal may access your Downloads folder. Allow it;
   - offer to install ffmpeg with Homebrew. TVs need it to play links; everything else works
     without it.
4. At the end it offers to start the game. Later, start it from the app **Match3D Reborn**
   (Launchpad, Spotlight) or with `bash m3dr-patcher-macos run`. The first start is slow: Rosetta
   translates Wine, and DXVK compiles shaders. Log in as usual.

Paste the same line again to check the setup after a game update or to get a newer patch.

A test kit (a ZIP with `m3dr-patcher-macos` and a `patch` folder) works the same way: unpack it,
open Terminal, type `cd ` (with a space), drag the `m3dr-mac-test` folder into the window, press
Enter and run `bash m3dr-patcher-macos`. The patcher then uses the `patch` folder next to it.

## What to look at

- Does the launcher window open? Does it log you in and start the game?
- Does the game window appear and show the login screen and a room correctly?
- WASD movement, also in a room you host.
- TVs. **The TV picture probably won't show** with DXVK-macOS: it lacks the shared-texture
  locking (`IDXGIKeyedMutex`) that the game's video player uses. Note whether sound plays.

Then run:

```bash
bash m3dr-patcher-macos check
bash m3dr-patcher-macos report
```

`check` shows what the patch did in the last session. `report` makes a `.tar.gz` in your home
folder with the logs. Look through it before sharing: it can contain your Reborn user name, room
names and folder names.

## If the game doesn't start or draws wrongly

First compare the game's own graphics settings with another computer's: a new install starts
with the game's defaults.

Rooms that stay dark whatever the settings are the known lighting problem (see
[docs/macos.md](../docs/macos.md#lighting)). The launcher already sets the DXVK and MoltenVK
options that helped on the test Mac. If you try others, put them into `extra-env` and note which
ones change the room.

For less stutter, lower the game's graphics settings. `DXVK_ASYNC=1` in `extra-env` stutters
less, but leaves objects out until their shaders are built.

Wine's own Direct3D through OpenGL (`renderer wined3d`) doesn't work: the game stops with a
graphics error, because macOS has only OpenGL 4.1. Its Vulkan variant is still untested:

```bash
bash m3dr-patcher-macos renderer wined3d-vulkan
bash m3dr-patcher-macos renderer dxvk
```

The second one switches back to DXVK. The log of the last start is
`~/Library/Application Support/m3dr-unix-patcher/logs/wine.log` (and `wine.log.1` for the start
before). Extra settings for the game go into `extra-env` in that folder, one `NAME=value` per line,
for example `DXVK_HUD=fps` or `WINEDEBUG=+loaddll`.

To remove everything: `bash m3dr-patcher-macos uninstall` (asks about each part).

## With Claude Code on the Mac

Start Claude Code in the folder that holds `m3dr-patcher-macos` and ask it to run
`bash m3dr-patcher-macos check` and read the logs named above. The patcher asks questions, so run `install` yourself or with
`--yes` (takes the defaults). Never give Claude your game password: log in to the game yourself.

## Notes for development

- Wine: `wine-devel-11.23-macos-x64.tar.xz` from Gcenx/macOS_Wine_builds. Only
  `Wine Devel.app/Contents/Resources/wine` is kept (its libraries are found relative to it). It
  bundles MoltenVK, the Vulkan loader, GStreamer (with libav, isomp4, applemedia) and Wine Mono, so
  nothing else needs installing.
- The patch's `ntdll.dll` (MinGW build of Wine 11.23 plus `src/ntdll/`) matches Gcenx's own
  `ntdll.dll`: the same 1481 exports and the same system call numbers.
- DXMT doesn't work with this Wine build: `winemetal.so` looks up `macdrv_functions`,
  `macdrv_view_create_metal_view` and others with `dlsym`, and this build's `winemac.so` exports
  only `__wine_unix_call_funcs`. Sikarugir's engines may export them.
- DXVK-macOS 1.10.3's release notes: d3d9 and dxgi were removed "as they shouldn't be used on
  macOS", so DXVK's `d3d11.dll` runs with Wine's `dxgi.dll` (`d3d11,d3d10core=n,b`).
- python3: the patcher's private copy (`$M3DR_HOME/python`, python-build-standalone, pinned as
  `MAC_PY_*`) comes first, then Homebrew's, python.org's (`/usr/local/bin/python3`) and Apple's
  (Command Line Tools). Its path goes into the prefix's registry for the TV helper. Apple's
  installer window didn't open on the test Mac, hence the private copy. python.org's has no CA certificates until its "Install Certificates" step runs, so
  the TV helper loads macOS's `/etc/ssl/cert.pem` itself for its https playlist checks.
- GStreamer's `applemedia` plugin links the framework's own, older `libMoltenVK.dylib`, so once a
  video played, two MoltenVK builds were loaded (macOS logs "Class MVKBlockObserver is
  implemented in both"). The patcher moves `applemedia` and `vulkan` to
  `lib/gstreamer-1.0-disabled`; libav decodes the videos instead.
- The prefix's wineserver holds a lock in `/tmp/.wine-UID/server-DEV-INODE/lock`; the patcher
  checks it to see whether the game is running (there is no `/proc` on macOS).
- On Wine 11, `rebornmf.log` is in `drive_c/users/USER/AppData/Local/Temp`. `m3dr_tool.py
  log-summary` still looks in `users/USER/Temp`, so the Mac patcher shows it a copy there.
- Linux test mode: `M3DR_TEST_LINUX=1 HOME=SCRATCH bash macos/m3dr-patcher-macos install --yes
  --patch-dir build/m3dr-linux-patch --game-dir GAME --wine-dir LINUX_WINE_11.23` runs everything
  except the macOS-only parts. `--wine-tarball` with the Mac tarball tests the unpacking (it stops
  when Wine has to run).
