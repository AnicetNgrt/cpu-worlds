"""standstill.py SECONDS: reads the clock every millisecond, before all other programs of this VM (sudo chrt -f 1), and prints the longest time in ms
in which it got no turn, and how often it was over 15 ms. Such a VM stood still: its host gave it nothing. The mean of the stolen time does not show it."""
import sys, time
end, last, longest, often = time.monotonic() + float(sys.argv[1]), time.monotonic(), 0, 0
while last < end:
    time.sleep(.001)
    now = time.monotonic(); gap = 1000 * (now - last); last = now
    longest = max(longest, gap); often += gap > 15
print(round(longest), often)
