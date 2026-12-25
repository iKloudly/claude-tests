import * as T from 'three'
import { Obj, group, box, cyl, cone, ink, white, PI, sin } from './models'
import { centers, rng, trees } from './map'
import { sign } from './world'
const colors = [-0xff55ad, -0x52fdfa, -0xffed9a]
const names = ['GOLDEN HOUR', 'SKY CLUB', 'FISH CO.', 'BAYOU', 'CATNIP', 'PARADISE']
export function details(g: Obj, scene: T.Scene) {
  const rand = rng(565)
  // Blade signs, balcony rails and windows break up the long street elevations.
  for (const b of centers) {
    const { x, z, w, h, zone } = b
    const c = colors[zone % 3],
      side = x > 0 ? -1 : 1
    const a = group(g, x + side * (w * 0.5 + 0.48), 0, z)
    a.rotation.y = PI * 0.5 * side
    for (let k of [-1, 1]) {
      box(a, ink, 10 * k, 2.45, 0, 0.37, 4.89, 0.44)
      box(a, c, 10 * k, 2.55, 0.235, 0.17, 4.25, 0.18)
    }
    if (w > 20) {
      for (let j = -2; j <= 2; j++) {
        const screen = group(a, j * 4.8, 2, 0)
        box(screen, ink, 0, -0.83, -0.12, 1.9, 0.55, 0.51)
        for (let i = -1; i <= 1; i++)
          box(screen, 0x148e72, i * 0.48, -0.39, -0.09, 0.64, 0.55 + rand() * 0.43, 0.5)
      }
      const blade = group(a, -side * 6.5, Math.min(6.75, h + 0.9), 1.6)
      box(blade, ink, 0, 0, 0, 0.42, 1.58, 5.88)
      box(blade, c, 0, -0.72, 0, 0.49, 0.13, 6)
      box(blade, c, 0, 0.73, 0, 0.49, 0.13, 6)
      box(blade, c, 0, 0, 2.93, 0.5, 1.57, 0.14)
      const word = b.i === 0 ? 'ALLEY HQ' : b.i === 1 ? 'SALTY PAW' : names[zone]
      for (const s of [-1, 1]) {
        const label = sign(
          scene,
          word,
          x + side * (w * 0.5 + 2.08),
          blade.position.y,
          z + 6.5 + s * 0.22,
          ['#ff5da1', '#54ffe0', '#ffef98'][zone % 3],
          5.65,
        )
        if (s < 0) label.rotation.y = PI
      }
    }
    if (zone === 5 || zone === 4 || zone === 0) {
      // Street cafe parasol and tables
      const table = group(g, x + 9, 0, z + 15.55)
      cyl(table, ink, 0, 1.2, 0, 0.055, 2.4)
      cyl(table, white, 0, 0.77, 0, 0.78, 0.14)
      cone(table, zone === 5 ? 0xff3594 : 0x1cb79d, 0, 2.55, 0, 1.79, 0.65)
      for (const i of [-1, 1]) cyl(table, 0xf3794c, i * 1.06, 0.255, 0, 0.33, 0.48)
    }
    if (zone === 3) {
      for (let k = 0; k < 6; k++) {
        let q = group(g, x + rand() * 24 - 12, 0, z - 12 - rand() * 4)
        cone(q, 0x209971, 0, 0.78, 0, 0.66, 2.21)
        cone(q, 0x274e66, 0.6, 0.51, 0, 0.51, 1.5)
      }
    }
    if (zone === 2) {
      for (let k = 0; k < 3; k++) {
        const q = group(g, x + (k - 1) * 4, 0, z + 12)
        box(q, [0x368cab, 0xcb4749, 0xf89d28][k], 0, 1.54, 0, 3.8, 3, 5)
        for (let j = -2; j <= 2; j++) box(q, ink, j * 0.66, 1.5, 2.53, 0.08, 2.66, 0.06)
      }
    }
    if (zone === 1) {
      for (let s of [-1, 1]) box(a, c, s * 11.95, h / 2, -0.4, 0.23, h, 0.73)
      box(a, ink, 0, h + 1, -11, 4.8, 3, 9)
    }
  }
  for (const t of trees) {
    const o = group(g, t.x, 0, t.z)
    cyl(o, 0x45345c, 0, 0.15, 0, 0.61, 0.12)
    for (let i = 0; i < 6; i++) {
      const f = group(o)
      f.rotation.y = (i * PI) / 3
      cone(f, 0x348671, 0, 0.41, 0.45, 0.252, 0.855).rotation.x = 1.01
    }
  }
  // Long road reflections, rendered as a single translucent mesh.
  const count = 96,
    geo = new T.PlaneGeometry(1, 1)
  geo.rotateX(-PI / 2)
  const tex = document.createElement('canvas')
  tex.width = 128
  tex.height = 256
  const ctx = tex.getContext('2d')!
  for (let j = 0; j < 256; j++) {
    const width = (0.25 + rand() * 0.75) * 62
    const gradient = ctx.createLinearGradient(64 - width, 0, 64 + width, 0)
    gradient.addColorStop(0, '#ffffff00')
    gradient.addColorStop(0.5, 'white')
    gradient.addColorStop(1, '#ffffff00')
    ctx.fillStyle = gradient
    ctx.globalAlpha = sin((PI * j) / 256) ** 2
    ctx.fillRect(0, j, 128, 1)
  }
  const material = new T.MeshBasicMaterial({
    map: new T.CanvasTexture(tex),
    transparent: true,
    depthWrite: false,
    blending: T.AdditiveBlending,
  })
  const strips = new T.InstancedMesh(geo, material, count)
  const m = new T.Matrix4()
  centers.forEach((b, i) => {
    for (let k = 0; k < 2; k++) {
      m.makeScale(3 + rand() * 4, 1, 10 + rand() * 9)
      m.setPosition(b.x + (k ? 20 : -20), 0.023, b.z + 6)
      strips.setMatrixAt(i * 2 + k, m)
      strips.setColorAt(i * 2 + k, new T.Color(-colors[(b.zone + k) % 3]))
    }
  })
  scene.add(strips)
  return material
}
