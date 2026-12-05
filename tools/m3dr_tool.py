#!/usr/bin/env python3
"""Helper for m3dr-patcher: the parts that are easier in Python than in shell.

  lutris-paths  --kind native|flatpak            Lutris folders as shell variables
  lutris-find   --db DB --games DIR --game-dir D Match3D Reborn entries (JSON)
  lutris-add    --db DB --games DIR ...          adds a Lutris entry (JSON)
  lutris-remove --db DB --games DIR --id N       removes a Lutris entry
  lutris-check  --games DIR --configpath C       problems in an entry's config
  runtime       --game-dir D [--manifest M]      checks the game build the patches expect
  reg-file      --out F [--helper CMD] [--uninstall]   registry changes for the prefix
  log-summary   --prefix P                       what the last game session logged
  vercmp        A B                              prints -1, 0 or 1

Only the Python standard library is used. PyYAML is used when present (it is
wherever native Lutris is installed); otherwise a small reader handles the
simple configs Lutris writes.
"""
import argparse
import base64
import configparser
import glob
import hashlib
import json
import os
import re
import shutil
import sqlite3
import struct
import sys
import time

PRODUCT = "Match3D Reborn"
SLUG = "match3d-reborn"
EXE = "Match3D Reborn.exe"
NATIVE_DLL = os.path.join("Data", "Runtime", "native", "Match3D.Native.dll")

# Registry IDs used by rebornmf.dll (src/rebornmf/rebornmf.c).
HTTP_CLSID = "{5b1f2c3e-8d4a-4e6b-9c71-2a6f0e3d8b41}"
# Must sort before Wine's {477ec299-...}: MediaFoundation tries file: handlers
# in name order and uses the first one that loads.
FILE_CLSID = "{1c6f0a8e-3b52-4d7e-a9f4-7e2d5c1b6a93}"
SCHEMES = r"HKEY_LOCAL_MACHINE\Software\Microsoft\Windows Media Foundation\SchemeHandlers"

# Code the in-memory patches expect in Match3D.Native.dll. These mirror the
# checks rebornmf.dll makes at runtime (rebornmf.c: match_site; wasd.c: slots
# and host_patches). Keep them in sync when the patches change.
WASD_CALLS = [  # (pointer slot, "call [rip+x]" that uses it)
    (0x1d41698, 0x766d6, "Input.GetKey"),
    (0x1d416b0, 0x76997, "Camera.main"),
    (0x1d416c8, 0x76893, "EventSystem.current"),
    (0x1d416d8, 0x768e6, "TMP_InputField.isFocused"),
    (0x1d416e0, 0x76919, "InputField.isFocused"),
]
HOST_CHECKS = [  # (what, [(rva, expected bytes)])
    ("WASD moving in rooms you host", [
        (0x767c8, "38 98 89 00 00 00 0f 84 d3 06 00 00"),
        (0x76799, "b9 e0 f1 63 06"),
    ]),
    ("WASD stopping in rooms you host", [
        (0x74ef8, "00 00 e8 e1 0d 00 00 84 c0 0f 84 8c 00 00 00"),
        (0x75ce0, "48 83 ec 28 b9 e0 f1 63 06"),
    ]),
]
# mov dword [reg+0x20], <api>; mov dword [reg+0x48], 0; mov byte [reg+0x5c], 0
TV_SITE = re.compile(rb"\xc7([\x40-\x43\x45-\x47])\x20(.)\x00\x00\x00\xc7\1\x48\x00\x00\x00\x00\xc6\1\x5c\x00", re.S)


def out_json(obj):
    json.dump(obj, sys.stdout, indent=2)
    sys.stdout.write("\n")


# ---------------------------------------------------------------- YAML ----

