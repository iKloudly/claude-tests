import * as T from 'three'
export const PI = Math.PI,
  sin = Math.sin,
  cos = Math.cos
export const cats = [
  [
    'Biscuit',
    'Orange tabby',
    'Former deli mascot. Left with the till.',
    'Zoomies',
    'Double speed for six seconds.',
    0xff8726,
    0xb43c1c,
    0x80ff8b,
    [4, 4, 3],
  ],
  [
    'Duchess',
    'Persian',
    'Won best in show. Sold the trophy twice.',
    'Hypnotic purr',
    'Calm pursuers and save 25% in stores.',
    0xfff3e5,
    0xc09cbd,
    0x3ab9ff,
    [3, 5, 3],
  ],
  [
    'Shadow',
    'Black cat',
    'Has never appeared on a security tape.',
    'Vanish',
    'Disappear from police and rivals.',
    0x353147,
    0x151529,
    0xffd635,
    [5, 2, 4],
  ],
  [
    'Tank',
    'Maine Coon',
    'The only bouncer banned from his own club.',
    'Ground pound',
    'Send the whole block flying.',
    0x966046,
    0x422947,
    0x68efbd,
    [2, 5, 5],
  ],
  [
    'Miso',
    'Siamese',
    'Parallel parked a getaway van at full speed.',
    'Yowl',
    'Stun nearby enemies. Faster cars.',
    0xffdea0,
    0x4a2e40,
    0x36dfff,
    [4, 3, 3],
  ],
  [
    'Pharaoh',
    'Sphynx',
    'Escaped a penthouse via the ceiling.',
    'Wall run',
    'Climb at triple speed without tiring.',
    0xf59588,
    0xcd586f,
    0x6bffdf,
    [5, 3, 2],
  ],
] as const
export type Obj = T.Object3D
export function group(p: Obj, x = 0, y = 0, z = 0) {
  const o = new T.Group()
  o.position.set(x, y, z)
  p.add(o)
  return o
}
const boxGeo = new T.BoxGeometry(),
  ballGeo = new T.SphereGeometry(1, 12, 9),
  tubeGeo = new T.CylinderGeometry(1, 1, 1, 12),
  coneGeo = new T.ConeGeometry(1, 1, 7)
const mats = new Map<number, T.Material>()
export function mat(c: number) {
  if (!mats.has(c))
    mats.set(
      c,
      c < 0
        ? new T.MeshBasicMaterial({ color: -c })
        : new T.MeshLambertMaterial({ color: c, flatShading: true }),
    )
  return mats.get(c)!
}
function part(
  p: Obj,
  geo: T.BufferGeometry,
  c: number,
  x: number,
  y: number,
  z: number,
  w: number,
  h: number,
  d: number,
) {
  const m = new T.Mesh(geo, mat(c))
  m.scale.set(w, h, d)
  m.position.set(x, y, z)
  p.add(m)
  return m
}
export const box = (p: Obj, c: number, x: number, y: number, z: number, w: number, h: number, d: number) =>
  part(p, boxGeo, c, x, y, z, w, h, d)
export const ball = (p: Obj, c: number, x: number, y: number, z: number, w: number, h = w, d = w) =>
  part(p, ballGeo, c, x, y, z, w, h, d)
export const cyl = (p: Obj, c: number, x: number, y: number, z: number, w: number, h: number, d = w) =>
  part(p, tubeGeo, c, x, y, z, w, h, d)
export const cone = (p: Obj, c: number, x: number, y: number, z: number, w: number, h: number, d = w) =>
  part(p, coneGeo, c, x, y, z, w, h, d)
const shadowMat = new T.MeshBasicMaterial({
  transparent: true,
  opacity: 0.32,
  color: 0x210f38,
  depthWrite: false,
})
export function shadow(p: Obj, w: number, d: number) {
  const o = cyl(p, 1, 0, 0.025, 0, w, 0.012, d)
  o.material = shadowMat
  return o
}
export const ink = 0x181632,
  white = 0xffedd3,
  gold = -0xffda36
