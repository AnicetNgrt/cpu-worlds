import {performance} from 'node:perf_hooks'

// Presentation timing stays relative to the gateway. The physical clock
// continues across a gateway restart, including the ring and ocean phases.
const origin=Number(process.env.PERI_ORIGIN_MS)
const shift=Number.isFinite(origin)&&origin>0?(performance.timeOrigin-origin)*.001:0
export const worldSecond=t=>t+shift
