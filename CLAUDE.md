# CLAUDE.md

Notes for Claude Code (and people) working on this repository.

## What this is

`m3dr-patcher` installs the Windows game Match3D Reborn into Lutris on Linux, with Wine 8.3 and
a patch (two DLLs, registry settings, a TV download helper). [README.md](README.md) is the user
guide; [docs/how-it-works.md](docs/how-it-works.md) explains every fix. Read that first before
changing a fix.

## Layout

- `m3dr-patcher`: the patcher, bash. Runs with `set -uo pipefail`.
- `tools/m3dr_tool.py`: its helper (Python standard library only). Subcommands: `lutris-paths`,
  `lutris-find`, `lutris-add`, `lutris-remove`, `lutris-check`, `runtime`, `reg-file`,
  `log-summary`, `vercmp`. Run `python3 tools/m3dr_tool.py -h`.
- `tools/build.sh`: builds `ncrypt.dll` and `rebornmf.dll` with MinGW and packs
  `dist/m3dr-linux-patch.tar.gz` (what the patcher downloads from the latest release).
- `manifest.json`: Wine 8.3 and DXVK URLs with SHA-256, and `tested_runtime`, the game builds the
  patch was tested with.
- `src/rebornmf/`: `rebornmf.c` (scheme handlers, TV backend switch, http via the helper),
  `d3dbridge.c` (shared-texture bridge, media engine hooks and seeking), `wasd.c` (WASD fixes).
  `tests/` holds small Windows programs that exercise the DLL under Wine.
- `src/ncrypt/`: Wine 11.23's `dlls/ncrypt/main.c`, unmodified, plus build shims. LGPL; don't
  change `main.c`.
- `tv/reborn_tv_helper.py`: localhost helper that downloads a TV URL with ffmpeg and remuxes it
  to MP4.

## Build and test

```bash
sh tools/build.sh
bash -n m3dr-patcher
python3 -m py_compile tools/m3dr_tool.py tv/reborn_tv_helper.py
```

`check` only reads, so it's safe against a real install:

```bash
./m3dr-patcher check --patch-dir build/m3dr-linux-patch --offline
```

**Don't run `install`, `update` or `uninstall` against the user's real Lutris without asking.**
Test them in an isolated Lutris instead: point the XDG folders and `M3DR_HOME` at a scratch
directory and seed a Lutris database there.

```bash
T=/path/to/scratch
export XDG_DATA_HOME=$T/data XDG_CONFIG_HOME=$T/config XDG_CACHE_HOME=$T/cache M3DR_HOME=$T/m3dr
./m3dr-patcher install --yes --game-dir GAME --prefix $T/prefix --patch-dir build/m3dr-linux-patch
```

Gotchas in the isolated setup:

- If Lutris is open, `lutris --list-games` is answered by the running instance, which reads the
  real database, not the isolated one.
- A fresh `pga.db` needs Lutris's schema. Run `lutris --list-games` once with the XDG variables
  set while Lutris is closed, or create the `games` table yourself.
- To check that Lutris reads a written config, load it with Lutris's own code:
  `from lutris.config import LutrisConfig`.

The DLL fixes can only be fully tested in the game: start it from Lutris, then read
`<prefix>/drive_c/users/$USER/Temp/rebornmf.log` or run `./m3dr-patcher check`, which summarises
that log.

## Keep these in sync

| If you change | Also change |
| --- | --- |
| WASD pointer slots in `wasd.c` (`slots[]`) | `WASD_CALLS` in `tools/m3dr_tool.py` |
| WASD host-check bytes in `wasd.c` (`host_patches[]`) | `HOST_CHECKS` in `tools/m3dr_tool.py` |
| The videoApi byte pattern in `rebornmf.c` (`find_sites`) | `TV_SITE` in `tools/m3dr_tool.py` |
| A log message in the DLL | the parser in `log_summary` in `tools/m3dr_tool.py` |
| The CLSIDs in `rebornmf.c` | `HTTP_CLSID` / `FILE_CLSID` in `tools/m3dr_tool.py` |
| Wine or DXVK version | `manifest.json` (URL and SHA-256), and the docs that name the version |
| Anything users download | `PATCHER_VERSION` in `m3dr-patcher` (the release tag must be `v` + that) |

## When a game update breaks a fix

`./m3dr-patcher check` names the fix whose code moved. The DLL then skips that fix and logs
"runtime changed" or "runtime build differs".

1. Find the new location in the new `Data/Runtime/native/Match3D.Native.dll`. Search for the old
   instruction bytes and their surroundings, and confirm with a disassembler (for example
   `objdump -d` from MinGW binutils).
2. Update the DLL source and `tools/m3dr_tool.py` together (table above).
3. Build, install into a test prefix (`update --patch-dir build/m3dr-linux-patch`), and confirm in
   the game: `rebornmf.log` shows each fix applied, and the fix itself works (WASD in a room you
   host; a TV with a YouTube link, seeking).
4. Add the new build to `tested_runtime` in `manifest.json`. `python3 tools/m3dr_tool.py runtime
   --game-dir GAME` prints its release and `native_sha256`.
5. Bump `PATCHER_VERSION`, commit, tag `vX.Y.Z` and push the tag. CI builds and publishes the
   release.

## Rules

- **Privacy.** Never commit logs, reports, captures, user names, account data or personal paths
  (`/home/<name>/...`). Use `~` or placeholders in docs. `m3dr-patcher report` output belongs to
  the user, not the repo.
- The patch changes game code **in memory only**. Never modify files in the game folder.
- Every memory patch checks the exact bytes first and does nothing if they don't match. Keep it
  that way.
- Replace files in a prefix only while nothing runs in it (`wait_prefix_free`), and replace them
  by renaming (`install_file`), never by writing over a loaded DLL.
- Bash: with `pipefail`, `cmd | grep -q` can fail when `grep` exits early. Use `grep >/dev/null`,
  `[[ ... ]]` or a temp file. Snippets in `python3 -c '...'` can't contain an apostrophe.
- User-facing messages: plain language, say what to do next.
