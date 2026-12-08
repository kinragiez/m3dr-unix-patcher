# Match3D Reborn on a Mac

`m3dr-patcher-macos` sets up the Windows version of Match3D Reborn on a Mac with Wine 11.23 and the
same patch as on Linux. It works on Intel Macs and on Apple Silicon (through Rosetta 2). You start
it with one line in Terminal; after that it asks everything in Mac windows, so there's nothing
to type.

**This is a test version.** On the first Mac test (Apple Silicon, A18 Pro) the game ran and
rooms loaded, but their lighting was darker than on Linux and the game stuttered. More tests,
especially on other Macs, show how much of that is the setup and how much the hardware.
[docs/macos.md](../docs/macos.md) explains the setup, what's known not to work, and the other ways
to play on a Mac.

## What your Mac needs

- macOS 10.15 (Catalina) or newer; 11 or newer is better.
- An Intel Mac, or Apple Silicon with Rosetta 2 (the setup installs it).
- About 21 GB of free space while setting up: the game is about 12 GB, its ZIP needs room while
  it's unpacked, Wine needs 1 GB and the game's Windows folder 500 MB.
- An internet connection.

The setup adds only what's missing, and shows the list first. Nothing changes before you click
**Set up**:

| What | Why | Size |
| --- | --- | --- |
| Rosetta 2 (Apple Silicon only), from Apple | Wine is an Intel program. The only part that needs your Mac password; installing it means agreeing to Apple's license for it | |
| Python 3.13, a private copy (only if the Mac has none) | runs the setup's helpers and the TV download helper | 25 MB |
| Wine 11.23 for macOS, with the patch's `ntdll.dll` and `mmdevapi.dll` | runs Windows games | 226 MB download, 1 GB |
| DXVK-macOS 1.10.3 | draws the game's Direct3D 11 graphics with Metal | 3 MB |
| ffmpeg 9.1, a private copy (only if the Mac has none) | plays links on the in-game TVs. Needs macOS 12; on older macOS, install it with Homebrew | 30 MB |
| The Match3D Reborn patch | the fixes that make the game work under Wine | 1 MB |
| A Wine prefix, `~/Games/match3d-reborn-prefix` | the game's Windows folder: your login and settings | 500 MB |
| The apps **Match3D Reborn** and **Match3D Reborn Setup** | start the game; check, update or remove the setup | |
| Match3D Reborn itself | you download it from the game's website; the setup unpacks it to `~/Games/Match3D-Reborn` | about 12 GB |

Everything except Rosetta stays in your home folder. Python, ffmpeg, Wine and DXVK go into
`~/Library/Application Support/m3dr-unix-patcher`, nowhere else, so they don't change other
programs. Your game folder is never changed.

## Install

1. Open **Terminal** (Applications > Utilities), paste this line and press Enter:

   ```bash
   curl -fLO https://github.com/kinragiez/m3dr-unix-patcher/releases/latest/download/m3dr-patcher-macos && bash m3dr-patcher-macos
   ```

   This is the only time you use Terminal. A downloaded app would need Apple's notarization (a
   paid developer account), or a detour through System Settings to open it; a pasted line
   doesn't.

   > **Not released yet:** the windows, the Setup app and the self-update come with Mac patcher
   > 1.2.0. Until that release, this line gets 1.1.0, which asks its questions in Terminal (Enter
   > takes the suggested answer) and installs ffmpeg only through Homebrew.

2. A window lists what the setup adds (see above). Click **Set up**.
3. Click **Open the website**, then **Download for Windows** on the game's website. Don't unpack
   the ZIP. A window waits for the download and closes by itself once it's finished. If you have
   the game already, click **I have it already…** and pick its ZIP or `Match3D Reborn.exe`. If
   macOS asks whether Terminal may access your Downloads folder, click **Allow**.
