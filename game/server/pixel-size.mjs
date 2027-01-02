// The client picks a raster, never a camera or a quality preset. A single
// width keeps the aspect ratio fixed. Strips need 16 columns and even rows.
const sizes = new Map([1920, 1280, 960, 768, 640, 480, 384, 320, 192].map(w => [w, {w, h: w * 9 / 16}]))
export function requestPixels(client, width) {
  if (width === 0 || sizes.has(width)) client.nextRaster = width
}

// Fold successive clicks into one encoder restart. A pending change applies
// even if no more messages arrive. Older pages keep the configured picture.
export function raster(client, defaults, now) {
  if (client.nextRaster !== undefined && client.nextRaster !== client.raster &&
      (client.resizeAt === undefined || now >= client.resizeAt)) {
    client.raster = client.nextRaster
    client.resizeAt = now + 250
  }
  return sizes.get(client.raster) ?? defaults
}
