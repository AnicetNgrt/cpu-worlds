"""standstill.py SECONDS: reads the clock every millisecond, before all other programs of this VM (sudo chrt -f 1), and prints the longest time in ms
in which it got no turn, how often it was over 15 ms, and the most MB that were read from the disk in one second. A VM that got no turn stood still: its
host gave it nothing, and the mean of the stolen time does not show it. One that reads hundreds of MB brings back places it had put on its disk, and pictures wait for it."""
import sys, time
def read():
    with open('/proc/vmstat') as f: return next(int(l.split()[1]) for l in f if l.startswith('pgpgin ')) / 1024
last = time.monotonic()
end, longest, often, second, had, most = last + float(sys.argv[1]), 0, 0, last + 1, read(), 0
while last < end:
    time.sleep(.001)
    now = time.monotonic(); gap = 1000 * (now - last); last = now
    longest = max(longest, gap); often += gap > 15
    if now >= second:
        has = read(); most = max(most, (has - had) / (now - second + 1)); had, second, last = has, now + 1, time.monotonic()
print(round(longest), often, round(most))
