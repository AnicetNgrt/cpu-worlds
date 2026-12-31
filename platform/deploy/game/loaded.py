"""Percent of its time that this VM loses to its host while all its processors work for 12 seconds."""
import multiprocessing, time

def spent():
    v = [int(x) for x in open('/proc/stat').readline().split()[1:9]]
    return v[7], sum(v)

def work(end):
    while time.time() < end: sum(range(20000))

all_ = [multiprocessing.Process(target=work, args=(time.time() + 13,)) for _ in range(multiprocessing.cpu_count())]
for p in all_: p.start()
time.sleep(1); lost, total = spent()
time.sleep(11); lost, total = spent()[0] - lost, spent()[1] - total
for p in all_: p.join()
print(round(100 * lost / total, 1))
