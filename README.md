# Match3D Reborn Linux Patcher

`m3dr-patcher` sets up [Match3D Reborn](https://match3d.top/) on Linux through
[Lutris](https://lutris.net/), with the fixes the game needs under Wine:

- the game starts (it freezes on current Wine and Proton);
- the launcher can check for and install updates;
- in-game TVs play YouTube and other links, with seeking, rewinding and synced positions;
- WASD movement works, including in rooms you host.

It's one script. It downloads the newest patch from this repository's releases, installs Lutris
if needed, checks the system packages the game needs, installs Wine 8.3 and DXVK into Lutris,
creates a Wine prefix, applies the patch and adds Match3D Reborn to Lutris. When the game is
already installed, it checks whether the current game build still matches the patch instead.

The patch was tested with game release `reborn-2026.12.04.297`, on Ubuntu 26.10 with the
native Lutris 0.5.22. For the details, see [docs/how-it-works.md](docs/how-it-works.md). For
macOS, see [docs/macos.md](docs/macos.md).

This project is not made by or affiliated with the Match3D Reborn developers.

## Install

You need a 64-bit (x86_64) Linux PC with a Vulkan graphics driver (Mesa for AMD and Intel, or the
NVIDIA driver), and an internet connection.

1. **Download the game.** On [match3d.top/download](https://match3d.top/download), click
   **Download for Windows**. You get a ZIP. You don't have to extract it: the patcher finds it in
   your Downloads folder and extracts it, or you can extract it yourself.

2. **Download the patcher**, ideally into the extracted game folder (the one with
   `Match3D Reborn.exe`), and make it executable:

   ```bash
   curl -fLO https://github.com/kinragiez/m3dr-linux-patcher/releases/latest/download/m3dr-patcher
   ```

   ```bash
   chmod +x m3dr-patcher
   ```

   If you prefer the browser, download `m3dr-patcher` from the
   [latest release](https://github.com/kinragiez/m3dr-linux-patcher/releases/latest), then
   right-click it > Properties > allow running it as a program.

3. **Run it** from a terminal:

   ```bash
   ./m3dr-patcher
   ```

   It asks before it changes anything outside its own folders, such as installing Lutris or
   system packages (with `sudo`). If the game isn't next to the patcher, it opens the download
   page, waits for the ZIP and extracts it (to `~/Games/Match3D-Reborn` unless you pick another
   folder). It then copies itself into the game folder, so you can run it from there later.

4. **Play.** Open Lutris and start **Match3D Reborn**. The first start installs the game's
   updates, then shows the login. Reborn needs its own account; you create it on the game's
   login screen.

### What it does, step by step

1. Downloads the newest patch (`m3dr-linux-patch.tar.gz`) from this repository's releases and
   checks its SHA-256.
2. Finds Lutris (native or Flatpak). If neither is installed, it offers to install it with your
   package manager or from Flathub, or to let you install it yourself.
3. Checks for `python3`, `ffmpeg`, the GStreamer plugins for MP4 video, the Vulkan loader and a
   Vulkan driver, and offers to install what's missing.
4. Installs Kron4ek's `wine-8.3-amd64` into Lutris's Wine runners (checksum-pinned), and DXVK
   2.6.2 into Lutris's runtime folder if Lutris doesn't have it.
5. Creates a Wine prefix (default `~/Games/match3d-reborn-prefix`), copies `ncrypt.dll` and
   `rebornmf.dll` into it, writes the registry settings and maps a drive letter to the game's
   folder.
6. Adds a **Match3D Reborn** entry to Lutris: Wine 8.3, DXVK on, the `ncrypt` DLL override and
   two .NET environment variables. Lutris's game list is backed up first.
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
| `update` | downloads the newest patch and applies it to every Match3D Reborn entry in Lutris, then checks |
| `uninstall` | removes what the patcher added, asking about each part. Never touches the game files |
| `report` | collects the check output and logs into `~/m3dr-report-<time>.tar.gz` for a bug report |
| `help` | shows the help |

| Option | Meaning |
| --- | --- |
| `--game-dir DIR` | the Match3D Reborn folder (default: the patcher's folder, then the current folder) |
| `--prefix DIR` | Wine prefix for a new install (default `~/Games/match3d-reborn-prefix`) |
| `--lutris native\|flatpak` | which Lutris to use (default: whichever is installed) |
| `--patch-dir PATH` | use a local patch folder or `.tar.gz` instead of downloading one |
| `--wine-tarball FILE` | use a local `wine-8.3-amd64.tar.xz` instead of downloading it |
| `--offline` | don't download anything; use what was downloaded before |
| `-y`, `--yes` | answer every question with its default |
| `--version` | print the version |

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
   [open an issue](https://github.com/kinragiez/m3dr-linux-patcher/issues) with the report
   attached. **Look through the report first.** It can contain your Reborn user name, room names
   and folder names.

Logs, if you want to look yourself:

| Log | Where |
| --- | --- |
| Patch DLL (TV, WASD) | `<prefix>/drive_c/users/<you>/Temp/rebornmf.log` |
| TV download helper | `~/.cache/match3d-reborn-tv/helper.log` |
| Launcher | `<game folder>/.local/launcher/launcher.log` |
| Lutris | start Lutris from a terminal with `lutris -d` |

Common ones:

- **The game freezes before its window appears**: the Lutris entry doesn't use Wine 8.3. `check`
  says so. Run `./m3dr-patcher update`, or set the Wine version back to `wine-8.3-amd64` in the
  entry's Runner options.
- **The launcher shows a crypto or update error**: `ncrypt.dll` or its DLL override is missing.
  `./m3dr-patcher update` puts both back.
- **TVs show the link but stay black**: `ffmpeg` or the GStreamer plugins are missing (`check`
  lists them), or the video is a live stream, which isn't supported. A TV starts once the whole
  video is downloaded, usually after 2 to 3 seconds.
- **"Match3D Reborn is running"** during `update` or `uninstall`: close the game and its launcher
  first. Replacing the DLLs while the game runs could crash it.

## Uninstall

```bash
./m3dr-patcher uninstall
```

It asks about each part: the patch in the Wine prefix, the whole prefix, the Lutris entry, Wine
8.3 (other games may use it) and the patcher's own downloads. The game folder is never touched;
delete it yourself if you want.

## macOS

There's no Mac version of the patcher yet. [docs/macos.md](docs/macos.md) has the research for
Intel and Apple Silicon Macs. In short:

- **Intel Mac:** Boot Camp with Windows 10 is the most likely to work, then a Windows VM
  (Parallels Desktop 26 or VMware Fusion).
- **Apple Silicon:** Parallels Desktop with Windows 11 on ARM, which runs the x64 game through
  emulation, or VMware Fusion.
- **Wine-based options** (CrossOver, Whisky, Game Porting Toolkit, Sikarugir) are expected to
  freeze at startup, because none of them uses Wine 8.1 to 8.3. A patched `ntdll.dll` could get
  around that, but it hasn't been built or tested yet.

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
git clone https://github.com/kinragiez/m3dr-linux-patcher.git
```

```bash
cd m3dr-linux-patcher && claude
```

Claude Code asks before it runs commands or changes files. Example requests:

- *"Run `./m3dr-patcher check --game-dir ~/Games/Match3D-Reborn` and explain any ✗ lines."*
- *"TVs stay black in Match3D Reborn. Read my rebornmf.log and the TV helper log and tell me why."*
- *"The game updated and check says the WASD host check isn't where expected. Find the new
  location in Match3D.Native.dll and update wasd.c and tools/m3dr_tool.py."*
- *"Build the patch with tools/build.sh and test it with `--patch-dir build/m3dr-linux-patch`."*
- *"Port the TV helper to macOS."*

Logs and reports can contain your Reborn user name and local folder names. Claude Code reads them
on your computer, but check what you paste into issues or share elsewhere.

## Building the patch

You need the MinGW-w64 cross compiler, version 12 or newer (`gcc-mingw-w64-x86-64` on
Debian/Ubuntu, `mingw64-gcc` on Fedora, `mingw-w64-gcc` on Arch), and Python 3. Ubuntu 24.04's
MinGW-w64 11 is too old: it lacks `mfmediaengine.h`.

```bash
sh tools/build.sh
```

This builds `ncrypt.dll` and `rebornmf.dll` (with no build timestamp, so the same sources give the
same bytes) and writes `dist/`: `m3dr-linux-patch.tar.gz`, its `.sha256` and `m3dr-patcher`. To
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
| `manifest.json` | Wine and DXVK downloads with checksums, and the game builds the patch was tested with |
| `src/rebornmf/` | `rebornmf.dll`: TV backend switch, http/HLS, picture bridge, seeking, WASD fixes. `tests/` has small Windows test programs |
| `src/ncrypt/` | `ncrypt.dll`: Wine 11.23's ncrypt as a native DLL (LGPL-2.1-or-later, see `COPYING.LIB`) |
| `tv/reborn_tv_helper.py` | the TV download helper (ffmpeg remux to MP4) |
| `docs/` | how it works, and the macOS research |

## License

`src/ncrypt/main.c` and `src/ncrypt/ncrypt.spec` come from Wine and are under the GNU LGPL 2.1 or
later ([src/ncrypt/COPYING.LIB](src/ncrypt/COPYING.LIB)). The rest of the repository doesn't have
a license yet.