def yaml_load(text):
    try:
        import yaml  # type: ignore
        return yaml.safe_load(text) or {}
    except ImportError:
        pass
    # Small reader for the nested "key: value" maps Lutris writes.
    root, stack = {}, [(-1, None)]
    stack[0] = (-1, root)
    for raw in text.splitlines():
        if not raw.strip() or raw.lstrip().startswith("#") or raw.lstrip().startswith("- "):
            continue
        indent = len(raw) - len(raw.lstrip(" "))
        key, _, value = raw.strip().partition(":")
        while stack and stack[-1][0] >= indent:
            stack.pop()
        parent = stack[-1][1]
        value = value.strip()
        if not value:
            parent[key] = {}
            stack.append((indent, parent[key]))
            continue
        if value[0] in "'\"" and value[-1] == value[0]:
            value = json.loads(value) if value[0] == '"' else value[1:-1].replace("''", "'")
        elif value in ("true", "false"):
            value = value == "true"
        parent[key.strip("'\"")] = value
    return root


def yaml_str(value):
    if isinstance(value, bool):
        return "true" if value else "false"
    return json.dumps(str(value))  # a JSON string is a valid YAML scalar


def yaml_dump(data, indent=0):
    lines = []
    for key, value in data.items():
        if isinstance(value, dict):
            lines.append(" " * indent + f"{key}:")
            lines.extend(yaml_dump(value, indent + 2))
        else:
            lines.append(" " * indent + f"{key}: {yaml_str(value)}")
    return lines


# -------------------------------------------------------------- Lutris ----

def lutris_paths(kind):
    home = os.path.expanduser("~")
    if kind == "flatpak":
        base = os.path.join(home, ".var", "app", "net.lutris.Lutris")
        config_home, data_home = os.path.join(base, "config"), os.path.join(base, "data")
    else:
        config_home = os.environ.get("XDG_CONFIG_HOME") or os.path.join(home, ".config")
        data_home = os.environ.get("XDG_DATA_HOME") or os.path.join(home, ".local", "share")
    data_dir = os.path.join(data_home, "lutris")
    config_dir = os.path.join(config_home, "lutris")
    if not os.path.isdir(config_dir):  # what Lutris itself does (settings.py)
        config_dir = data_dir
    runner_dir, db = os.path.join(data_dir, "runners"), os.path.join(data_dir, "pga.db")
    conf = configparser.ConfigParser()
    try:
        conf.read(os.path.join(config_dir, "lutris.conf"))
        runner_dir = conf.get("lutris", "runner_dir", fallback=None) or runner_dir
        db = conf.get("lutris", "pga_path", fallback=None) or db
    except configparser.Error:
        pass
    return {
        "LUTRIS_DATA": data_dir,
        "LUTRIS_GAMES": os.path.join(config_dir, "games"),
        "LUTRIS_DB": db,
        "LUTRIS_WINE_DIR": os.path.join(runner_dir, "wine"),
        "LUTRIS_RUNTIME": os.path.join(data_dir, "runtime"),
    }


def read_config(games, configpath):
    path = os.path.join(games, f"{configpath}.yml")
    try:
        with open(path, encoding="utf-8") as f:
            return path, yaml_load(f.read())
    except (OSError, ValueError):
        return path, None


def same_dir(row, cfg, game_dir):
    """True when the entry runs the game in GAME_DIR."""
    exe = str(((cfg or {}).get("game") or {}).get("exe") or "")
    return bool(game_dir) and (
        os.path.realpath(row.get("directory") or "/nonexistent") == os.path.realpath(game_dir)
        or (bool(exe) and os.path.realpath(os.path.dirname(exe)) == os.path.realpath(game_dir)))


def entry_matches(row, cfg, game_dir):
    exe = str(((cfg or {}).get("game") or {}).get("exe") or "")
    name = re.sub(r"[^a-z0-9]", "", f"{row['name']} {row['slug']}".lower())
    if same_dir(row, cfg, game_dir):
        return True
    return row["runner"] == "wine" and ("match3dreborn" in name or exe.endswith(EXE))


