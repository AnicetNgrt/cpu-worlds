# Is a larger number of VMs faster? Runs on the joining VM while `engine serve --workers FILE` runs: python3 scale.py FOLDER WORKERS.all FILE LOG [meter options]
# FOLDER holds `meter`; LOG is what serve prints. Every count of VMs is measured in every round, in changing order, because the load of the hosts changes by the minute.
import json, os, random, statistics, subprocess, sys, time
folder, everyone, listed, log = sys.argv[1:5]; extra = sys.argv[5:]; hosts = open(everyone).read().split()
counts = [int(n) for n in os.environ.get("COUNTS", "5 10 20 40").split()]; rates = os.environ.get("RATES", "24 60 240").split(); rounds = int(os.environ.get("ROUNDS", "2")); seconds = os.environ.get("SECONDS_EACH", "4")
rows = {}; random.seed(1)
for _ in range(rounds):
    for n in random.sample(counts, len(counts)):
        open(listed, "w").write("\n".join(hosts[:n]) + "\n"); time.sleep(1.5)
        for rate in rates:
            start = os.path.getsize(log)
            run = subprocess.run([folder + "/meter", "--fps", rate, "--seconds", seconds, "--skip", "1", "--min", str(n), "--max", str(n), *extra], capture_output=True, text=True)
            try: m = json.loads(run.stdout)
            except ValueError: print(n, rate, run.stderr.strip(), flush=True); continue
            with open(log) as f: f.seek(start); lines = [json.loads(x) for x in f if x.startswith("{") and x.endswith("}\n")][1:]
            mean = lambda k: statistics.mean(x[k] for x in lines) if lines else 0
            rows.setdefault((rate, n), []).append([m["fps"], m["longest_gap_ms"], m["delay_ms"], m["delay_99_ms"], m["vms"], m["cpu_s_per_picture"], mean("useful_cpu_s") / (n * 8), mean("useful_cpu_s") / max(1e-9, mean("cpu_s")), mean("taken_by_host"), m["wrong"]])
print("asked VMs |  fps   longest gap  delay  delay 99%%  used VMs  CPU-s/picture  useful of all cores  useful of CPU used  taken by host  wrong   (middle of %d rounds)" % rounds)
for rate in rates:
    for n in counts:
        if (rate, n) in rows: print("%5s %3d | %5.1f %8.0f ms %6.0f ms %6.0f ms %8.1f %12.2f %16.0f%% %18.0f%% %15.0f%% %8d" % (rate, n, *[statistics.median(c) * (100 if i in (6, 7, 8) else 1) for i, c in enumerate(zip(*rows[rate, n]))]))
