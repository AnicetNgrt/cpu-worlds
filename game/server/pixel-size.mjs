// The client picks an output grid and a sampling pattern. Camera, lighting
// and quality stay fixed. The old request names only the source width.
const output = [960, 640, 480, 384, 320, 192]
const sizes = new Map([...output, 1920, 1280, 768].map(w => [w, {w, h: w * 9 / 16}]))
export function requestPixels(client, w, samples, percent = 10) {
  if (w === 0) client.nextRaster = null
  else if (samples === undefined) {
    if (sizes.has(w)) client.nextRaster = sizes.get(w)
  } else if ([1, 4, 8, 16].includes(samples) && Number.isInteger(w) &&
      output.includes(w / Math.ceil(Math.sqrt(samples))) &&
      Number.isInteger(percent) && percent >= 1 && percent <= 100) {
    client.nextRaster = {w, h: w * 9 / 16, pixelSamples: samples, edgePercent: samples > 1 ? percent : 0}
  }
}

// Fold successive clicks into one encoder restart. A pending change applies
// even if no more messages arrive. Changes at the same size can apply now.
export function raster(client, defaults, now) {
  const next = client.nextRaster
  if (next !== undefined) {
    const resize = next?.w !== client.raster?.w
    if (!resize || client.resizeAt === undefined || now >= client.resizeAt) {
      client.raster = next
      client.nextRaster = undefined
      if (resize) client.resizeAt = now + 250
    }
  }
  return client.raster ?? defaults
}

// The coded packet carries the number of detected edges and just the
// winning sample indices before the light records. Send their count as
// metadata, so the browser can split a packet without copying the video.
export function edgeSamples(head, coded) {
  const count = coded.lights.readUInt32LE(0)
  const bytes = 4 * Math.ceil(count * head.edgePercent / 100)
  const side = Math.ceil(Math.sqrt(head.pixelSamples))
  if (count > head.w * head.h / (side * side) || bytes + 4 > coded.lights.length)
    throw Error('Invalid edge count')
  head.edgeCount = count
  const samples = coded.lights.subarray(4, 4 + bytes)
  coded.lights = coded.lights.subarray(4 + bytes)
  return samples
}