def lutris_find(args):
    found = []
    if os.path.exists(args.db):
        db = sqlite3.connect(args.db)
        db.row_factory = sqlite3.Row
        for row in db.execute("select * from games where installed = 1"):
            row = dict(row)
            path, cfg = read_config(args.games, row.get("configpath") or "")
            if not entry_matches(row, cfg, args.game_dir):
                continue
            game, wine, system = (cfg or {}).get("game") or {}, (cfg or {}).get("wine") or {}, (cfg or {}).get("system") or {}
            found.append({
                "id": row["id"], "name": row["name"], "slug": row["slug"], "configpath": row["configpath"],
                "config_file": path, "exe": game.get("exe", ""), "prefix": game.get("prefix", ""),
                "wine_version": wine.get("version", ""), "custom_wine_path": wine.get("custom_wine_path", ""),
                "written_by_patcher": bool(cfg and os.path.exists(path) and "m3dr-linux-patcher" in open(path, encoding="utf-8").read(200)),
                "env": system.get("env") or {}, "overrides": wine.get("overrides") or {},
                "same_dir": same_dir(row, cfg, args.game_dir),
            })
    out_json(found)


def lutris_config(args):
    return {
        "game": {"arch": "win64", "exe": os.path.join(args.game_dir, EXE), "prefix": args.prefix,
                 "working_dir": args.game_dir},
        "system": {"env": {"DOTNET_EnableWriteXorExecute": "0", "DOTNET_SYSTEM_GLOBALIZATION_INVARIANT": "1"},
                   "gamescope": False},
        "wine": {"dxvk": True, "dxvk_version": args.dxvk, "overrides": {"ncrypt": "n,b", "winemenubuilder.exe": "d"},
                 "version": args.wine_version},
    }


def lutris_add(args):
    ts = int(time.time())
    configpath = f"{SLUG}-{ts}"
    os.makedirs(args.games, exist_ok=True)
    header = [f"# Written by m3dr-linux-patcher {args.patcher_version} "
              "(https://github.com/kinragiez/m3dr-linux-patcher)."]
    with open(os.path.join(args.games, f"{configpath}.yml"), "w", encoding="utf-8") as f:
        f.write("\n".join(header + yaml_dump(lutris_config(args))) + "\n")
    shutil.copy2(args.db, f"{args.db}.m3dr-backup-{ts}")
    db = sqlite3.connect(args.db)
    cols = {r[1] for r in db.execute("pragma table_info(games)")}
    row = {"name": PRODUCT, "sortname": "", "slug": SLUG, "platform": "Windows", "runner": "wine",
           "directory": args.game_dir, "installed": 1, "installed_at": ts, "configpath": configpath,
           "has_custom_banner": 0, "has_custom_icon": 0, "has_custom_coverart_big": 0, "playtime": 0.0}
    row = {k: v for k, v in row.items() if k in cols}
    cur = db.execute(f"insert into games ({', '.join(row)}) values ({', '.join('?' * len(row))})", list(row.values()))
    db.commit()
    out_json({"id": cur.lastrowid, "configpath": configpath, "backup": f"{args.db}.m3dr-backup-{ts}"})


def lutris_remove(args):
    db = sqlite3.connect(args.db)
    row = db.execute("select configpath from games where id = ?", (args.id,)).fetchone()
    if not row:
        sys.exit(f"no Lutris game with id {args.id}")
    shutil.copy2(args.db, f"{args.db}.m3dr-backup-{int(time.time())}")
    db.execute("delete from games where id = ?", (args.id,))
    db.commit()
    path = os.path.join(args.games, f"{row[0]}.yml")
    if os.path.exists(path):
        os.replace(path, path + ".removed")
    print(f"removed Lutris entry {args.id} (config kept as {path}.removed)")


