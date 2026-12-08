## Install

**Linux:** open a terminal, paste this line and press Enter:

```bash
curl -fLO https://github.com/kinragiez/m3dr-unix-patcher/releases/latest/download/m3dr-patcher && bash m3dr-patcher
```

**Mac** (test version, Intel or Apple Silicon): open Terminal, paste this line and press Enter:

```bash
curl -fLO https://github.com/kinragiez/m3dr-unix-patcher/releases/latest/download/m3dr-patcher-macos && bash m3dr-patcher-macos
```

When the website opens, click **Download for Windows**. The patcher notices the download, sets
everything up and offers to start the game. On Linux, press Enter to take the suggested answer to
each question. Already installed? The same line checks your setup and offers to update it.

On a Mac, everything after that line happens in Mac windows: the first one lists what will be
added to the Mac, and nothing changes before you click **Set up**. Later, the app
**Match3D Reborn Setup** checks and updates the setup without Terminal.

Both patchers keep themselves up to date: every run first checks this release page for a newer
patcher and, if there is one, replaces itself and starts again.

On a Mac, the game's sound now moves to headphones plugged in or connected while it runs (and
back to the speakers): the patch adds a fixed `mmdevapi.dll` for the Mac's Wine.

See the [README](https://github.com/kinragiez/m3dr-unix-patcher#readme) for details.

## Files

| File | What it is |
| --- | --- |
| `m3dr-patcher` | the Linux patcher (bash; `.sha256` has its checksum, which each run compares itself with) |
| `m3dr-patcher-macos` | the Mac patcher (bash; `.sha256` likewise) |
| `m3dr-linux-patch.tar.gz` | the patch both download: DLLs, TV helper, settings (`.sha256` has its checksum) |
