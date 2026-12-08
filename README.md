# Match3D Reborn Unix Patcher

`m3dr-patcher` sets up [Match3D Reborn](https://match3d.top/) on Linux through
[Lutris](https://lutris.net/), with the fixes the game needs under Wine:

- the game starts (it freezes on current Wine and Proton);
- the launcher can check for and install updates;
- in-game TVs play YouTube and other links, with seeking, rewinding and synced positions;
- WASD movement works, including in rooms you host.

It's one script. It downloads the newest patch from this repository's releases, installs Lutris
if needed, checks the system packages the game needs, installs Wine 11.23 (with a patched
`ntdll.dll`) and DXVK into Lutris, creates a Wine prefix, applies the patch and adds Match3D Reborn
to Lutris. When the game is
already installed, it checks whether the current game build still matches the patch instead.

The patch was tested with game release `reborn-2026.12.04.297`, on Ubuntu 26.10 with the
native Lutris 0.5.22. For the details, see [docs/how-it-works.md](docs/how-it-works.md).

On a Mac, `macos/m3dr-patcher-macos` sets the game up with the same patch and Wine for macOS. It's
a test version: the game runs, but rooms are darker than on Linux; see [macOS](#macos).

This project is not made by or affiliated with the Match3D Reborn developers.

## Install

You need a 64-bit (x86_64) Linux PC with a Vulkan graphics driver (Mesa for AMD and Intel, or the
NVIDIA driver), and an internet connection.

1. **Run the patcher.** Open a terminal, paste this line and press Enter:

   ```bash
   curl -fLO https://github.com/kinragiez/m3dr-unix-patcher/releases/latest/download/m3dr-patcher && bash m3dr-patcher
   ```

2. **Download the game when the website opens:** on
   [match3d.top/download](https://match3d.top/download), click **Download for Windows**. The
   patcher notices the ZIP in your Downloads folder by itself and extracts it (to
   `~/Games/Match3D-Reborn` unless you pick another folder). If you downloaded it before, it
   finds it straight away.

3. **Answer its questions.** Enter takes the suggested answer. It asks before it changes anything
   outside its own folders, such as installing Lutris or system packages (with `sudo`). At the
   end it offers to start the game.

4. **Play.** Later, start **Match3D Reborn** from Lutris. The first start installs the game's
   updates, then shows the login. Reborn needs its own account; you create it on the game's
   login screen.

The patcher copies itself into the game folder. Run it again from there (`./m3dr-patcher`), or
paste the same line again, to check the setup after a game update or to get a newer patch. Each
run first updates the patcher itself if a newer one is out (see [Commands](#commands)).

If you prefer the browser, download `m3dr-patcher` from the
[latest release](https://github.com/kinragiez/m3dr-unix-patcher/releases/latest), right-click it >
Properties > allow running it as a program, and run it from a terminal.

### What it does, step by step

1. Downloads the newest patch (`m3dr-linux-patch.tar.gz`) from this repository's releases and
   checks its SHA-256.
2. Finds Lutris (native or Flatpak). If neither is installed, it offers to install it with your
   package manager or from Flathub, or to let you install it yourself.
3. Checks for `python3`, `ffmpeg`, the GStreamer plugins for MP4 video, the Vulkan loader and a
   Vulkan driver, and offers to install what's missing.
4. Installs Kron4ek's `wine-11.23-amd64` into Lutris's Wine runners as `wine-11.23-amd64-m3dr`
   (checksum-pinned) and replaces its `ntdll.dll` with the patch's, which can skip one DLL's TLS
   callbacks. DXVK 2.6.2 goes into Lutris's runtime folder if Lutris doesn't have it.
5. Creates a Wine prefix (default `~/Games/match3d-reborn-prefix`), copies `rebornmf.dll` into it,
   writes the registry settings and maps a drive letter to the game's folder.
6. Adds a **Match3D Reborn** entry to Lutris: `wine-11.23-amd64-m3dr`, DXVK on,
   `WINE_SKIP_TLS_CALLBACKS=GameAssembly.dll` and two .NET environment variables. Lutris's game
   list is backed up first.
7. Checks the game files against the patch and prints a summary.

### Distributions

The patcher knows the package names for these package managers. On others it tells you what to
install.

| Distribution | Package manager | Notes |
| --- | --- | --- |
| Ubuntu, Debian, Linux Mint, Pop!_OS, Zorin | `apt` | Tested on Ubuntu 26.10 |
| Fedora, Nobara | `dnf` | Full H.264/AAC video may need [RPM Fusion](https://rpmfusion.org/Configuration) (`ffmpeg`, `gstreamer1-libav`) |
| Arch, Manjaro, EndeavourOS, CachyOS | `pacman` | |
| openSUSE | `zypper` | Codecs may need the Packman repository |
| Void | `xbps` | |
| Solus | `eopkg` | |
| Fedora Silverblue/Kinoite, Bazzite, SteamOS (Steam Deck) | none (immutable) | Uses the Lutris Flatpak. TVs need `python3` and `ffmpeg` on the host |

The Flatpak Lutris works too (`--lutris flatpak`), but it hasn't been tested as much as the
native one.

## Commands

```
m3dr-patcher [command] [options]
```

| Command | What it does |
| --- | --- |
| *(none)* | `install` if Match3D Reborn isn't in Lutris yet, otherwise `check` |
| `install` | sets everything up (see above) |
| `check` | checks the setup and whether the current game build still matches the patch. Changes nothing |
| `update` | downloads the newest patch and applies it to every Match3D Reborn entry in Lutris, then checks. Asks before it moves an entry to another Wine version (see below) |
| `uninstall` | removes what the patcher added, asking about each part. Never touches the game files |
| `report` | collects the check output and logs into `~/m3dr-report-<time>.tar.gz` for a bug report |
| `help` | shows the help |

| Option | Meaning |
| --- | --- |
| `--game-dir DIR` | the Match3D Reborn folder (default: the patcher's folder, then the current folder) |
| `--prefix DIR` | Wine prefix for a new install (default `~/Games/match3d-reborn-prefix`) |
| `--lutris native\|flatpak` | which Lutris to use (default: whichever is installed) |
| `--patch-dir PATH` | use a local patch folder or `.tar.gz` instead of downloading one |
| `--wine-tarball FILE` | use a local `wine-11.23-amd64.tar.xz` instead of downloading it |
| `--offline` | don't download anything, not even a newer patcher; use what was downloaded before |
| `-y`, `--yes` | answer every question with its default |
| `--version` | print the version |

**The patcher updates itself.** Every run first asks the latest release whether there's a newer
`m3dr-patcher`. It compares checksums, so it downloads the script only when it has changed. A
newer one replaces the file and starts again with the same command; if the file can't be
replaced, the new one is saved in `~/.local/share/m3dr-linux-patcher` and runs from there. A
newer copy, such as a test build, is never replaced by an older release, and a git checkout isn't
touched (it says to `git pull`). `--offline` skips the check; `M3DR_NO_SELF_UPDATE=1` turns it off.

> **Not released yet:** this comes with patcher 1.2.0. Patcher 1.1.0 updates itself only when the
> newest patch brings a newer patcher, and asks first.

## Coming from patch 1.0 (Wine 8.3)

Patch 1.0 ran the game on Wine 8.3, the last Wine where it starts without help. From 1.1 on the
patch uses Wine 11.23 with a patched `ntdll.dll` instead. Run `./m3dr-patcher update`. For an
entry still on Wine 8.3 it asks what to do:

1. **Switch to Wine 11.23 with a new Wine prefix** (the default). The old prefix stays as it is,
   so you can go back by setting the entry's Wine version and prefix back in Lutris. Delete the
   old prefix when you don't need it any more.
2. **Switch to Wine 11.23 and upgrade the current prefix.** Wine 11.23 converts the prefix when it
   first runs there; Wine 8.3 can't use it afterwards.
3. **Stay on Wine 8.3 for now.** The entry gets the new patch, with `ncrypt.dll` as before.

Patch 1.0 also had a bug: it registered `rebornmf.dll` for 32-bit programs only, so the 64-bit
game never loaded it in a prefix the patcher set up (no TV video, no WASD fixes). `check` shows
this as a ✗. Any of the three choices fixes it.

## After a game update

The launcher updates the game by itself. Most updates don't touch the code the patch changes, but
some do. After an update, run:

```bash
./m3dr-patcher check
```

- **"tested with this patch"**: the game build is one the patch was tested with.
- **"is not one the patch was tested with, but the code it patches is unchanged"**: a new game
  build, but everything the patch needs is still where it was, so it should keep working.
- **A ✗ under "Checking the game build against the patches"**: the update moved code the patch
  changes. That fix switches itself off; the rest of the game keeps working. Run
  `./m3dr-patcher update` when a new release is out, or open an issue (see below).
- **"Last game session"** shows what the patch actually did the last time you played: the TV
  backend switch, the picture bridge, seeking, WASD in rooms you host, and how many TV links
  played.

`check` only reads files. Run it while the game is closed if you want the "last game session"
part to include your latest session.

## Problems

1. Run `./m3dr-patcher check` and read the ✗ lines. Most of them say what to do.
2. If that doesn't help, run `./m3dr-patcher report` and
   [open an issue](https://github.com/kinragiez/m3dr-unix-patcher/issues) with the report
   attached. **Look through the report first.** It can contain your Reborn user name, room names
   and folder names.

Logs, if you want to look yourself:

| Log | Where |
| --- | --- |
| Patch DLL (TV, WASD) | `<prefix>/drive_c/users/<you>/AppData/Local/Temp/rebornmf.log` (Wine 8.3: `<prefix>/drive_c/users/<you>/Temp/rebornmf.log`) |
| TV download helper | `~/.cache/match3d-reborn-tv/helper.log` |
| Launcher | `<game folder>/.local/launcher/launcher.log` |
| Lutris | start Lutris from a terminal with `lutris -d` |

Common ones:

- **The game freezes before its window appears**: the Lutris entry doesn't use
  `wine-11.23-amd64-m3dr`, its `ntdll.dll` was replaced (for example by reinstalling the runner),
  or the environment variable `WINE_SKIP_TLS_CALLBACKS` is missing. `check` says which. Run
  `./m3dr-patcher update`.
- **The launcher shows a crypto or update error**: on an entry still on Wine 8.3, `ncrypt.dll` or
  its DLL override is missing. `./m3dr-patcher update` puts both back, or moves the entry to Wine
  11.23, which doesn't need them.
- **The launcher closes with error 0xe0434352**: the DLL `mscoree` is disabled in the entry's
  Wine options (DLL overrides). The launcher needs it; remove that override.
- **TVs show the link but stay black**: `ffmpeg` or the GStreamer plugins are missing (`check`
  lists them), or the video is a live stream, which isn't supported. A TV starts once the whole
  video is downloaded: usually after a few seconds, up to a minute for a long video.
- **"Match3D Reborn is running"** during `update` or `uninstall`: close the game and its launcher
  first. Replacing the DLLs while the game runs could crash it.

## Uninstall

```bash
./m3dr-patcher uninstall
```

It asks about each part: the patch in the Wine prefix, the whole prefix, the Lutris entry, the
patcher's Wine (`wine-11.23-amd64-m3dr`, and `wine-8.3-amd64` if patch 1.0 installed it; other
games may use them) and the patcher's own downloads. The game folder is never touched;
delete it yourself if you want.

## macOS

**Test version.** On its first Mac test (Apple Silicon) the game ran, but rooms were darker than
on Linux and it stuttered. `macos/m3dr-patcher-macos` sets up the game on Intel
and Apple Silicon Macs (macOS 10.15 or newer; Apple Silicon runs it through Rosetta 2). It uses
the same patch as Linux, Gcenx's WineHQ build of Wine 11.23 for macOS with the patched
`ntdll.dll` and `mmdevapi.dll` (the second moves the game's sound to headphones connected while it
runs), and DXVK-macOS 1.10.3 for Direct3D 11. There's no Lutris on the Mac: the patcher makes
its own Wine prefix and two apps in `~/Applications`: **Match3D Reborn** starts the game, and
**Match3D Reborn Setup** checks, updates, reports on or removes the setup, all without Terminal.

Open Terminal (Applications > Utilities), paste this line and press Enter:

```bash
curl -fLO https://github.com/kinragiez/m3dr-unix-patcher/releases/latest/download/m3dr-patcher-macos && bash m3dr-patcher-macos
```

> **Not released yet:** the windows, the Setup app and the self-update come with Mac patcher
> 1.2.0. Until that release, this line gets 1.1.0, which asks its questions in Terminal (Enter
> takes the suggested answer) and installs ffmpeg only through Homebrew.

That's the only thing you type. Everything after it happens in Mac windows:

1. A window lists what the setup adds to your Mac (Rosetta 2, a private Python and ffmpeg if
   the Mac has none, Wine, DXVK, the patch, the game's Windows folder, the apps), what's there
   already, and the disk space it needs (about 21 GB with the game). Click **Set up**.
2. Click **Open the website**, then **Download for Windows**. A window waits and closes by itself
   once the download is complete.
3. Wait for the rest (5 to 15 minutes); windows say what's happening. Only installing Rosetta 2
   on Apple Silicon asks for your password.
4. Click **Start the game** in the last window.

It has the same commands as the Linux patcher, plus `run` (start the game) and `renderer`
(switch between DXVK and Wine's own Direct3D). The TV picture probably won't show yet:
DXVK-macOS lacks a feature the picture bridge needs. [macos/README.md](macos/README.md) is the
Mac guide (what your Mac needs, the install step by step, testing), and [docs/macos.md](docs/macos.md) explains the Mac setup, what's known not to
work, and the other options:

- **Intel Mac:** Boot Camp with Windows 10 is the safest, then a Windows VM (Parallels Desktop 26
  or VMware Fusion).
- **Apple Silicon:** Parallels Desktop with Windows 11 on ARM, which runs the x64 game through
  emulation, or VMware Fusion.
- **Other Wine-based options** (CrossOver, Whisky, Game Porting Toolkit, Sikarugir) freeze at
  startup as shipped: their Wine lacks the `ntdll.dll` change (`src/ntdll/`).

## Using Claude Code with this project

[Claude Code](https://claude.com/claude-code) is Anthropic's coding assistant for the terminal. It
can read this repository, run the patcher's checks, read the logs and explain what went wrong. It
can also update the patch after a game update changes the code the patch relies on.
[CLAUDE.md](CLAUDE.md) tells it how the project is laid out and what to keep in sync.

**Install it** (see the [setup guide](https://code.claude.com/docs/en/setup) for
other options):

```bash
curl -fsSL https://claude.ai/install.sh | bash
```

**Start it in a copy of this repository:**

```bash
git clone https://github.com/kinragiez/m3dr-unix-patcher.git
```

```bash
cd m3dr-unix-patcher && claude
```

Claude Code asks before it runs commands or changes files. Example requests:

- *"Run `./m3dr-patcher check --game-dir ~/Games/Match3D-Reborn` and explain any ✗ lines."*
- *"TVs stay black in Match3D Reborn. Read my rebornmf.log and the TV helper log and tell me why."*
- *"The game updated and check says the WASD host check isn't where expected. Find the new
  location in Match3D.Native.dll and update wasd.c and tools/m3dr_tool.py."*
- *"Build the patch with tools/build.sh and test it with `--patch-dir build/m3dr-linux-patch`."*
- *"On my Mac: run `bash macos/m3dr-patcher-macos check --no-gui`, read the logs it names and
  tell me why the game doesn't start."* (`--no-gui` keeps the patcher's questions in the
  terminal, where Claude Code sees them.)

Logs and reports can contain your Reborn user name and local folder names. Claude Code reads them
on your computer, but check what you paste into issues or share elsewhere.

## Building the patch

You need the MinGW-w64 cross compiler, version 12 or newer (`gcc-mingw-w64-x86-64` on
Debian/Ubuntu, `mingw64-gcc` on Fedora, `mingw-w64-gcc` on Arch), Python 3, and for `ntdll.dll`
and `mmdevapi.dll` also `gcc`, `make`, `bison`, `flex`, `patch` and `curl`. Ubuntu 24.04's MinGW-w64 11 is too old:
it lacks `mfmediaengine.h`.

```bash
sh tools/build.sh
```

This downloads the Wine 11.23 source (about 47 MB, checksum-pinned in `manifest.json`) into
`cache/`, applies `src/ntdll/skip-tls-callbacks.diff` and `src/mmdevapi/follow-default-device.diff`
and builds only the 64-bit `ntdll.dll` and `mmdevapi.dll` from it. `WINE_SOURCE=FILE` uses a source tarball you already have. It also builds `rebornmf.dll` and
`ncrypt.dll` (with no build timestamps, so the same sources and compiler give the same bytes) and
writes `dist/`: `m3dr-linux-patch.tar.gz`, its `.sha256`, `m3dr-patcher` and
`m3dr-patcher-macos`, the files of a release. To
test a local build without publishing it:

```bash
./m3dr-patcher check --patch-dir build/m3dr-linux-patch
```

Releases are built by GitHub Actions when a `v*` tag is pushed (see
`.github/workflows/build.yml`). The tag must match `PATCHER_VERSION` in `m3dr-patcher`.

## Repository layout

| Path | What |
| --- | --- |
| `m3dr-patcher` | the patcher (bash) |
| `tools/m3dr_tool.py` | its helper: Lutris database and config, game-file checks, registry file, log summary (Python standard library only) |
| `tools/build.sh` | builds the DLLs and the patch archive |
| `manifest.json` | Wine, Wine source and DXVK downloads with checksums, and the game builds the patch was tested with |
| `src/rebornmf/` | `rebornmf.dll`: TV backend switch, http/HLS, picture bridge, seeking, WASD fixes. `tests/` has small Windows test programs |
| `src/ntdll/` | the change to Wine 11.23's `ntdll` that skips `GameAssembly.dll`'s TLS callbacks (LGPL-2.1-or-later, see `COPYING.LIB`) |
| `src/mmdevapi/` | the change to Wine 11.23's `mmdevapi` that follows the default sound output when it changes, for the Mac (LGPL-2.1-or-later, see `COPYING.LIB`) |
| `src/ncrypt/` | `ncrypt.dll`: Wine 11.23's ncrypt as a native DLL, only for entries still on Wine 8.3 (LGPL-2.1-or-later, see `COPYING.LIB`) |
| `tv/reborn_tv_helper.py` | the TV download helper (ffmpeg remux to MP4) |
| `macos/` | `m3dr-patcher-macos`, the Mac patcher (test version), and its guide |
| `docs/` | how it works, and the Mac setup and other Mac options |

## License

`src/ncrypt/main.c` and `src/ncrypt/ncrypt.spec` come from Wine and are under the GNU LGPL 2.1 or
later ([src/ncrypt/COPYING.LIB](src/ncrypt/COPYING.LIB)). So are the patched `ntdll.dll` and
`mmdevapi.dll`: they're built from the Wine 11.23 source with the changes in
[src/ntdll/skip-tls-callbacks.diff](src/ntdll/skip-tls-callbacks.diff)
([src/ntdll/COPYING.LIB](src/ntdll/COPYING.LIB)) and
[src/mmdevapi/follow-default-device.diff](src/mmdevapi/follow-default-device.diff)
([src/mmdevapi/COPYING.LIB](src/mmdevapi/COPYING.LIB)). The rest of the repository doesn't have a
license yet.