4. On Apple Silicon without Rosetta 2, click **Yes** to install it; macOS asks for your password.
5. Windows show what the setup is doing (downloading Wine, creating the game's Windows folder…).
   It takes 5 to 15 minutes. After unpacking the game it offers to delete the ZIP.
6. The last window says the game is set up. Click **Start the game**, then log in as usual. The
   first start is slow: Rosetta translates Wine, and DXVK compiles shaders.

Later, start the game with the app **Match3D Reborn** (Launchpad or Spotlight). You can close
Terminal.

## Check, update, report, remove

Open the app **Match3D Reborn Setup** (Launchpad or Spotlight). It fetches the newest patcher
from GitHub and offers:

- **Check for problems and updates**: checks the setup and the game build against the patch.
  If something's wrong it offers to repair it; if there's a newer patch it offers to update.
- **Start Match3D Reborn**.
- **Make a bug report**: a `.tar.gz` in your home folder with the logs. Look through it before
  sharing: it can contain your Reborn user name, room names and folder names.
- **Remove Match3D Reborn**: asks about each part. The game folder is never touched.

Pasting the install line again does the same.

## What to look at

- Does the launcher window open? Does it log you in and start the game?
- Does the game window appear and show the login screen and a room correctly?
- WASD movement, also in a room you host.
- TVs. **The TV picture probably won't show** with DXVK-macOS: it lacks the shared-texture
  locking (`IDXGIKeyedMutex`) that the game's video player uses. Note whether sound plays.
- Headphones: plug them in or connect them while the game runs. Within a second or two the
  game's sound should move to them, and back to the speakers when you take them off.

Then open **Match3D Reborn Setup** and choose **Check for problems and updates** (it shows what
the patch did in the last session) and **Make a bug report**.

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
graphics error, because macOS has only OpenGL 4.1. Its Vulkan variant is still untested. These
settings need Terminal (`cd ~` first, where the install line saved the patcher):

```bash
bash m3dr-patcher-macos renderer wined3d-vulkan
bash m3dr-patcher-macos renderer dxvk
```

The second one switches back to DXVK. The log of the last start is
`~/Library/Application Support/m3dr-unix-patcher/logs/wine.log` (and `wine.log.1` for the start
before); the Setup app's own output is `setup.log` there. Extra settings for the game go into
`extra-env` in that folder, one `NAME=value` per line, for example `DXVK_HUD=fps` or
`WINEDEBUG=+loaddll`.

## In Terminal

Every step also works in Terminal: `bash m3dr-patcher-macos help` lists the commands (`install`,
`run`, `check`, `update`, `renderer`, `uninstall`, `report`). `--no-gui` asks in Terminal
instead of windows, and `--yes` takes every default without asking.

Every run first updates the patcher itself: if the latest release has a newer
`m3dr-patcher-macos`, it replaces the file and starts again with the same command. `--offline`
skips that, and `M3DR_NO_SELF_UPDATE=1` turns it off.

A test kit (a ZIP with a newer `m3dr-patcher-macos`, sometimes with a `patch` folder) works the
same way: unpack it, open Terminal, type `bash ` (with a space), drag `m3dr-patcher-macos` from
the kit into the window and press Enter. A kit's patcher is newer than the release, so it doesn't
replace itself with the released one. Add ` install` before Enter to see the first window
(what gets added) on a Mac that's set up already. If there's a `patch` folder next to the script,
the patcher uses it instead of downloading the newest patch.

## With Claude Code on the Mac

Start Claude Code in your home folder and ask it to run `bash m3dr-patcher-macos check --no-gui`
and read the logs named above. Run the install yourself, or with `--yes` (takes the defaults).
Never give Claude your game password: log in to the game yourself.

## Notes for development

- Windows: the patcher asks through `osascript` (`display dialog`, `choose file`,
  `choose from list`). Texts go to AppleScript as `argv`, never inside the script, so they need
  no quoting. Windows that stay open while it works (busy, waiting for the download) are
  `osascript` processes in the background that the patcher kills. If `osascript` fails (an ssh
  session), it asks in Terminal instead. Windows are on by default on a Mac, off with `--no-gui`,
  `--yes` or over ssh.
- Rosetta 2 installs through `do shell script … with administrator privileges`, so macOS's own
  password window asks, not `sudo` in Terminal.
- Self-update (`self_update`, the first thing every run does): it downloads
  `m3dr-patcher-macos.sha256` from the latest release and compares it with its own file. If they
  differ, it downloads the script, checks it against that checksum and with `bash -n`, and takes
  it only if its `PATCHER_VERSION` is higher (a test build isn't replaced by an older release).
  It replaces its own file by renaming, or, if it can't, saves the new one in
  `~/Library/Application Support/m3dr-unix-patcher`, then starts it with the same arguments. It
  doesn't touch a git checkout. `M3DR_SELF_CHECKED` stops the restarted run from checking again.
- The Setup app (`~/Applications/Match3D Reborn Setup.app`) is a shell script: it runs the saved
  copy `~/Library/Application Support/m3dr-unix-patcher/m3dr-patcher-macos` with `--gui`, its
  output going to `logs/setup.log`. That copy updates itself first. Apps the patcher writes on the
  Mac aren't quarantined, so Gatekeeper doesn't stop them.
- Wine: `wine-devel-11.23-macos-x64.tar.xz` from Gcenx/macOS_Wine_builds. Only
  `Wine Devel.app/Contents/Resources/wine` is kept (its libraries are found relative to it). It
  bundles MoltenVK, the Vulkan loader, GStreamer (with libav, isomp4, applemedia) and Wine Mono, so
  nothing else needs installing.
- The patch's `ntdll.dll` (MinGW build of Wine 11.23 plus `src/ntdll/`) matches Gcenx's own
  `ntdll.dll`: the same 1481 exports and the same system call numbers.
- The patch's `mmdevapi.dll` (Wine 11.23 plus `src/mmdevapi/`): Wine's macOS audio driver opens
  each stream on one CoreAudio device and reports no changes, and Wine lists the devices once per
  process, so the game kept the output it started with. The patched one asks the driver for its
  devices once a second while a program is registered for device notifications (the game's audio
  engine is), updates the list and the default, and sends `OnDeviceStateChanged` and
  `OnDefaultDeviceChanged`. The game then reopens its sound on the new default, as on Windows. A
  device chosen in winecfg still wins. Tested on Linux with a faked device list, not yet on a Mac.
- DXMT doesn't work with this Wine build: `winemetal.so` looks up `macdrv_functions`,
  `macdrv_view_create_metal_view` and others with `dlsym`, and this build's `winemac.so` exports
  only `__wine_unix_call_funcs`. Sikarugir's engines may export them.
- DXVK-macOS 1.10.3's release notes: d3d9 and dxgi were removed "as they shouldn't be used on
  macOS", so DXVK's `d3d11.dll` runs with Wine's `dxgi.dll` (`d3d11,d3d10core=n,b`).
- python3: the patcher's private copy (`$M3DR_HOME/python`, python-build-standalone, pinned as
  `MAC_PY_*`) comes first, then Homebrew's, python.org's (`/usr/local/bin/python3`) and Apple's
  (Command Line Tools). Its path goes into the prefix's registry for the TV helper. Apple's
  installer window didn't open on the test Mac, hence the private copy. python.org's has no CA
  certificates until its "Install Certificates" step runs, so the TV helper loads macOS's
  `/etc/ssl/cert.pem` itself for its https playlist checks.
- ffmpeg: the private copy (`$M3DR_HOME/ffmpeg/ffmpeg`, pinned as `MAC_FF_*`) is Martin Riedl's
  static build from ffmpeg.martin-riedl.de (signed; arm64 or x86_64; needs macOS 12). The site
  stops making Intel release builds in January 2027; the pinned 9.1 build is unaffected.
  The configured one comes first, then the private one, Homebrew's and `PATH`.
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
  when Wine has to run). `M3DR_GUI=1` turns the windows on; with a stand-in `osascript` first in
  `PATH` that logs each window and answers it, the whole windowed flow runs on Linux. See
  CLAUDE.md.
