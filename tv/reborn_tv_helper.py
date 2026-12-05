#!/usr/bin/env python3
"""Local helper that makes Match3D Reborn TV videos playable under Wine 8.3.

Wine 8.3's MediaFoundation can't open http(s) URLs or HLS playlists.
rebornmf.dll (the http/https scheme handler in the game's prefix) asks this
helper to "prepare" a TV media URL. The helper downloads it once with ffmpeg
(HLS or MP4), remuxes it into an ordinary MP4 file without re-encoding, and
returns the file's Windows path (Z:\\...). Wine then plays the file like the
login-screen video.

  GET /health            -> "ok"
  GET /prepare?url=URL   -> 200 + Windows path when the file is ready,
                            or 502 + reason (e.g. live streams).

Files live in ~/.cache/match3d-reborn-tv/ and are deleted after a day, or
sooner when the cache passes 4 GB. The helper exits after 3 idle hours.
"""
import hashlib
import http.server
import os
import re
import socketserver
import ssl
import subprocess
import sys
import threading
import time
import urllib.parse
import urllib.request

PORT = int(os.environ.get("REBORN_TV_HELPER_PORT", "47851"))
CACHE = os.path.expanduser(os.environ.get("REBORN_TV_CACHE", "~/.cache/match3d-reborn-tv"))
MAX_AGE_S = 24 * 3600
MAX_CACHE_BYTES = 4 * 1024**3
IDLE_EXIT_S = 3 * 3600
JOB_TIMEOUT_S = 30 * 60
FFMPEG = os.environ.get("REBORN_TV_FFMPEG", "ffmpeg")

os.makedirs(CACHE, exist_ok=True)
LOG = open(os.path.join(CACHE, "helper.log"), "a", buffering=1)
jobs = {}            # url -> Job
jobs_lock = threading.Lock()
last_activity = time.time()


def log(msg):
    LOG.write(time.strftime("%Y-%m-%d %H:%M:%S ") + msg + "\n")


def redact(url):
    """Media URLs carry a capability token; keep logs free of it."""
    return re.sub(r"/[0-9a-fA-F]{24,}", "/<id>", url)


# macOS's own CA bundle. python.org's Python for macOS has no CA certificates
# until its "Install Certificates" step runs, so https fetches would fail.
MACOS_CA = "/etc/ssl/cert.pem"


def ssl_context():
    ctx = ssl.create_default_context()
    if sys.platform == "darwin" and os.path.exists(MACOS_CA):
        ctx.load_verify_locations(MACOS_CA)
    return ctx


SSL_CONTEXT = ssl_context()


def fetch_text(url):
    with urllib.request.urlopen(url, timeout=30, context=SSL_CONTEXT) as r:
        return r.read(2_000_000).decode("utf-8", "replace")


def is_live_hls(url):
    """True if an HLS playlist (or its first variant) has no #EXT-X-ENDLIST."""
    text = fetch_text(url)
    if "#EXT-X-STREAM-INF" in text:
        lines = [l.strip() for l in text.splitlines()]
        for i, l in enumerate(lines):
            if l.startswith("#EXT-X-STREAM-INF"):
                nxt = next((x for x in lines[i + 1:] if x and not x.startswith("#")), None)
                if nxt:
                    text = fetch_text(urllib.parse.urljoin(url, nxt))
                break
    return "#EXTINF" in text and "#EXT-X-ENDLIST" not in text


def looks_like_hls(url):
    path = urllib.parse.urlsplit(url).path.lower()
    return path.endswith(".m3u8") or path.endswith("/root")


def cleanup():
    now = time.time()
    files = []
    for name in os.listdir(CACHE):
        if not name.endswith(".mp4"):
            continue
        p = os.path.join(CACHE, name)
        try:
            st = os.stat(p)
        except FileNotFoundError:
            continue
        if now - st.st_mtime > MAX_AGE_S:
            os.unlink(p)
        else:
            files.append((st.st_mtime, st.st_size, p))
    total = sum(f[1] for f in files)
    for _, size, p in sorted(files):
        if total <= MAX_CACHE_BYTES:
            break
        os.unlink(p)
        total -= size


