#!/usr/bin/env python3
"""
Upload a Rockbox-format .scrobbler.log file to Last.fm (API 2.0).
Usage:
  1. Create a free Last.fm API account at https://last.fm
  2. Run: python3 scripts/upload_scrobbles.py /path/to/.scrobbler.log
     (or omit the path to pull /mnt/sd_0/.scrobbler.log automatically via ADB)
"""
import hashlib, json, os, subprocess, sys, time, urllib.parse, urllib.request

CFG_PATH = os.path.expanduser("~/.m5_lastfm.json")

def sig(params, secret):
    raw = "".join(f"{k}{params[k]}" for k in sorted(params) if k != "format") + secret
    return hashlib.md5(raw.encode("utf-8")).hexdigest()

def api_call(params, secret, post=False):
    params["api_sig"] = sig(params, secret)
    params["format"] = "json"
    data = urllib.parse.urlencode(params).encode("utf-8")
    url = "https://audioscrobbler.com"
    req = urllib.request.Request(url, data=data if post else None)
    if not post:
        req = urllib.request.Request(f"{url}?{data.decode('utf-8')}")
    with urllib.request.urlopen(req, timeout=15) as r:
        return json.loads(r.read().decode("utf-8"))

def get_session():
    if os.path.exists(CFG_PATH):
        with open(CFG_PATH) as f:
            return json.load(f)
    api_key = input("Last.fm API Key: ").strip()
    secret = input("Last.fm Shared Secret: ").strip()
    tok_res = api_call({"method": "auth.getToken", "api_key": api_key}, secret)
    token = tok_res["token"]
    print(f"\nAuthorize in browser:\n  https://last.fm{api_key}&token={token}\n")
    input("Press Enter after clicking 'Yes, allow access'...")
    sess = api_call({"method": "auth.getSession", "api_key": api_key, "token": token}, secret)
    cfg = {"api_key": api_key, "secret": secret, "sk": sess["session"]["key"]}
    with open(CFG_PATH, "w") as f:
        json.dump(cfg, f, indent=2)
    return cfg

def main():
    log_file = sys.argv[1] if len(sys.argv) > 1 else "/tmp/m5_scrobbler.log"
    if len(sys.argv) <= 1:
        subprocess.run(["adb", "pull", "/mnt/sd_0/.scrobbler.log", log_file], check=True)

    tracks = []
    with open(log_file, encoding="utf-8", errors="replace") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            parts = line.rstrip("\r\n").split("\t")
            if len(parts) >= 7 and parts[5] == "L":
                ts = int(parts[6]) if int(parts[6]) > 946684800 else int(time.time())
                tracks.append((parts[0], parts[1], parts[2], ts))

    if not tracks:
        print("No 'L' (listened) scrobbles found in log.")
        return

    cfg = get_session()
    for i in range(0, len(tracks), 50):
        batch = tracks[i:i+50]
        params = {"method": "track.scrobble", "api_key": cfg["api_key"], "sk": cfg["sk"]}
        for idx, (art, alb, trk, ts) in enumerate(batch):
            params[f"artist[{idx}]"] = art
            params[f"track[{idx}]"] = trk
            params[f"timestamp[{idx}]"] = str(ts)
            if alb:
                params[f"album[{idx}]"] = alb
        res = api_call(params, cfg["secret"], post=True)
        accepted = res.get("scrobbles", {}).get("@attr", {}).get("accepted", 0)
        print(f"Submitted batch {i//50 + 1}: {accepted}/{len(batch)} scrobbles accepted.")

if __name__ == "__main__":
    main()
