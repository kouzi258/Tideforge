// Rebuild the Windows application icon from the in-game insignia.
const fs = require('node:fs')
const path = require('node:path')
const sizes = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]
const directory = Buffer.alloc(6 + 16 * sizes.length)
directory.writeUInt16LE(1, 2)
directory.writeUInt16LE(sizes.length, 4)
let offset = directory.length
const pages = sizes.map((n, index) => {
  const row = 6 + 16 * index
  directory[row] = directory[row + 1] = n % 256
  directory.writeUInt16LE(1, row + 4)
  directory.writeUInt16LE(32, row + 6)
  const bytes = Buffer.alloc(40 + n * n * 4 + Math.ceil(n / 32) * n * 4)
  bytes.writeUInt32LE(40)
  bytes.writeInt32LE(n, 4)
  bytes.writeInt32LE(2 * n, 8)
  bytes.writeUInt16LE(1, 12)
  bytes.writeUInt16LE(32, 14)
  bytes.writeUInt32LE(n * n * 4, 20)
  for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) {
    let r = 0, g = 0, b = 0, a = 0
    for (let sy = 0.0625; sy < 1; sy += 0.125) for (let sx = 0.0625; sx < 1; sx += 0.125) {
      const u = Math.abs((x + sx) / n - 0.5), v = (y + sy) / n
      const d = Math.hypot(Math.max(0, u - 0.3), Math.max(0, Math.abs(v - 0.5) - 0.3))
      if (d > 0.193) continue
      const h = v - u * 0.55
      const stripe = u < 0.36 && ((h > 0.127 && h < 0.262) || (h > 0.355 && h < 0.49))
      const gold = stripe || (v > 0.67 && v < 0.884 - u * 0.88)
      const rim = d > 0.17
      r += gold ? 255 : rim ? 48 : 10 + 13 * (1 - v)
      g += gold ? 209 - 25 * v : rim ? 91 : 24 + 28 * (1 - v)
      b += gold ? 113 - 40 * v : rim ? 111 : 36 + 33 * (1 - v)
      a++
    }
    const ptr = 40 + ((n - 1 - y) * n + x) * 4
    if (a) bytes.set([b / a, g / a, r / a, Math.round(a * 255 / 64)], ptr)
    else bytes[40 + n * n * 4 + (n - 1 - y) * Math.ceil(n / 32) * 4 + (x >> 3)] |= 128 >> (x % 8)
  }
  directory.writeUInt32LE(bytes.length, row + 8)
  directory.writeUInt32LE(offset, row + 12)
  offset += bytes.length
  return bytes
})
fs.writeFileSync(path.join(__dirname, '..', 'src', 'tideforge.ico'), Buffer.concat([directory, ...pages]))