class Job:
    def __init__(self, url):
        self.url = url
        self.done = threading.Event()
        self.path = None
        self.error = None
        threading.Thread(target=self.run, daemon=True).start()

    def run(self):
        key = hashlib.sha256(self.url.encode()).hexdigest()[:32]
        final = os.path.join(CACHE, key + ".mp4")
        tmp = final + ".part"
        started = time.time()
        try:
            if os.path.exists(final):
                os.utime(final)
                self.path = final
                return
            hls = looks_like_hls(self.url)
            if hls and is_live_hls(self.url):
                raise RuntimeError("live streams are not supported")
            cmd = [FFMPEG, "-nostdin", "-hide_banner", "-loglevel", "error", "-y",
                   "-rw_timeout", "30000000"]
            if hls:
                # Launcher segment URLs are opaque capability paths without
                # media file extensions.
                cmd += ["-allowed_extensions", "ALL", "-extension_picky", "0"]
            cmd += ["-i", self.url, "-map", "0:v:0", "-map", "0:a:0?", "-c", "copy",
                    "-movflags", "+faststart", "-f", "mp4", tmp]
            p = subprocess.run(cmd, capture_output=True, text=True, timeout=JOB_TIMEOUT_S)
            if p.returncode != 0 or not os.path.exists(tmp) or os.path.getsize(tmp) == 0:
                raise RuntimeError("ffmpeg failed: " + redact(p.stderr.strip())[-400:])
            os.replace(tmp, final)
            self.path = final
            log("ready %s %.1f MB in %.1fs (%s)" % (redact(self.url), os.path.getsize(final) / 1e6,
                                                   time.time() - started, "hls" if hls else "file"))
        except Exception as e:  # report every failure to the caller
            self.error = str(e) or e.__class__.__name__
            log("failed %s: %s" % (redact(self.url), self.error))
            try:
                os.unlink(tmp)
            except FileNotFoundError:
                pass
        finally:
            self.done.set()
            cleanup()


class Handler(http.server.BaseHTTPRequestHandler):
    def reply(self, code, text):
        body = text.encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        global last_activity
        last_activity = time.time()
        parts = urllib.parse.urlsplit(self.path)
        if parts.path == "/health":
            return self.reply(200, "ok")
        if parts.path != "/prepare":
            return self.reply(404, "not found")
        url = urllib.parse.parse_qs(parts.query).get("url", [""])[0]
        if not re.match(r"https?://", url):
            return self.reply(400, "bad url")
        with jobs_lock:
            job = jobs.get(url)
            if job is None or (job.done.is_set() and job.error):
                job = jobs[url] = Job(url)
        job.done.wait(JOB_TIMEOUT_S + 60)
        last_activity = time.time()
        if job.path:
            return self.reply(200, "Z:" + job.path.replace("/", "\\"))
        return self.reply(502, job.error or "timed out")

    def log_message(self, fmt, *args):
        pass


class Server(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True


def main():
    try:
        srv = Server(("127.0.0.1", PORT), Handler)
    except OSError:
        return 0  # another helper is already running
    # Detach from the game's terminal/pipes and process group.
    devnull = os.open(os.devnull, os.O_RDWR)
    for fd in (0, 1, 2):
        os.dup2(devnull, fd)
    try:
        os.setsid()
    except OSError:
        pass
    log("started on port %d" % PORT)
    cleanup()
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    while True:
        time.sleep(60)
        busy = any(not j.done.is_set() for j in list(jobs.values()))
        if not busy and time.time() - last_activity > IDLE_EXIT_S:
            log("idle, exiting")
            return 0


if __name__ == "__main__":
    sys.exit(main())