export const outfits = [0, 0x14bdbf, 0xed2357, 0x6139ad, 0x20203e]
export type Look = {
  id: number
  fur: number
  eye: number
  hat: number
  pattern: number
  shirt: number
  shades: number
  collar: number
}
export function look(id = 0): Look {
  return {
    id,
    fur: cats[id][5],
    eye: cats[id][7],
    hat: 0,
    pattern: id === 5 ? 0 : 1,
    shirt: 1,
    shades: 1,
    collar: 0xff3463,
  }
}
export function cat(p: Obj, a: Look) {
  const { id, fur: f, eye, shirt, hat, collar } = a,
    b = cats[id][6],
    socks = id === 2 ? b : white
  const root = group(p),
    body = group(root, 0, 0.59),
    head = group(body, 0, 0.43, 0.48),
    fluff = id === 1 || id === 3
  root.scale.setScalar(id === 3 ? 1.14 : 1)
  ball(body, f, 0, 0, -0.04, 0.37, 0.385, 0.68)
  ball(body, socks, 0, 0.035, 0.295, 0.36, fluff ? 0.5 : 0.39, 0.35)
  if (shirt) {
    ball(body, outfits[shirt], 0, 0.03, -0.025, 0.399, 0.415, 0.5)
    for (let i = -1; i < 2; i++) box(body, white, 0, 0.441, 0.035 + i * 0.073, 0.19, 0.02, 0.035)
  }
  cyl(body, collar, 0, 0.258, 0.4, 0.385, 0.114)
  ball(body, gold, 0, 0.19, 0.78, 0.093, 0.104, 0.038)
  const legs = [-1, 1, 1, -1].map((x, i) => {
    const leg = group(body, x * 0.217, -0.03, i < 2 ? 0.32 : -0.4)
    ball(leg, i < 2 && shirt ? outfits[shirt] : f, 0, -0.167, 0, 0.14, 0.29, 0.16)
    ball(leg, socks, 0, -0.426, 0.052, 0.149, 0.134, 0.201)
    return leg
  })
  ball(head, f, 0, 0, 0, 0.55, 0.462, 0.451)
  const ears: Obj[] = [],
    eyes: Obj[] = []
  for (let i of [-1, 1]) {
    const ear = group(head, i * 0.342, 0.304, 0)
    ears.push(ear)
    cone(ear, id === 4 ? b : f, 0, 0.097, 0, 0.233, 0.57, 0.162)
    cone(ear, 0xff7c85, 0, 0.109, 0.063, 0.142, 0.35, 0.143)
    for (let j = 0; j < (fluff ? 3 : 1); j++)
      cone(head, f, i * 0.46, -0.1 + j * 0.09, 0, 0.14, 0.25, 0.21).rotation.z = -i * 1.75
    if (a.pattern === 1) {
      for (let j = 0; j < 2; j++)
        cone(head, b, i * 0.48, -0.09 + j * 0.126, 0.158, 0.058, 0.2, 0.102).rotation.z = i * 1.34
      ball(head, b, i * 0.166, 0.348, 0.166, 0.053, 0.097, 0.152).rotation.x = -0.5
    }
    if (a.pattern === 2 || id === 4) ball(head, b, i * 0.195, 0, 0.306, 0.26, 0.25, 0.122)
    const e = group(head, i * 0.204, 0.01, 0.403)
    eyes.push(e)
    e.rotation.y = i * 0.31
    ball(e, ink, 0, 0, 0, 0.122, 0.148, 0.043)
    ball(e, eye, 0, 0, 0.018, 0.104, 0.124, 0.042)
    ball(e, ink, -0.008, 0, 0.048, 0.064, 0.112, 0.027)
    ball(e, -0xffffff, -0.043, 0.063, 0.075, 0.031)
    ball(head, socks, i * 0.098, -0.14, 0.38, 0.146, 0.11, 0.093)
    for (let j = -1; j <= 1; j++)
      box(head, id === 2 ? white : ink, i * 0.394, -0.155 + j * 0.052, 0.407, 0.45, 0.009, 0.011).rotation.z =
        i * j * 0.155
    if (a.shades) {
      const g = group(head, i * 0.224, 0.045, 0.445)
      g.rotation.y = 0.24 * i
      ball(g, ink, 0, 0, 0, 0.222, 0.176, 0.062)
      ball(g, 0x543482, 0, 0, 0.015, 0.194, 0.147, 0.063)
      box(g, -0xff83b0, -0.047, 0.015, 0.078, 0.035, 0.196, 0.01).rotation.z = -0.57
      box(g, ink, 0, 0.125, 0.02, 0.46, 0.057, 0.054)
      box(g, ink, i * 0.212, 0.101, -0.21, 0.04, 0.049, 0.454)
    }
  }
  if (a.shades) box(head, ink, 0, 0.094, 0.474, 0.21, 0.05, 0.04)
  ball(head, 0xff6380, 0, -0.075, 0.476, 0.065, 0.046, 0.032)
  if (a.pattern === 1) ball(head, b, 0, 0.372, 0.16, 0.061, 0.09, 0.185).rotation.x = -0.54
  if (hat === 1) {
    cyl(head, ink, 0, 0.427, 0, 0.42, 0.05)
    cyl(head, ink, 0, 0.592, 0, 0.28, 0.33)
    cyl(head, collar, 0, 0.49, 0, 0.286, 0.08)
  }
  if (hat === 2) {
    ball(head, collar, 0, 0.377, 0, 0.42, 0.207, 0.36)
    ball(head, collar, 0, 0.348, 0.33, 0.36, 0.038, 0.287)
  }
  if (hat === 3) {
    cyl(head, gold, 0, 0.454, 0, 0.308, 0.118)
    for (let j = 0; j < 7; j++)
      cone(head, gold, 0.24 * sin((j * PI * 2) / 7), 0.596, 0.24 * cos((j * PI * 2) / 7), 0.109, 0.219)
  }
  const tail: Obj[] = []
  for (let i = 0; i < 9; i++)
    tail.push(ball(body, i >= 7 ? socks : a.pattern && i % 3 === 1 ? b : f, 0, 0, 0, fluff ? 0.136 : 0.094))
  function tick(t: number, pace: number, phase: number, jump = 0, crouch = false, swipe = 0) {
    body.position.y = 0.585 + sin(t * 3) * 0.014 + Math.abs(sin(phase)) * 0.07 * pace - (crouch ? 0.175 : 0)
    body.rotation.x = -jump * 0.03
    body.scale.y = crouch ? 0.71 : 1
    head.rotation.set(0.06 * sin(t * 2) - 0.055, 0.13 * sin(t * 1.4), 0.045 * sin(t))
    ears.forEach((e, i) => (e.rotation.z = (i ? -0.34 : 0.34) + 0.1 * sin(t * 4 + i)))
    eyes.forEach((e) => (e.scale.y = Math.max(0.06, Math.min(1, Math.abs(sin(t * 1.1)) * 18))))
    legs.forEach(
      (l, i) =>
        (l.rotation.x =
          (i % 2 ? 1 : -1) * sin(phase) * pace * 0.96 +
          (i < 2 ? -1 : 1) * Math.abs(jump) * 0.055 -
          (i === 1 ? swipe * 1.9 : 0)),
    )
    tail.forEach((v, i) => {
      let u = i / 8
      v.position.set(
        0.32 * u * sin(t * 3 - u * 2),
        0.095 + u * (0.79 - pace * 0.49) + 0.095 * sin(4 * u + t * 2) * u,
        -0.61 - 0.52 * u - 0.2 * sin(u * 3) - pace * u * 0.25,
      )
    })
  }
  tick(0, 0, 0)
  return { root, tick, head }
}
export const rides = [
  'Pip',
  'Marlin GT',
  'Bruiser',
  'Milk van',
  'Scooter',
  'K-9 Interceptor',
  'Barracuda',
  'Skimmer',
]
export const paints = [0x12daca, 0xff3769, 0xffac20, 0xd9f0ff, 0x9737df, 0x234089, 0x7eff80]
export function vehicle(p: Obj, type: number, paint: number) {
  const o = group(p),
    shell = group(o),
    bike = type === 4,
    boat = type > 5,
    van = type === 3,
    patrol = type === 5
  const w = bike ? 0.72 : van ? 2.35 : 2.15,
    len = [3.4, 4.55, 4.3, 4.9, 2.6, 4.4, 4.9, 4.4][type],
    hi = van ? 1.2 : type === 1 ? 0.54 : 0.74
  const wheels: Obj[] = []
  const body = box(shell, paint, 0, 0.65, 0, w, 0.61, len)
  box(shell, ink, 0, 0.39, 0, w + 0.05, 0.16, len + 0.04)
  if (!bike && !boat) {
    box(shell, patrol ? white : paint, 0, 0.93, 0, w - 0.09, 0.13, len - 0.1)
    box(shell, 0x20325b, 0, 1 + hi * 0.47, -0.2, w - 0.32, hi, len * 0.53)
    box(shell, paint, 0, 1 + hi, -0.23, w - 0.25, 0.1, len * 0.54)
    for (let s of [-1, 1]) {
      box(shell, paint, s * (w * 0.5 - 0.15), 1.25, -0.12, 0.08, hi * 0.85, 0.11)
      box(shell, ink, s * (w * 0.5 + 0.065), 1.08, 0.78, 0.245, 0.134, 0.187)
      box(shell, 0x609bb2, s * (w * 0.5 - 0.155), 1.28, 0.402, 0.014, hi * 0.47, 0.643)
      if (van) box(shell, paint, s * 1.02, 1.45, -1, 0.27, 1.3, 2.7)
    }
    if (type === 1 || type === 2)
      for (let s of [-1, 1]) {
        box(shell, ink, s * 0.23, 1.002, 1.6, 0.27, 0.021, 1.26)
        box(shell, ink, s * 0.23, hi + 1.06, -0.23, 0.27, 0.02, len * 0.54)
      }
    if (type === 1) box(shell, ink, 0, 1.207, -2, 2.22, 0.093, 0.31)
  } else if (bike) {
    box(shell, ink, 0, 1, -0.24, w, 0.2, 1.54)
    box(shell, ink, 0, 1.42, 0.79, 1.22, 0.09, 0.15)
  } else {
    box(shell, ink, 0, 1.13, 0.65, w, 0.52, 0.12)
    box(shell, white, 0, 1, -0.45, w - 0.34, 0.32, 0.7)
    if (type === 7) cyl(shell, ink, 0, 1.7, -1.83, 1, 0.32).rotation.x = PI / 2
  }
  for (let s of [-1, 1]) {
    for (let i of bike ? [0] : [-1, 1]) {
      if (!boat) {
        let tire = group(o, i * w * 0.454, 0.411, s * len * 0.328)
        cyl(tire, ink, 0, 0, 0, 0.41, 0.34).rotation.z = PI / 2
        cyl(tire, 0xaaaac0, 0, 0, 0, 0.262, 0.356).rotation.z = PI / 2
        box(tire, ink, 0, 0, 0, 0.37, 0.104, 0.407)
        wheels.push(tire)
      }
      box(
        shell,
        s === 1 ? -0xfffaad : -0xff2548,
        i * w * 0.334,
        0.756,
        s * (len * 0.5 + 0.014),
        w * 0.214,
        0.185,
        0.054,
      )
    }
  }
  box(shell, white, 0, 0.564, -len * 0.5 - 0.022, 0.525, 0.2, 0.035)
  const lights = patrol
    ? [-1, 1].map((s) => box(shell, s === 1 ? -0xff1748 : -0x268cff, s * 0.4, 1.93, 0, 0.74, 0.21, 0.45))
    : []
  shadow(o, w * 0.68, len * 0.59)
  return { root: o, shell, body, wheels, lights }
}
