"""Runs on the VM of the live game's gateway, read only: which renderer draws for the players now. Prints one line as in contracts/metrics.md, or fails.
The gateway notes every change of renderer in a file. Its log names the worker of every slow job, which must belong to the renderer in that file."""
import datetime, glob, json, re, subprocess, sys, time, urllib.request

WHY = {'publish': 'a new version was put in', 'rollback': 'someone took the version before', 'unhealthy': 'too few machines of the newer version were working',
       'no whole frame': 'players waited too long for a whole picture'}
urllib.request.urlopen('http://127.0.0.1:8080/health', timeout=5).read()  # a gateway that does not answer has no renderer
[path] = glob.glob('/home/user/peri/.renderer*/current.json')
state = json.load(open(path)); now, before, since = state['to'], state['from'], state['at'] / 1000
log = subprocess.run(['journalctl', f'--since=@{int(max(since + 20, time.time() - 600))}', '--grep=Job done worker', '-n', '30', '-o', 'cat', '--no-pager'], capture_output=True, text=True, timeout=20).stdout
drew = [int(n) for n in re.findall(r'Job done worker (\d+) ', log)]
if sum(n in now['members'] for n in drew) * 2 < len(drew): sys.exit('The log shows other workers than the file')
known = state['why'] in WHY  # another note, such as "drain", is not a change of version, so its time says nothing
print(json.dumps({'version': now['version'], 'since': datetime.datetime.fromtimestamp(since, datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ') if known else None,
                  'machines': len(now['members']), 'before': before['version'] if known and before else None, 'why': WHY.get(state['why']),
                  'by_itself': state['why'] in ('unhealthy', 'no whole frame')}))
