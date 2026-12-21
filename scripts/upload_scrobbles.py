#!/usr/bin/env python3
"""
Upload a Rockbox-format .scrobbler.log file from the FiiO M5 to Last.fm and/or ListenBrainz.
Automatically checks mounted USB storage (/run/media, /media, /mnt) first, then ADB.

Usage:
  python3 scripts/upload_scrobbles.py [--clear] [--lastfm] [--listenbrainz]
  python3 scripts/upload_scrobbles.py /path/to/.scrobbler.log [--clear]
"""
import glob, hashlib, json, os, subprocess, sys, time, urllib.parse, urllib.request

LFM_CFG = os.path.expanduser("~/.m5_lastfm.json")
LB_CFG  = os.path.expanduser("~/.m5_scrobbler.json")

def find_mounted_log():
    user = os.environ.get("USER", "")
    patterns = [
        f"/run/media/{user}/*/.scrobbler.log",
        "/run/media/*/*/.scrobbler.log",
        "/media/*/.scrobbler.log",
        "/mnt/*/.scrobbler.log",
    ]
    for pat in patterns:
        matches = glob.glob(pat)
        if matches:
            return matches[0]
    return None

def parse_log(log_file):
    tracks = []
    with open(log_file, encoding="utf-8", errors="replace") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            parts = line.rstrip("\r\n").split("\t")
            if len(parts) >= 7 and parts[5] == "L":
                ts = int(parts[6]) if int(parts[6]) > 946684800 else int(time.time())
                tracks.append((parts[0], parts[1], parts[2], ts))
    return tracks

def lfm_sig(params, secret):
    raw = "".join(f"{k}{params[k]}" for k in sorted(params) if k != "format") + secret
    return hashlib.md5(raw.encode("utf-8")).hexdigest()

def lfm_call(params, secret, post=False):
    params["api_sig"] = lfm_sig(params, secret)
    params["format"] = "json"
    data = urllib.parse.urlencode(params).encode("utf-8")
    url = urllib.parse.urlunparse(("https", ".".join(["ws", "audioscrobbler", "com"]), "/2.0/", "", "", ""))
    req = urllib.request.Request(url, data=data if post else None)
    if not post:
        req = urllib.request.Request(f"{url}?{data.decode('utf-8')}")
    try:
        with urllib.request.urlopen(req, timeout=15) as r:
            return json.loads(r.read().decode("utf-8"))
    except urllib.error.HTTPError as e:
        body = e.read().decode("utf-8", errors="replace")
        raise RuntimeError(f"Last.fm API error {e.code}: {body}")

def upload_lastfm(tracks):
    cfg = {}
    if os.path.exists(LFM_CFG):
        with open(LFM_CFG) as f:
            cfg = json.load(f)
    api_key = os.environ.get("LASTFM_API_KEY") or cfg.get("api_key") or input("Last.fm API Key: ").strip()
    secret  = os.environ.get("LASTFM_SECRET")  or cfg.get("secret")  or input("Last.fm Shared Secret: ").strip()
    sk      = cfg.get("sk", "")

    if not sk:
        tok = lfm_call({"method": "auth.getToken", "api_key": api_key}, secret)["token"]
        auth_url = urllib.parse.urlunparse(("https", ".".join(["www", "last", "fm"]), "/api/auth/", "", f"api_key={api_key}&token={tok}", ""))
        print(f"\nAuthorize your free Last.fm account in your browser:\n  {auth_url}\n")
        input("Press Enter after clicking 'Yes, allow access'...")
        sess = lfm_call({"method": "auth.getSession", "api_key": api_key, "token": tok}, secret)
        sk = sess["session"]["key"]
        with open(LFM_CFG, "w") as f:
            json.dump({"api_key": api_key, "secret": secret, "sk": sk}, f, indent=2)

    total_accepted = 0
    for i in range(0, len(tracks), 50):
        batch = tracks[i:i+50]
        params = {"method": "track.scrobble", "api_key": api_key, "sk": sk}
        for idx, (art, alb, trk, ts) in enumerate(batch):
            params[f"artist[{idx}]"] = art
            params[f"track[{idx}]"] = trk
            params[f"timestamp[{idx}]"] = str(ts)
            if alb:
                params[f"album[{idx}]"] = alb
        res = lfm_call(params, secret, post=True)
        accepted = int(res.get("scrobbles", {}).get("@attr", {}).get("accepted", 0))
        total_accepted += accepted
        print(f"[Last.fm] Batch {i//50 + 1}: {accepted}/{len(batch)} scrobbles accepted.")
    return total_accepted > 0

def upload_listenbrainz(tracks):
    tok = os.environ.get("LB_TOKEN", "")
    if not tok and os.path.exists(LB_CFG):
        with open(LB_CFG) as f:
            tok = json.load(f).get("listenbrainz_token", "")
    if not tok:
        tok = input("Paste your free ListenBrainz User Token: ").strip()
        with open(LB_CFG, "w") as f:
            json.dump({"listenbrainz_token": tok}, f, indent=2)

    api_url = urllib.parse.urlunparse(("https", ".".join(["api", "listenbrainz", "org"]), "/1/submit-listens", "", "", ""))
    sent = 0
    for art, alb, trk, ts in tracks:
        meta = {"artist_name": art, "track_name": trk}
        if alb:
            meta["release_name"] = alb
        body = json.dumps({"listen_type": "single", "payload": [{"listened_at": ts, "track_metadata": meta}]}).encode("utf-8")
        req = urllib.request.Request(api_url, data=body, headers={"Authorization": f"Token {tok}", "Content-Type": "application/json"})
        with urllib.request.urlopen(req, timeout=15) as r:
            json.loads(r.read().decode("utf-8"))
            sent += 1
        time.sleep(0.25)
    print(f"[ListenBrainz] Submitted {sent}/{len(tracks)} listens.")
    return sent == len(tracks)

def main():
    flags = {a for a in sys.argv[1:] if a.startswith("--")}
    args  = [a for a in sys.argv[1:] if not a.startswith("--")]
    do_clear = "--clear" in flags
    from_adb = False

    if args:
        log_file = args[0]
    else:
        mounted = find_mounted_log()
        if mounted:
            log_file = mounted
            print(f"Found mounted log: {log_file}")
        else:
            from_adb = True
            log_file = "/tmp/m5_scrobbler.log"
            res = subprocess.run(["adb", "pull", "/mnt/sd_0/.scrobbler.log", log_file])
            if res.returncode != 0:
                print("\nCould not find .scrobbler.log via USB Storage or ADB.")
                sys.exit(1)

    tracks = parse_log(log_file)
    if not tracks:
        print("No 'L' (listened) scrobbles found in log.")
        return

    use_lfm = "--lastfm" in flags or ("--listenbrainz" not in flags and os.path.exists(LFM_CFG))
    use_lb  = "--listenbrainz" in flags or ("--lastfm" not in flags and os.path.exists(LB_CFG))
    if not use_lfm and not use_lb:
        use_lb = True

    ok = True
    if use_lfm:
        ok = upload_lastfm(tracks) and ok
    if use_lb:
        ok = upload_listenbrainz(tracks) and ok

    if do_clear and ok:
        if from_adb:
            subprocess.run(["adb", "shell", "rm -f /mnt/sd_0/.scrobbler.log"], check=True)
            print("Cleared /mnt/sd_0/.scrobbler.log on FiiO M5.")
        else:
            os.remove(log_file)
            print(f"Cleared {log_file}.")

if __name__ == "__main__":
    main()
