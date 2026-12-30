#!/usr/bin/env python3
"""Asks the live link for its page once, and adds one line to ~/watch-data/up.jsonl."""
import datetime, http.cookiejar, json, os, time, urllib.request

started = time.time()
try:
    browser = urllib.request.build_opener(urllib.request.HTTPCookieProcessor(http.cookiejar.CookieJar()))
    with browser.open(os.environ['GAME_URL'].split('#')[0], timeout=20) as r:
        up = r.status == 200 and len(r.read()) > 500
except OSError:
    up = False
with open(os.path.expanduser('~/watch-data/up.jsonl'), 'a') as f:
    print(json.dumps({'at': datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ'), 'up': up, 'ms': round((time.time() - started) * 1000)}), file=f)
