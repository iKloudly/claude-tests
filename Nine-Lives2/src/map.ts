export type Point = { x: number; z: number }
export type Block = Point & { w: number; d: number; h: number }
export const grid = 48,
  X = 192,
  Z = 144
export const dist = (a: Point, b: Point) => Math.hypot(a.x - b.x, a.z - b.z)
export const clamp = (a: number, min: number, max: number) => Math.max(min, Math.min(max, a))
export const districts = [
  'Catnip Heights',
  'Downtown',
  'Fishbone Docks',
  'The Mangroves',
  'The Litterbox',
  'Neon Strip',
]
export const district = (p: Point) => (p.z < 0 ? 0 : 3) + (p.x < -48 ? 0 : p.x > 48 ? 2 : 1)
export const landmarks = [
  ['Alley HQ', -24, 66, 0],
  ['Salty Paw', 24, 66, 0],
  ['Milk Bar', 72, 66, 0],
  ['Tuna Trust', 24, -30, 0],
  ['Velvet Room', 120, 114, 750],
  ['Koi Motors', -72, 66, 550],
  ['Nine Lives Vet', -24, 18, 0],
  ['Pier 9', 168, -30, 450],
  ['Purr Press', -120, -78, 900],
  ['Mud Club', -120, 114, 320],
  ['Wave FM', 72, -78, 0],
  ['Hideout', 120, 18, 650],
] as const
export const places = landmarks.map(([name, x, z, cost], i) => ({ name, x, z: z - 3, cost, i }))
export const blocks: Block[] = [],
  trees: Point[] = []
export function rng(seed: number) {
  return () => (seed = (seed * 16807) % 2147483647) / 2147483647
}
const random = rng(77)
export const centers: (Block & { zone: number; i: number })[] = []
for (let x = -168; x < X; x += 48)
  for (let z = -120; z < Z; z += 48) {
    const zone = district({ x, z }),
      i = landmarks.findIndex((a) => a[1] === x && a[2] === z - 6)
    const h =
      i === 0 ? 5 : i === 3 ? 14 : Math.round([6, 13 + random() * 23, 4, 4, 5, 8][zone] + random() * 4)
    const b = { x, z, w: 27, d: 27, h, zone, i }
    centers.push(b)
    if (i >= 0) {
      blocks.push(
        { x, z: z + 4, w: 27, h, d: 19 },
        { x: x - 9, z: z - 9.5, w: 9, d: 8, h },
        { x: x + 9, z: z - 9.5, w: 9, d: 8, h },
      )
    } else if (zone === 2 || zone === 3) {
      b.w = 18
      b.d = 18
      blocks.push(b)
    } else blocks.push(b)
    for (let s of [-1, 1]) trees.push({ x: x + s * 15.75, z: z + s * 11 })
  }
export const inside = (p: Point, b: Block, r = 0) =>
  Math.abs(p.x - b.x) < b.w / 2 + r && Math.abs(p.z - b.z) < b.d / 2 + r
export const wall = (p: Point, y: number, r = 0.38) => blocks.find((b) => b.h > y + 0.04 && inside(p, b, r))
export function ray(a: Point, b: Point, y: number, r = 0.08) {
  let near = 1
  for (const o of blocks) {
    if (o.h < y) continue
    const dx = b.x - a.x || 0.00001,
      dz = b.z - a.z || 0.00001
    let x1 = (o.x - o.w * 0.5 - r - a.x) / dx,
      x2 = (o.x + o.w * 0.5 + r - a.x) / dx,
      z1 = (o.z - o.d * 0.5 - r - a.z) / dz,
      z2 = (o.z + o.d * 0.5 + r - a.z) / dz
    let lo = Math.max(Math.min(x1, x2), Math.min(z1, z2)),
      hi = Math.min(Math.max(x1, x2), Math.max(z1, z2))
    if (lo < hi && hi > 0 && lo >= 0) near = Math.min(near, lo)
  }
  return near
}
export const route = (a: Point, b: Point) => {
  const road = (v: number) => Math.round(v / grid) * grid
  const snap = (p: Point) =>
    Math.abs(p.x - road(p.x)) < Math.abs(p.z - road(p.z))
      ? { x: road(p.x), z: p.z }
      : { x: p.x, z: road(p.z) }
  let s = snap(a),
    e = snap(b)
  if ((s.x === e.x && s.x % 48 === 0) || (s.z === e.z && s.z % 48 === 0)) return [a, s, e, b]
  const c = [
    { x: s.x, z: e.z },
    { x: e.x, z: s.z },
  ].find((p) => p.x % 48 === 0 && p.z % 48 === 0)
  if (c) return [a, s, c, e, b]
  if (s.x % 48 === 0) {
    let z = road((s.z + e.z) / 2)
    return [a, s, { x: s.x, z }, { x: e.x, z }, e, b]
  }
  let x = road((s.x + e.x) / 2)
  return [a, s, { x, z: s.z }, { x, z: e.z }, e, b]
}
export const tokens = Array.from({ length: 50 }, (_, i) => ({
  x: centers[i % 48].x + (i % 2 ? 16 : -16),
  z: centers[i % 48].z + (i >= 48 ? 5 : 0),
}))
