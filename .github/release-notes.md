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

## What's new

- **Mac: TVs show their picture.** Before, they played sound only. The Mac's graphics layer
  lacks a feature the game uses to pass video frames along; the patch now passes them itself.
- **Mac: the app "Match3D Reborn" starts the game.** Before, it opened nothing.
- **Mac: the setup asks in Mac windows**, and the new app **Match3D Reborn Setup** checks,
  updates and removes the setup without Terminal.
- **Mac: the sound follows your headphones** when you plug them in or connect them while the
  game runs, and goes back to the speakers when you take them off.
- **Mac with 8 GB: textures load at half size** to save memory. It shrinks the room's textures,
  not avatars'. `REBORN_TEXTURE_LIMIT` sets the size (on Linux too).
- **Less memory:** Wine used to load the game's biggest files completely into memory, about 1 GB
  for the game and its launcher. The patched `ntdll.dll` now uses copies of them on disk (about
  850 MB, in the game's Wine prefix) that the system can leave on disk when they aren't needed.
- **TVs:** the first TV link no longer fails while the download helper is still starting.
- **Both patchers keep themselves up to date:** every run first checks this release page for a
  newer patcher and, if there is one, replaces itself and starts again.

See the [README](https://github.com/kinragiez/m3dr-unix-patcher#readme) for details.

## Files

| File | What it is |
| --- | --- |
| `m3dr-patcher` | the Linux patcher (bash; `.sha256` has its checksum, which each run compares itself with) |
| `m3dr-patcher-macos` | the Mac patcher (bash; `.sha256` likewise) |
| `m3dr-linux-patch.tar.gz` | the patch both download: DLLs, TV helper, settings (`.sha256` has its checksum) |