def lutris_check(args):
    """Prints one problem per line; nothing when the entry looks right."""
    path, cfg = read_config(args.games, args.configpath)
    if cfg is None:
        print(f"FAIL config file missing or unreadable: {path}")
        return
    game, wine, system = cfg.get("game") or {}, cfg.get("wine") or {}, cfg.get("system") or {}
    exe = game.get("exe") or ""
    if not os.path.isfile(exe):
        print(f"FAIL game exe not found: {exe or '(not set)'}")
    if not game.get("prefix"):
        print("FAIL no Wine prefix set")
    elif not os.path.isdir(os.path.join(game["prefix"], "drive_c")):
        print(f"FAIL Wine prefix doesn't exist yet: {game['prefix']}")
    if str((wine.get("overrides") or {}).get("ncrypt", "")).replace(" ", "") not in ("n,b", "native,builtin"):
        print("FAIL DLL override ncrypt=n,b missing (the launcher's update check fails without it)")
    env = system.get("env") or {}
    for key in ("DOTNET_EnableWriteXorExecute", "DOTNET_SYSTEM_GLOBALIZATION_INVARIANT"):
        want = "0" if key == "DOTNET_EnableWriteXorExecute" else "1"
        if str(env.get(key, "")) != want:
            print(f"FAIL environment variable {key}={want} missing")
    if wine.get("dxvk") is False:
        print("FAIL DXVK is turned off (the game needs it for Direct3D 11)")
    elif wine.get("dxvk_version") and args.runtime_dir and not os.path.isfile(
            os.path.join(args.runtime_dir, "dxvk", str(wine["dxvk_version"]), "x64", "d3d11.dll")):
        print(f"WARN DXVK {wine['dxvk_version']} isn't in Lutris yet (run: m3dr-patcher update)")
    version = wine.get("version") or ""
    wine_bin = wine.get("custom_wine_path") if version == "custom" else (
        os.path.join(args.wine_dir, version, "bin", "wine") if version and args.wine_dir else "")
    print(f"WINE {wine_bin or '(Lutris default)'}")


# ------------------------------------------------------------- runtime ----

class PE:
    def __init__(self, path):
        self.f = open(path, "rb")
        head = self.f.read(4096)
        nt = struct.unpack_from("<I", head, 0x3c)[0]
        if head[nt:nt + 4] != b"PE\0\0":
            raise ValueError("not a PE file")
        count = struct.unpack_from("<H", head, nt + 6)[0]
        opt_size = struct.unpack_from("<H", head, nt + 20)[0]
        sec = nt + 24 + opt_size
        self.sections = []
        for i in range(count):
            vsize, va, rsize, raw = struct.unpack_from("<IIII", head, sec + i * 40 + 8)
            chars = struct.unpack_from("<I", head, sec + i * 40 + 36)[0]
            self.sections.append((va, max(vsize, rsize), raw, rsize, chars))

    def read(self, rva, size):
        for va, vsize, raw, rsize, _ in self.sections:
            if va <= rva < va + vsize:
                if rva - va + size > rsize:
                    return b""
                self.f.seek(raw + rva - va)
                return self.f.read(size)
        return b""

    def code(self):
        for va, _, raw, rsize, chars in self.sections:
            if chars & 0x20000000:  # IMAGE_SCN_MEM_EXECUTE
                self.f.seek(raw)
                yield va, self.f.read(rsize)


def release_info(game_dir):
    files = sorted(glob.glob(os.path.join(game_dir, ".local", "installed-manifest*.json")), key=os.path.getmtime)
    for path in reversed(files):
        try:
            with open(path, encoding="utf-8") as f:
                payload = json.loads(base64.b64decode(json.load(f)["payload"]))
            return payload.get("releaseId", ""), payload.get("sequence")
        except (OSError, ValueError, KeyError):
            continue
    return "", None


