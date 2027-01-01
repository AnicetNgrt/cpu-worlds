// When too few VMs draw for the players: should everybody go to the version before? Once at 10:09 both sets lost most of their VMs in the same second and had them again within the minute, and going back helped nobody.
// So: after SOON when the version before draws with a WHOLE set, after more than LONG when it has at least FEW and more than here. While neither has, everybody stays, and it is asked again every second.
// A gateway that says nothing gives no pictures at all, so there it is SILENT. When the version before is silent too, the VM of both gateways is gone, and after LONG the old game is what is left.
// A version that lost its players this way gets them back by itself only after it was healthy for RESTED without a break, see `rest`. Otherwise two weak sets would throw them to and fro.
export const FEW = 5, WHOLE = 12, SOON = 15000, LONG = 60000, SILENT = 4000, AGAIN = 60000, RESTED = 300000; // VMs, ms
export function dip() {
  let since = null, told = -Infinity;
  /** n: VMs that draw here now, null when the gateway is silent. there: asks how many draw on the version before. Gives {alarm: what to write down, to: 'back' or 'live'} */
  return async (n, there, t) => {
    if (n !== null && n >= FEW) { since = null; return {}; }
    since ??= t;
    const lasts = t - since;
    if (lasts < SILENT) return {};
    const others = await there(), result = {};
    if (t - told >= AGAIN) { told = t; result.alarm = {few: n, silent: n === null || undefined, seconds: Math.round(lasts / 1000), version_before: others}; }
    if (others >= FEW && others > (n ?? 0) && (n === null || lasts > (others >= WHOLE ? SOON : LONG))) result.to = 'back';
    else if (n === null && !others && lasts > LONG) result.to = 'live';
    return result;
  };
}
/** For the version that everybody was just sent away from. n: VMs that draw there now, asked once a second. True as soon as it has rested */
export function rest() {
  let since = null;
  return (n, t) => { if (!(n >= FEW)) since = null; else since ??= t; return since !== null && t - since >= RESTED; };
}

// A paused tab keeps its socket and the time of its most recent receipt.
// The clock for a stall runs only while this stream is asking for frames.
// A reload can also open a new stream between two samples, without a pause.
export function waitingForFrame(p, sinceShown, t) {
  if (sinceShown == null) p.blank ??= t;
  else p.blank = null;
  return Math.max(0, Math.min(t - p.here, sinceShown ?? t - p.blank));
}
