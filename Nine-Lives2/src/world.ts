import { details } from './street'
import * as T from 'three'
import { PI, cos, sin, box, ball, cyl, group, ink, white, Obj } from './models'
import { X, Z, centers, trees, rng, clamp, landmarks, tokens } from './map'
export const palette = [0xff8066, 0x73d7cb, 0xffcb64, 0xff93b1, 0xb197f7, 0xfef0be, 0x669fc8]
const glow = [-0xff4587, -0x43ffe2, -0xffe07c]
const labels = new Map<string, T.MeshBasicMaterial>()
export function sign(p: Obj, text: string, x: number, y: number, z: number, color: string, size: number) {
  const key = text + color
  if (!labels.has(key)) {
    const c = document.createElement('canvas')
    c.width = 512
    c.height = 112
    const g = c.getContext('2d')!
    g.fillStyle = '#201538'
    g.fillRect(0, 0, 512, 112)
    g.strokeStyle = color
    g.lineWidth = 6
    g.strokeRect(7, 7, 498, 98)
    g.fillStyle = g.shadowColor = color
    g.shadowBlur = 13
    g.font = 'italic 900 65px Arial'
    g.textAlign = 'center'
    g.fillText(text.toUpperCase(), 256, 79, 474)
    const map = new T.CanvasTexture(c)
    map.colorSpace = T.SRGBColorSpace
    labels.set(key, new T.MeshBasicMaterial({ map }))
  }
  const o = new T.Mesh(new T.PlaneGeometry(size, (size * 112) / 512), labels.get(key))
  p.add(o)
  o.position.set(x, y, z)
  return o
}
// Batch opaque architecture into spatial clusters. One material per lighting mode.
function batch(parent: Obj, g: T.Group) {
  let sets = new Map<string, T.Mesh[]>()
  const chunks: T.InstancedMesh[] = []
  g.updateMatrixWorld()
  g.traverse((o) => {
    if (!(o instanceof T.Mesh)) return
    const k = [
      o.geometry.id,
      o.material.type,
      Math.floor(o.matrixWorld.elements[12] / 48),
      Math.floor(o.matrixWorld.elements[14] / 48),
    ].join()
    if (!sets.has(k)) sets.set(k, [])
    sets.get(k)!.push(o)
  })
  for (const list of sets.values()) {
    const m = list[0],
      b = new T.InstancedMesh(
        m.geometry,
        m.material instanceof T.MeshBasicMaterial
          ? new T.MeshBasicMaterial()
          : new T.MeshLambertMaterial({ flatShading: true }),
        list.length,
      )
    list.forEach((o, i) => {
      b.setMatrixAt(i, o.matrixWorld)
      b.setColorAt(i, (o.material as T.MeshLambertMaterial).color)
    })
    parent.add(b)
    b.computeBoundingSphere()
    chunks.push(b)
  }
  return chunks
}
export function city(scene: T.Scene) {
  const g = new T.Group(),
    r = rng(462),
    sky = new T.HemisphereLight(0xffedfb, 0xffaeaa, 1.9),
    sun = new T.DirectionalLight(0xffe7bf, 2)
  scene.add(sun, sky)
  const dome = new T.Mesh(
    new T.SphereGeometry(450, 32, 24),
    new T.ShaderMaterial({
      side: T.BackSide,
      depthWrite: false,
      uniforms: {
        high: { value: new T.Color() },
        low: { value: new T.Color() },
        light: { value: new T.Vector3() },
        daylight: { value: 1 },
      },
      vertexShader:
        'varying vec3 v; void main(){v=position;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
      fragmentShader: `varying vec3 v;uniform vec3 high,low,light;uniform float daylight;void main(){
 vec3 d=normalize(v);float h=clamp(d.y*1.8,0.,1.); float a=distance(d,light);
 vec3 c=mix(low,high,pow(h,.73))+mix(vec3(.04,.07,.24),vec3(.9,.38,.09),daylight)*max(0.,1.-a*1.9);
 if(a<.06+.067*daylight)c=mix(vec3(.55,.8,1.),vec3(1.,.94,.5),daylight);
 if(daylight<.3&&d.y>.12){
 vec2 cell=floor(d.xy*340.);
 if(fract(sin(dot(cell,vec2(127.1,311.7)))*43758.5453)>.998)c+=vec3(.38)*(1.-daylight*3.);
 }
 gl_FragColor=vec4(c,1.);
 #include <colorspace_fragment>
 }`,
    }),
  )
  scene.add(dome)
  const fog = new T.FogExp2(0xffbaa3, 0.009)
  scene.fog = fog
  box(g, 0x27b9c6, 0, -0.56, 0, 900, 0.6, 900)
  box(g, 0xfada91, 0, -0.265, 0, X * 2 + 30, 0.44, Z * 2 + 30)
  box(g, 0x59577c, 0, -0.1, 0, X * 2 + 13, 0.19, Z * 2 + 13)
  for (let i = 0; i < 500; i++)
    box(g, -0x83ebdc, (r() - 0.5) * 620, -0.225, (r() - 0.5) * 550, 1 + r() * 6, 0.02, 0.19)
  const trafficLights: T.Mesh[][] = []
  for (let x = -X; x <= X; x += 48)
    for (let z = -Z; z <= Z; z += 48) {
      for (let dir = 0; dir < 2; dir++) {
        const o = group(g, x, 0, z)
        o.rotation.y = (dir * PI) / 2
        if (dir ? x === X : z === Z) continue
        for (let i = 0; i < 7; i++) box(o, 0xffcf76, 0, 0.004, 9 + i * 5, 0.145, 0.012, 2.6)
        for (let s of [-1, 1]) {
          box(o, 0xf2cdc6, s * 5.55, 0.004, 24, 0.115, 0.012, 34)
          for (let j = -3; j <= 3; j++)
            box(o, 0xf4e4cc, j * 1.4, 0.004, s === 1 ? 6.6 : 41.4, 0.72, 0.012, 1.72)
        }
      }
      if (Math.abs(x) < X && Math.abs(z) < Z) {
        const lights = []
        for (let i = 0; i < 2; i++) {
          const a = i ? 1 : -1
          box(g, ink, x + a * 6.4, 2.1, z + 6.35, 0.18, 4.2, 0.18)
          box(g, ink, x + a * 6.4, 3.9, z + 6.35, 0.66, 1.44, 0.66)
          lights.push(ball(scene, -0xff3a55, x + a * 6.4, 3.92, z + 6.35, 0.389, 0.29, 0.39))
        }
        trafficLights.push(lights)
      }
    }
  for (const { x, z, h, w, d, zone, i } of centers) {
    let style = Math.floor(r() * 7),
      paint = palette[style],
      neon = glow[style % 3],
      isShop = i >= 0
    const o = group(g, x, 0, z)
    box(o, zone === 3 ? 0x70b676 : 0xdcb7b4, 0, 0.018, 0, 36, 0.096, 36)
    box(o, 0xb3919c, 0, 0.058, 0, w + 1.6, 0.04, d + 1.6)
    for (let side of [-1, 1])
      for (let j = -16; j < 18; j += 4)
        box(o, (side * (j + 17)) % 3 === 0 ? white : 0xff6266, side * 17.87, 0.092, j, 0.23, 0.15, 3.9)
    if (isShop) {
      box(o, paint, 0, h / 2, 4, w, h, 19)
      for (let a of [-1, 1]) box(o, paint, a * 9, h / 2, -9.5, 9, h, 8)
      box(o, paint, 0, h / 2 + 1.95, -9.5, w, h - 3.9, 8)
      box(o, ink, 0, 0.12, -9.5, 9, 0.14, 8)
      for (let j = 0; j < 4; j++) {
        box(o, 0xb83f5c, -3 + j * 2, 0.61, -6.8, 1.2, 1, 1.2)
        box(o, -0xffcd51, -3 + j * 2, 1.17, -6.8, 1.2, 0.12, 1.2)
      }
      sign(scene, landmarks[i][0], x, 2.6, z - 5.59, '#fff59b', 7.5).rotation.y = PI
    } else box(o, paint, 0, h / 2, 0, w, h, d)
    box(o, 0xffedcd, 0, h - 0.13, 0, w + 0.64, 0.4, d + 0.64)
    box(o, neon, 0, h - 0.43, 0, w + 0.69, 0.138, d + 0.69)
    box(o, 0x655774, 0, h + 0.09, 0, w - 0.47, 0.19, d - 0.47)
    for (let j = 0; j < 3; j++) box(o, 0xbba8b6, r() * 10 - 5, h + 0.55, r() * 10 - 5, 3, 0.93, 2.2)
    if (zone === 1) {
      box(o, paint, 1, h + 1, 0, 12, 2, 14)
      cyl(o, ink, 2, h + 4, 1, 0.13, 7)
      ball(o, -0xff3155, 2, h + 7.5, 1, 0.32)
    }
    for (let j = 0; j < 4; j++) {
      let f = group(o)
      f.rotation.y = (PI * j) / 2
      for (let k = 0; k < Math.floor(h / 3.6); k++) {
        const height = 2 + k * 3.6,
          split = isShop && j === 2 && k === 0
        for (let s of [-1, 1]) {
          const span = split ? 4.12 : w / 4 - 0.65,
            offset = split ? 9 : w / 4
          box(f, 0x34355b, s * offset, height, w / 2 + 0.035, span * 1.88, 2.42, 0.14)
          box(f, 0x4295a9, s * offset, height + 0.465, w / 2 + 0.113, span * 1.88, 1.24, 0.022)
          for (let n of [-1, 0, 1])
            box(f, paint, s * offset + n * span * 0.56, height, w / 2 + 0.16, 0.18, 2.54, 0.22)
          if (r() < 0.37)
            box(f, -0xffca82, s * offset + span * 0.28, height, w / 2 + 0.155, span * 0.45, 2.23, 0.07)
        }
        if (k > 0 && zone !== 1) box(f, white, 0, height - 1.24, w / 2 + 0.22, w, 0.15, 0.68)
      }
      if (h > 4) {
        box(f, neon, 0, 3.62, w / 2 + 0.28, w, 0.14, 0.27)
        if (isShop || j % 2 === 0)
          for (let n = 0; n < 12; n++)
            box(
              f,
              n % 2 ? white : 0xf44c6c,
              ((n - 5.5) * w) / 12,
              3.33,
              w / 2 + 0.67,
              w / 12,
              0.22,
              1.43,
            ).rotation.x = 0.29
      }
      if ((isShop && j === 2) || (!isShop && j === 0 && r() < 0.4)) {
        let label =
          i >= 0
            ? landmarks[i][0]
            : ['The Poodle', 'Mews', 'Sardines', 'Naps', 'Scratch', 'Hot Dog', 'Bad Kitty'][style]
        const s = sign(
          scene,
          label,
          x + sin(f.rotation.y) * (w / 2 + 0.52),
          Math.min(h - 0.56, 4.88),
          z + cos(f.rotation.y) * (w / 2 + 0.52),
          ['#ff659e', '#76ffed', '#ffec85'][style % 3],
          10,
        )
        s.rotation.y = f.rotation.y
      }
    }
    if (zone === 2) {
      box(o, 0xe58c2d, 0, 11, 0, 1, 22, 1)
      box(o, 0xffb230, 2, 21, 0, 32, 1, 1)
      box(o, ink, 14, 16, 0, 0.1, 10, 0.1)
      for (let j = 0; j < 5; j++) box(o, palette[j], -8 + j * 4, h + 1.48, 0, 3.85, 2.94, 7)
    }
    if (zone === 0) box(o, 0x42dce3, 0, h + 0.21, 0, 15, 0.2, 10)
    if (zone === 5) {
      for (let j = 0; j < 5; j++)
        box(o, neon, -12, h * 0.52, 13.68 + j * 0.04, 0.21, h * 0.9, 0.28).position.x += j * 0.51
    }
  }

  for (const t of trees) {
    const p = group(g, t.x, 0, t.z),
      h = 5 + r() * 5
    cyl(p, 0x804153, 0, h * 0.5, 0, 0.2, h)
    for (let j = 0; j < 8; j++) {
      const a = group(p, 0, h, 0)
      a.rotation.y = (j * PI) / 4
      const c = [0x168d83, 0x09ac89, 0x50c462][j % 3]
      box(a, c, 0, 0.2, 1, 0.86, 0.19, 2.35).rotation.x = -0.22
      box(a, c, 0, 0.15, 2.81, 0.69, 0.14, 1.75).rotation.x = 0.37
      box(a, c, 0, -0.49, 3.81, 0.39, 0.13, 0.91).rotation.x = 0.87
    }
  }
  const reflection = details(g, scene),
    chunks = batch(scene, g)
  const signs = scene.children.filter(
    (o) =>
      o instanceof T.Mesh &&
      o.geometry.type === 'PlaneGeometry' &&
      o !== dome &&
      !(o instanceof T.InstancedMesh),
  )
  const chips = tokens.map((p) => {
    const o = group(scene, p.x, 1, p.z)
    cyl(o, -0xffcf35, 0, 0, 0, 0.54, 0.14).rotation.x = PI / 2
    for (let s of [-1, 1]) {
      ball(o, ink, 0, -0.097, 0.082 * s, 0.24, 0.17, 0.046)
      for (let j = -1; j <= 1; j++)
        ball(o, ink, j * 0.186, 0.14 - j * j * 0.077, 0.083 * s, 0.077, 0.09, 0.04)
    }
    return o
  })
  const drops = new Float32Array(1300 * 3)
  for (let i = 0; i < drops.length; i++) drops[i] = (r() - 0.5) * 48
  const rain = new T.Points(
    new T.BufferGeometry().setAttribute('position', new T.BufferAttribute(drops, 3)),
    new T.PointsMaterial({ size: 0.08, color: 0xa6e9ff }),
  )
  scene.add(rain)
  const hi = new T.Color(),
    lo = new T.Color()
  function update(time: number, camera: T.Camera, range: number) {
    const angle = (time / 1440) * 2 * PI,
      day = clamp(-cos(angle) * 1.8 + 0.45, 0, 1),
      weather = Math.floor(time / 120) % 6
    const view = range * (weather === 2 ? 62 : 149)
    for (const chunk of chunks) {
      const bound = chunk.boundingSphere!
      chunk.visible = camera.position.distanceToSquared(bound.center) < (view + bound.radius) ** 2
    }
    for (const sign of signs)
      sign.visible = camera.position.distanceToSquared(sign.position) < (view * 0.74) ** 2
    const u = dome.material.uniforms
    u.high.value.set(0x271552).lerp(hi.set(0x48befe), day)
    u.low.value
      .set(0x482965)
      .lerp(lo.set(0xff8da2), Math.min(1, day * 2))
      .lerp(hi.set(0xffbf96), day)
    u.daylight.value = Math.min(1, day * 2)
    fog.color.copy(u.low.value)
    fog.density = (weather === 2 ? 0.025 : 0.0085) / range
    dome.position.copy(camera.position)
    sun.position.set(sin(angle) * 0.33, Math.abs(cos(angle)) + 0.22, -1).normalize()
    u.light.value.copy(sun.position)
    sky.intensity = 1.36 + day * 1.02
    sky.color.set(0xc8c4ff).lerp(hi.set(0xffe9fa), day)
    sun.intensity = 0.73 + day * 1.58
    reflection.opacity = weather === 1 || weather === 4 ? 0.64 : 0.26 * (1 - day)
    rain.visible = weather === 1 || weather === 4
    rain.position.copy(camera.position)
    rain.position.y += 24 - ((time * 23) % 48)
    trafficLights.forEach((pair) =>
      pair.forEach((m, j) => (m.material = signal[(Math.floor(time / 7) + j) % 2])),
    )
    chips.forEach((o, i) => {
      o.children.forEach((c) => (c.visible = camera.position.distanceToSquared(o.position) < 5900))
      o.rotation.y = time * 2 + i
      o.position.y = 1 + 0.19 * sin(time * 3 + i)
    })
    return ['Clear', 'Rain', 'Fog', 'Clear', 'Showers', 'Clear'][weather]
  }
  const signal = [new T.MeshBasicMaterial({ color: 0x36ffab }), new T.MeshBasicMaterial({ color: 0xff3048 })]
  return { update, chips }
}