def runtime(args):
    result = {"release": "", "native_sha256": "", "tested": False, "checks": [], "ok": True}
    result["release"], _ = release_info(args.game_dir)
    path = os.path.join(args.game_dir, NATIVE_DLL)
    if not os.path.isfile(path):
        result["checks"].append(["WARN", "runtime", "Match3D.Native.dll isn't there yet; the launcher downloads it "
                                 "on the first start. Run the check again after that."])
        out_json(result)
        return
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    result["native_sha256"] = h.hexdigest()
    if args.manifest:
        with open(args.manifest, encoding="utf-8") as f:
            tested = json.load(f).get("tested_runtime", [])
        result["tested"] = any(t.get("native_sha256") == result["native_sha256"] for t in tested)
    pe = PE(path)

    apis = [m.group(2)[0] for va, data in pe.code() for m in TV_SITE.finditer(data)]
    winrt = apis.count(2)
    if winrt == 2:
        result["checks"].append(["OK", "TV video", "the 2 places that pick the TV video backend are where expected"])
    elif winrt == 0 and apis.count(0) >= 2:
        result["checks"].append(["OK", "TV video", "the runtime already uses MediaFoundation; no patch needed"])
    else:
        result["checks"].append(["FAIL", "TV video", f"found {winrt} backend sites (expected 2): this runtime "
                                 "build changed, so TVs will stay on \"Loading video...\""])

    bad = [name for slot, call, name in WASD_CALLS
           if (code := pe.read(call, 6))[:2] != b"\xff\x15"
           or (call + 6 + struct.unpack_from("<i", code, 2)[0]) != slot]
    result["checks"].append(["OK", "WASD keys", "the movement code is where expected"] if not bad else
                            ["FAIL", "WASD keys", f"the movement code changed ({', '.join(bad)}); the stuck "
                             "Ctrl/Alt fix and the host fix switch themselves off"])
    for what, spots in HOST_CHECKS:
        ok = not bad and all(pe.read(rva, len(bytes.fromhex(hx))) == bytes.fromhex(hx) for rva, hx in spots)
        result["checks"].append(["OK", what, "the check to skip is where expected"] if ok else
                                ["FAIL", what, "this runtime build changed; WASD stays off in rooms you host"])
    result["ok"] = all(c[0] != "FAIL" for c in result["checks"])
    out_json(result)


# ------------------------------------------------------------ registry ----

def reg_escape(s):
    return s.replace("\\", "\\\\").replace('"', '\\"')


def reg_file(args):
    dll = r"C:\windows\system32\rebornmf.dll"
    lines = ["Windows Registry Editor Version 5.00", ""]
    if args.uninstall:
        for scheme in ("http:", "https:"):
            lines += [f"[{SCHEMES}\\{scheme}]", f'"{HTTP_CLSID}"=-', ""]
        lines += [f"[{SCHEMES}\\file:]", f'"{FILE_CLSID}"=-', ""]
        lines += [f"[-HKEY_LOCAL_MACHINE\\Software\\Classes\\CLSID\\{HTTP_CLSID}]", "",
                  f"[-HKEY_LOCAL_MACHINE\\Software\\Classes\\CLSID\\{FILE_CLSID}]", "",
                  "[-HKEY_CURRENT_USER\\Software\\Match3DRebornTV]", ""]
    else:
        for clsid, name in ((HTTP_CLSID, "Match3D Reborn TV http scheme handler"),
                            (FILE_CLSID, "Match3D Reborn TV backend switch (file: pass-through)")):
            key = f"HKEY_LOCAL_MACHINE\\Software\\Classes\\CLSID\\{clsid}"
            lines += [f"[{key}]", f'@="{reg_escape(name)}"', "",
                      f"[{key}\\InprocServer32]", f'@="{reg_escape(dll)}"', '"ThreadingModel"="Both"', ""]
        for scheme in ("http:", "https:"):
            lines += [f"[{SCHEMES}\\{scheme}]", f'"{HTTP_CLSID}"="Match3D Reborn TV http scheme handler"', ""]
        lines += [f"[{SCHEMES}\\file:]", f'"{FILE_CLSID}"="Match3D Reborn TV backend switch"', ""]
        lines += ["[HKEY_CURRENT_USER\\Software\\Match3DRebornTV]", f'"HelperCommand"="{reg_escape(args.helper)}"', ""]
        # WinForms in the launcher calls user32.GetThreadDpiHostingBehavior
        # (missing in Wine 8.3) unless the launcher sees Windows 8.1.
        lines += ["[HKEY_CURRENT_USER\\Software\\Wine\\AppDefaults\\Match3D Reborn.exe]", '"Version"="win81"', ""]
    with open(args.out, "w", encoding="utf-16") as f:  # UTF-16 with BOM, like regedit
        f.write("\r\n".join(lines) + "\r\n")


# ----------------------------------------------------------------- logs ----

