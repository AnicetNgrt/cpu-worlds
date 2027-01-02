// The Chrome wrapper on the test VMs forces --disable-dev-shm-usage.
// Then the shared video buffers go to TMPDIR. On disk, even the browser's
// main thread can block for seconds waiting for dirty pages to drain.
// Run the check on the machine that runs Chrome, including over SSH.
import {spawn} from 'node:child_process';

export const buffers = `if [ -w /dev/shm ] && [ -x /dev/shm ] &&
  [ "$(stat -f -c %T /dev/shm 2>/dev/null)" = tmpfs ] &&
  df -Pk /dev/shm | awk 'NR == 2 { enough = $4 >= 1048576 } END { exit !enough }' &&
  awk '/^MemAvailable:/ { enough = $2 >= 1048576 } END { exit !enough }' /proc/meminfo
then export TMPDIR=/dev/shm; fi`;

// Keep the profile outside the buffer directory. exec preserves the pid
// used to count CPU and to close the browser at the end of a flight.
export function localChrome(flags, stdio) {
  return spawn('sh', ['-c', buffers + '\nexec google-chrome "$@"', 'chrome', ...flags], {stdio});
}
