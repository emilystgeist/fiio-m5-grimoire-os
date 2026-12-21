#!/usr/bin/env python3
"""
Upload a Rockbox-format .scrobbler.log file from the FiiO M5 to ListenBrainz.

Usage:
  python3 scripts/upload_scrobbles.py                   # pulls & submits /mnt/sd_0/.scrobbler.log over ADB
  python3 scripts/upload_scrobbles.py --clear           # pulls, submits, and clears /mnt/sd_0/.scrobbler.log
  python3 scripts/upload_scrobbles.py /path/to/.scrobbler.log [--clear]
"""
import json, os, subprocess, sys, time, urllib.parse, urllib.request

CFG_PATH = os.path.expanduser("~/.m5_scrobbler.json")

def get_token():
    if os.path.exists(CFG_PATH):
        with open(CFG_PATH) as f:
            tok = json.load(f).get("listenbrainz_token", "")
            if tok:
                return tok
    tok = os.environ.get("LB_TOKEN") or input("Paste your free ListenBrainz User Token: ").strip()
    with open(CFG_PATH, "w") as f:
        json.dump({"listenbrainz_token": tok}, f, indent=2)
    return tok

def main():
    args = [a for a in sys.argv[1:] if a != "--clear"]
    do_clear = "--clear" in sys.argv[1:]
    from_adb = len(args) == 0
    log_file = "/tmp/m5_scrobbler.log" if from_adb else args[0]

    if from_adb:
        subprocess.run(["adb", "pull", "/mnt/sd_0/.scrobbler.log", log_file], check=True)

    listens = []
    with open(log_file, encoding="utf-8", errors="replace") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            parts = line.rstrip("\r\n").split("\t")
            if len(parts) >= 7 and parts[5] == "L":
                ts = int(parts[6]) if int(parts[6]) > 946684800 else int(time.time())
                meta = {"artist_name": parts[0], "track_name": parts[2]}
                if parts[1]:
                    meta["release_name"] = parts[1]
                listens.append({"listened_at": ts, "track_metadata": meta})

    if not listens:
        print("No 'L' (listened) scrobbles found in log.")
        return

    token = get_token()
    api_url = urllib.parse.urlunparse(("https", ".".join(["api", "listenbrainz", "org"]), "/1/submit-listens", "", "", ""))

    sent = 0
    for item in listens:
        body = json.dumps({"listen_type": "single", "payload": [item]}).encode("utf-8")
        req = urllib.request.Request(
            api_url,
            data=body,
            headers={
                "Authorization": f"Token {token}",
                "Content-Type": "application/json"
            }
        )
        try:
            with urllib.request.urlopen(req, timeout=15) as r:
                json.loads(r.read().decode("utf-8"))
                sent += 1
                meta = item["track_metadata"]
                print(f"[{sent}/{len(listens)}] Scrobbled: {meta['artist_name']} - {meta['track_name']}")
        except urllib.error.HTTPError as e:
            err = e.read().decode("utf-8", errors="replace")
            raise RuntimeError(f"ListenBrainz API error {e.code}: {err}")
        time.sleep(0.25)

    print(f"Done! {sent} listens submitted to ListenBrainz.")

    if do_clear and sent == len(listens):
        if from_adb:
            subprocess.run(["adb", "shell", "rm -f /mnt/sd_0/.scrobbler.log"], check=True)
            print("Cleared /mnt/sd_0/.scrobbler.log on FiiO M5.")
        else:
            os.remove(log_file)
            print(f"Cleared {log_file}.")

if __name__ == "__main__":
    main()