def log_summary(args):
    user = os.environ.get("USER") or os.path.basename(os.path.expanduser("~"))
    path = os.path.join(args.prefix, "drive_c", "users", user, "Temp", "rebornmf.log")
    if not os.path.isfile(path):
        print("INFO no game session logged yet (start the game once)")
        return
    with open(path, encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()
    start = max((i for i, l in enumerate(lines) if "tv patch: game process" in l), default=None)
    if start is None:
        print("INFO the log has no game session yet")
        return
    session = lines[start:]
    when = session[0][:8]
    text = "\n".join(session)

    def has(s):
        return s in text

    print(f"INFO last game session started at {when} (log: {path})")
    m = re.search(r"tv patch: (\d+) of (\d+) sites patched", text)
    if m and m.group(1) == m.group(2) != "0":
        print("OK   TV video backend switched to MediaFoundation")
    elif has("runtime changed - nothing patched"):
        print("FAIL TV video: the runtime build changed, the backend switch did nothing")
    elif has("tv patch: already applied"):
        print("OK   TV video: runtime already uses MediaFoundation")
    else:
        print("WARN TV video: the backend switch didn't run (was the game window opened?)")
    print("OK   video picture bridge installed" if has("d3d bridge: installed") else
          "WARN video picture bridge not installed")
    print("OK   video seeking added" if has("seeking added") else "WARN video seeking not added")
    if has("wasd: host check skipped"):
        print("OK   WASD works in rooms you host")
    elif has("runtime build differs"):
        print("FAIL WASD fix: the runtime build changed, the fix switched itself off")
    elif has("REBORN_WASD_HOSTFIX=0"):
        print("INFO WASD host fix turned off with REBORN_WASD_HOSTFIX=0")
    opened = len(re.findall(r"rebornmf: open http", text))
    ready = len(re.findall(r"rebornmf: ready http", text))
    failed = len(re.findall(r"rebornmf: failed http", text))
    if opened:
        print(f"INFO TV links opened: {opened}, ready to play: {ready}, failed: {failed}")
    if re.search(r"could not start helper|helper not reachable|no reply from helper", text):
        print("FAIL the TV download helper didn't start; check python3 and ffmpeg (m3dr-patcher check)")
    elif re.search(r"rebornmf: helper: \d+", text):
        print("WARN the TV download helper refused a link (live streams aren't supported); "
              "see ~/.cache/match3d-reborn-tv/helper.log")


def vercmp(args):
    def key(v):
        return [int(x) if x.isdigit() else x for x in re.split(r"[.\-]", v.lstrip("v"))]
    a, b = key(args.a), key(args.b)
    print((a > b) - (a < b))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("lutris-paths"); s.add_argument("--kind", default="native"); s.set_defaults(
        fn=lambda a: print("\n".join(f"{k}={json.dumps(v)}" for k, v in lutris_paths(a.kind).items())))
    s = sub.add_parser("lutris-find"); s.add_argument("--db"); s.add_argument("--games"); s.add_argument("--game-dir", default="")
    s.set_defaults(fn=lutris_find)
    s = sub.add_parser("lutris-add")
    for opt in ("--db", "--games", "--game-dir", "--prefix", "--wine-version", "--dxvk", "--patcher-version"):
        s.add_argument(opt, required=True)
    s.set_defaults(fn=lutris_add)
    s = sub.add_parser("lutris-remove"); s.add_argument("--db"); s.add_argument("--games"); s.add_argument("--id", type=int)
    s.set_defaults(fn=lutris_remove)
    s = sub.add_parser("lutris-check"); s.add_argument("--games"); s.add_argument("--configpath"); s.add_argument("--wine-dir", default="")
    s.add_argument("--runtime-dir", default="")
    s.set_defaults(fn=lutris_check)
    s = sub.add_parser("runtime"); s.add_argument("--game-dir", required=True); s.add_argument("--manifest")
    s.set_defaults(fn=runtime)
    s = sub.add_parser("reg-file"); s.add_argument("--out", required=True); s.add_argument("--helper", default="")
    s.add_argument("--uninstall", action="store_true"); s.set_defaults(fn=reg_file)
    s = sub.add_parser("log-summary"); s.add_argument("--prefix", required=True); s.set_defaults(fn=log_summary)
    s = sub.add_parser("vercmp"); s.add_argument("a"); s.add_argument("b"); s.set_defaults(fn=vercmp)
    args = p.parse_args()
    args.fn(args)


if __name__ == "__main__":
    main()
