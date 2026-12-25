import * as T from 'three'
import { Obj, PI, ink, white, group, ball, box, cone, cyl, shadow, cos, sin, paints } from './models'
import { dist, Point, ray, wall, clamp, centers, X, Z, rng } from './map'
import { Car, Player, move, turn } from './physics'
import { Input } from './input'
import { options } from './profile'
import { fx } from './audio'
import { Effects } from './effects'
const r = rng(871)
export class Citizen {
  node: T.Group
  stars: T.Group
  legs: T.Mesh[] = []
  fear = 0
  hit = 0
  hp = 3
  stun = 0
  attack = 0
  target: Point
  paid = false
  constructor(
    scene: Obj,
    public x: number,
    public z: number,
    public kind = 0,
    public boss = false,
  ) {
    this.target = { x, z }
    const g = (this.node = group(scene, x, 0.1, z)),
      cop = kind === 1,
      f = kind ? 0xc07646 : paints[Math.floor(r() * 5)],
      coat = cop ? 0x293c83 : kind ? 0x9c2357 : [0xe03966, 0x42dcb1, 0xffbd23, 0x7852aa][Math.floor(r() * 4)]
    this.stars = group(g, 0, 2, 0)
    this.stars.visible = false
    for (let j = 0; j < 3; j++)
      ball(
        this.stars,
        -0xffdd32,
        0.5 * cos((j * PI * 2) / 3),
        0,
        0.5 * sin((j * PI * 2) / 3),
        0.09,
        0.145,
        0.09,
      )
    if (kind) {
      cone(g, kind === 1 ? -0x709aff : -0xff2852, 0, 2.07, 0, 0.165, 0.32).rotation.z = PI
    }
    this.hp = boss ? 11 : kind ? 4 : 2
    if (boss) g.scale.setScalar(1.56)
    shadow(g, 0.45, 0.39)
    ball(g, coat, 0, 0.66, 0, 0.326, 0.429, 0.245)
    ball(g, f, 0, 1.215, 0, 0.412, 0.382, 0.38)
    for (let s of [-1, 1]) {
      if (kind) ball(g, ink, s * 0.36, 1.24, 0, 0.126, 0.33, 0.138)
      else cone(g, f, s * 0.247, 1.537, 0, 0.175, 0.331)
      ball(g, ink, s * 0.14, 1.246, 0.334, 0.057, 0.074, 0.045)
      this.legs.push(box(g, ink, s * 0.127, 0.212, 0, 0.171, 0.404, 0.197))
      ball(g, f, s * 0.327, 0.639, 0, 0.099, 0.25, 0.108)
    }
    ball(g, white, 0, 1.113, 0.344, 0.157, 0.118, 0.126)
    ball(g, ink, 0, 1.157, 0.453, 0.066)
    if (cop || boss) {
      cyl(g, coat, 0, 1.55, 0, 0.41, 0.18)
      box(g, ink, 0, 1.48, 0.33, 0.58, 0.048, 0.36)
      ball(g, -0xffdb29, 0, 1.56, 0.404, 0.077)
    }
  }
}
type Prop = Point & { o: Obj; down: number; crate: boolean }
export class Life {
  people: Citizen[] = []
  cars: Car[] = []
  props: Prop[] = []
  heat = 0
  alert = 0
  seen = false
  spawn = 0
  grace = 0
  weapon = 0
  reload = 0
  combo = 0
  fighting = false
  storm = 0
  hiding = false
  shots: { o: T.Mesh; ttl: number; vx: number; vz: number; kind: number }[] = []
  effects: Effects
  interceptor?: Car
  blockade?: Car
  heli: T.Group
  rotor: T.Mesh
  constructor(
    public scene: Obj,
    public hero: Player,
    public note: (s: string) => void,
  ) {
    this.effects = new Effects(scene)
    const { p } = hero
    for (let i = 0; i < 58; i++) {
      const c = centers[Math.floor(r() * 48)]
      this.people.push(new Citizen(scene, c.x + 16, c.z + r() * 26 - 13))
    }
    for (let [x, z] of [
      [-18, 56],
      [-31, 88],
      [31, 57],
      [10, 66],
      [41, 71],
      [39, 63],
      [0, 54],
    ])
      this.people.push(new Citizen(scene, x, z))
    const park = (id: number, x: number, z: number, yaw = 0) => this.cars.push(new Car(scene, id, x, z, yaw))
    park(1, -5, 84)
    park(0, -44, 79)
    park(4, -33, 91, PI / 2)
    park(2, 43, 69)
    park(5, 53, -22)
    for (let i = 0; i < 18; i++) park(i % 5, -144 + 48 * (i % 7) + 5, -120 + 48 * (i % 6), i % 2 ? PI : 0)
    for (let i = 0; i < 6; i++) park(6 + (i % 2), i % 2 ? 204 : -204, -120 + i * 48)
    for (let i = 0; i < 24; i++) {
      let v = i % 2,
        side = i % 4 < 2 ? 1 : -1,
        k = ((i % 6) - 3) * 48 + 48
      const car = new Car(
        scene,
        i % 5,
        v ? k + side * 2.6 : Math.floor(i / 6) * 83 - 132,
        v ? Math.floor(i / 6) * 68 - 115 : k + side * 2.6,
        v ? (side === 1 ? 0 : PI) : side === 1 ? PI / 2 : -PI / 2,
        i,
      )
      car.ai = true
      this.cars.push(car)
    }
    if (p.car >= 0) {
      hero.car = new Car(scene, p.car, p.x, p.z, 0, p.paint)
      this.cars.push(hero.car)
    }
    for (let i = 0; i < 48; i++) {
      const c = centers[i],
        x = c.x - 8,
        z = c.z - 16
      const o = group(scene, x, 0.14, z)
      cyl(o, 0x366575, 0, 0.56, 0, 0.44, 1.1)
      cyl(o, ink, 0, 1.12, 0, 0.49, 0.12)
      this.props.push({ x, z, o, down: 0, crate: false })
    }
    for (const [x, z] of [
      [30, 56],
      [-26, 57],
      [18, 57],
      [23, 87],
      [72, 57],
      [120, 8],
      [159, -39],
      [-72, 57],
      [-120, -87],
    ]) {
      const o = group(scene, x, 0.12, z)
      box(o, 0xd79042, 0, 0.55, 0, 1.18, 1.1, 1.18)
      for (const a of [-1, 1]) box(o, 0xffca67, a * 0.36, 0.55, 0, 0.105, 1.14, 1.21)
      this.props.push({ x, z, o, down: 0, crate: true })
    }
    this.heli = group(scene)
    ball(this.heli, ink, 0, 0, 0, 1.35, 1.13, 2)
    box(this.heli, ink, 0, 0.2, -2.8, 0.38, 0.38, 4)
    this.rotor = box(this.heli, white, 0, 1.28, 0, 7, 0.075, 0.19)
  }
  nearCar() {
    return this.cars
      .filter((c) => dist(c, this.hero.p) < 4.4)
      .sort((a, b) => dist(a, this.hero.p) - dist(b, this.hero.p))[0]
  }
  nearPerson() {
    return this.people.find((n) => n.kind === 0 && dist(n, this.hero.p) < 3.4 && n.hp > 0)
  }
  crime(n = 1, force = false) {
    const { p, boost } = this.hero
    if (
      !force &&
      ((boost > 0 && p.look.id === 2) ||
        !this.people.some((o) => o.hp > 0 && dist(p, o) < 25 && ray(p, o, 1) === 1))
    )
      return
    this.heat = Math.min(5, this.heat + n)
    this.alert = 6 + this.heat * 1.4
    this.spawn = Math.min(this.spawn, 1)
  }
  escape() {
    if (this.heat) {
      this.hero.p.escapes++
      this.note('Lost the patrol  •  All clear')
    }
    this.heat = 0
    this.alert = 0
    for (const car of [this.interceptor, this.blockade])
      if (car && car !== this.hero.car) {
        this.scene.remove(car.model.root)
        this.cars = this.cars.filter((c) => c !== car)
      }
    this.interceptor = this.blockade = undefined
    this.people = this.people.filter((o) => {
      if (o.kind === 1) this.scene.remove(o.node)
      return o.kind !== 1
    })
  }
  interactCar() {
    const h = this.hero,
      { p, car } = h
    if (car) {
      let spot: Point | undefined
      for (let angle = 0; angle < 7; angle++) {
        const a = (angle * PI) / 4 + car.yaw
        let q = { x: p.x + cos(a) * 2.5, z: p.z + sin(a) * 2.5 }
        if (!wall(q, 0, 0.4) && Math.abs(q.x) < X + 11 && Math.abs(q.z) < Z + 11) {
          spot = q
          break
        }
      }
      if (!spot && car.type > 5) spot = { x: clamp(p.x, -X - 6, X + 6), z: clamp(p.z, -Z - 6, Z + 6) }
      if (!spot) return
      Object.assign(p, spot)
      p.car = -1
      car.speed = car.vx = car.vz = 0
      h.car = undefined
      h.vy = 0
    } else {
      const c = this.nearCar()
      if (!c || p.y > 2.5) {
        this.note('Get closer to a vehicle')
        return
      }
      if (c === this.interceptor) this.interceptor = undefined
      if (c === this.blockade) this.blockade = undefined
      if (!c.stolen) {
        this.crime(c.type === 5 ? 3 : 1)
        p.stolen++
        c.stolen = true
      }
      h.car = c
      c.ai = false
      p.car = c.type
      h.yaw = c.yaw
      h.pitch = 0.24
      this.hiding = false
      this.note('WASD drive   •   Space drift   •   F exit')
    }
  }
  spawnFight(g: Point, boss: boolean) {
    for (let i = 0; i < (boss ? 4 : 3); i++) {
      const a = { x: g.x + i * 2 - 2, z: g.z - 2 }
      this.people.push(new Citizen(this.scene, a.x, a.z, 2, boss && i === 1))
    }
    this.fighting = true
  }
  clearFight() {
    this.people = this.people.filter((n) => {
      if (n.kind === 2) this.scene.remove(n.node)
      return n.kind !== 2
    })
    this.fighting = false
  }
  punch(n: Citizen, dmg: number) {
    if (!n.kind) this.crime()
    this.effects.burst(n, 0xff656a, 7)
    n.hp -= dmg
    n.hit = 0.35
    n.stun = 0.64
    if (n.hp <= 0) {
      n.stun = 9
      this.hero.p.cash += n.kind ? 8 : 1
    }
    this.hero.p.skills[3] = Math.min(100, this.hero.p.skills[3] + 0.6)
  }
  breakProp(o: Prop) {
    this.effects.burst(o, 0xff983d, 14)
    o.down = 20
    this.hero.p.damage += 45
    this.hero.p.cash += 6
    this.crime()
    fx('hit')
  }
  action(i: Input) {
    const h = this.hero,
      { p } = h
    if (i.tap('Meow') || i.tap('Horn')) {
      fx('meow', h.car ? 0.6 : 1)
      const n = this.nearPerson()
      if (n && !n.paid) {
        n.paid = true
        p.cash += 12
        p.skills[4] = Math.min(100, p.skills[4] + 2)
        this.note('“Aww. Take my lunch money.”   +$12')
      }
    }
    if (i.tap('Special') && h.cool <= 0) {
      h.cool = 22
      h.boost = 6
      fx('meow', 0.8)
      if (p.look.id === 1) {
        this.alert = 1
        for (const n of this.people) n.stun = 5
      }
      if (p.look.id === 3 || p.look.id === 4)
        this.people
          .filter((n) => dist(n, p) < 13)
          .forEach((n) => {
            if (p.look.id === 3) this.punch(n, 4)
            n.stun = 6
          })
    }
    if (h.car || this.reload > 0 || (!i.get('Attack') && !i.tap('Attack'))) return
    this.hiding = false
    const w = this.weapon
    if (w && p.ammo[w] <= 0) {
      this.weapon = 0
      this.note('Out of ammo  •  Claws ready')
      return
    }
    h.swipe = 1
    this.reload = w === 3 ? 0.9 : 0.32
    fx('hit', w ? 1.25 : 1)
    let target = this.people
      .filter(
        (n) =>
          n.hp > 0 &&
          dist(n, p) < (w ? 26 : 3.2) &&
          ray(n, p, 1) >= 1 &&
          (dist(p, n) < 3.2 || (n.x - p.x) * sin(h.yaw) - (n.z - p.z) * cos(h.yaw) > dist(n, p) * 0.75),
      )
      .sort((a, b) => b.kind - a.kind || dist(a, p) - dist(b, p))[0]
    if (!w) {
      this.combo = (this.combo + 1) % 3
      if (target && p.y < 2.5)
        this.punch(
          target,
          i.get('Crouch') ? 6 : 1 + (p.look.id === 3 ? 1 : 0) + (this.combo ? 0 : 1) + p.skills[3] / 100,
        )
      this.props.filter((o) => !o.down && dist(o, p) < 2.8).forEach((o) => this.breakProp(o))
      if (!h.grounded) {
        h.vx = sin(h.face) * 18
        h.vz = -cos(h.face) * 18
        h.vy = -5
      }
    } else {
      p.ammo[w]--
      const a = target ? Math.atan2(target.x - p.x, p.z - target.z) : h.yaw
      const o = ball(
        this.scene,
        [-1, -0xffac4a, -0xff3981, -0x36ffff, -0xff3232, -0x45ff9c, -0xffdd41][w],
        p.x,
        p.y + 1,
        p.z,
        w === 4 ? 0.075 : 0.23,
      )
      this.shots.push({ o, kind: w, ttl: 1.22, vx: sin(a) * 26, vz: -cos(a) * 26 })
    }
  }
  step(dt: number, i: Input) {
    const h = this.hero,
      { p } = h
    this.effects.update(dt)
    this.reload -= dt
    this.grace -= dt
    this.spawn -= dt
    this.action(i)
    if (i.moveX || i.moveZ || i.tap('Jump')) this.hiding = false
    const invisible = this.hiding || (h.boost > 0 && [1, 2].includes(p.look.id))
    if (this.hiding) h.model.root.visible = false
    this.shots = this.shots.filter((s) => {
      const o = s.o.position
      o.x += s.vx * dt
      o.z += s.vz * dt
      s.ttl -= dt
      const n = this.people.find((n) => n.hp > 0 && dist(n, o) < 1)
      const prop = this.props.find((t) => !t.down && dist(o, t) < 1)
      if (n || prop || wall(o, o.y) || s.ttl <= 0) {
        this.effects.burst(o, 0xff678c, s.kind === 3 ? 25 : 8)
        if (prop) this.breakProp(prop)
        if (s.kind === 2 || s.kind === 3) {
          for (const q of this.people) if (q.hp > 0 && dist(q, o) < 5) this.punch(q, s.kind === 2 ? 3 : 6)
          h.shake = 0.14
        } else if (n) {
          if (s.kind === 4) n.stun = 8
          else this.punch(n, s.kind === 5 ? 4 : 2)
        }
        this.scene.remove(s.o)
        return false
      }
      return true
    })
    for (let o of this.props) {
      o.down = Math.max(0, o.down - dt)
      o.o.rotation.x = o.down ? 1.42 : 0
      if (!o.down && h.car && dist(p, o) < 1.85) this.breakProp(o)
    }
    for (let c of this.cars) {
      if (c === h.car) {
        c.model.root.visible = true
        continue
      }
      c.model.root.visible = dist(p, c) < 93
      if (c.ai) {
        const dx = Math.round(sin(c.yaw)),
          dz = -Math.round(cos(c.yaw)),
          a = dx ? c.x * dx : c.z * dz
        const gap = Math.ceil(a / 48) * 48 - a
        const red = Math.floor(p.time / 7) % 2 === (dx ? 0 : 1)
        let stop =
          (red && gap > 6.8 && gap < 10) ||
          this.cars.some((t) => t !== c && dist(t, { x: c.x + dx * 4, z: c.z + dz * 4 }) < 2.5)
        if (dist(p, { x: c.x + dx * 4, z: c.z + dz * 4 }) < 2.4) stop = true
        c.speed += ((stop ? 0 : 10) - c.speed) * Math.min(1, dt * 7)
        c.x += dx * c.speed * dt
        c.z += dz * c.speed * dt
        if (Math.abs(c.x) > X + 3) c.x = -dx * X
        if (Math.abs(c.z) > Z + 3) c.z = -dz * Z
        if (c.model.root.visible) c.sync(dt)
      }
      if (h.car && dist(p, c) < 2.05 && Math.abs(h.car.speed) > 7) {
        h.car.speed *= -0.36
        h.car.vx = h.car.vz = 0
        h.shake = 0.21
        fx('hit')
        this.crime()
      }
    }
    this.seen = false
    if (this.heat >= 2 && h.car) {
      // Intercept on the closest street, with an escape lane around the blockade.
      const vertical = Math.abs(cos(h.car.yaw)) > 0.7
      const road = (d: number) => {
        const side = vertical ? Math.sign(cos(h.car!.yaw)) : Math.sign(sin(h.car!.yaw))
        return vertical
          ? { x: Math.round(p.x / 48) * 48, z: clamp(p.z - d * side, -Z, Z) }
          : { x: clamp(p.x + d * side, -X, X), z: Math.round(p.z / 48) * 48 }
      }
      if (!this.interceptor || this.interceptor === h.car) {
        const q = road(-20)
        this.interceptor = new Car(this.scene, 5, q.x, q.z, h.car.yaw)
        this.cars.push(this.interceptor)
      }
      const c = this.interceptor,
        d = dist(c, p)
      if (d < 26 && ray(c, p, 1) === 1 && !invisible) this.seen = true
      c.yaw = turn(c.yaw, Math.atan2(p.x - c.x, c.z - p.z), dt * 4.5)
      c.speed = Math.min(14 + this.heat * 2, Math.max(0, d - 2.4) * 3)
      move(c, sin(c.yaw) * dt * c.speed, -cos(c.yaw) * dt * c.speed, 0, 1.38)
      c.sync(dt)
      if (this.heat >= 3 && !this.blockade) {
        const q = road(52)
        this.blockade = new Car(this.scene, 5, q.x, q.z, h.car.yaw + PI / 2)
        this.cars.push(this.blockade)
      }
      this.blockade?.sync(dt)
    }
    this.heli.visible = this.heat === 5
    this.heli.position.set(p.x + sin(p.play) * 9, p.y + 12, p.z + cos(p.play) * 9)
    this.rotor.rotation.y += dt * 29
    if (
      this.heat &&
      this.spawn <= 0 &&
      this.people.filter((n) => n.kind === 1 && n.hp > 0 && dist(n, p) < 50).length < this.heat + 1
    ) {
      let a = r() * PI * 2,
        q = { x: p.x + sin(a) * 14, z: p.z + cos(a) * 14 }
      if (!wall(q, 0) && Math.abs(q.x) < 200 && Math.abs(q.z) < 151) {
        this.people.push(new Citizen(this.scene, q.x, q.z, 1, this.heat >= 4))
        this.spawn = 2.9
      }
    }
    for (const n of this.people) {
      let d = dist(n, p)
      n.node.visible = d < 55
      n.stars.visible = n.stun > 0.8
      n.stars.rotation.y += dt * 5
      n.stars.position.set(n.hp <= 0 ? 0.94 : 0, n.hp <= 0 ? -1.17 : 1.9, 0)
      n.stun -= dt
      n.hit -= dt
      n.attack -= dt
      n.fear -= dt
      if (!n.node.visible || n.hp <= 0) {
        n.node.rotation.z = 1.49
        n.node.position.y = 0.32
        if (n.hp <= 0 && !n.kind && n.stun <= 0) n.hp = 2
        continue
      }
      n.node.rotation.z = n.hit > 0 ? 0.29 : 0
      const spotted =
        d < (i.get('Crouch') ? 10 - p.skills[1] * 0.035 : 24) && p.y < 4 && ray(n, p, 1) >= 1 && !invisible
      if (n.kind === 1 && spotted && n.stun < 0) this.seen = true
      if (d < 1.8 && h.car && Math.abs(h.car.speed) > 5 && n.stun < 0) this.punch(n, 4)
      if (n.stun > 0) continue
      let speed = 1.25
      if (n.kind) {
        if (spotted) n.target = { x: p.x, z: p.z }
        speed = n.kind === 1 ? 5.1 + this.heat * 0.37 : 4.35
        if (d < 1.8 && spotted && n.attack <= 0) {
          n.attack = 1.3
          if (this.grace <= 0 && h.dodge <= 0) {
            p.hp -=
              (h.car ? 2 : n.boss ? 14 : 7) *
              (p.look.id === 2 ? 1.25 : p.look.id === 3 ? 0.68 : 1) *
              [0.45, 1, 1.45][options.difficulty]
            this.grace = 1.13
            h.shake = 0.15
            fx('hit', 0.73)
          }
        }
      } else {
        if ((this.heat || h.swipe > 0 || h.car) && d < 7 && n.fear < 0) {
          n.fear = 3
          n.target = { x: n.x + (n.x - p.x) * 3, z: n.z + (n.z - p.z) * 3 }
          if (options.subtitles && d < 3 && r() < 0.3) this.note('“I’m calling the dogs!”')
        }
        if (n.fear > 0) speed = 4.1
        else if (dist(n, n.target) < 0.7 || r() < 0.004)
          n.target = { x: n.x + r() * 20 - 10, z: n.z + r() * 20 - 10 }
      }
      let a = Math.atan2(n.target.x - n.x, n.target.z - n.z)
      if (dist(n.target, n) > 0.45) {
        if (move(n, sin(a) * dt * speed, cos(a) * dt * speed, 0, 0.39)) n.target = { x: n.x - 6, z: n.z + 4 }
        n.node.rotation.y = turn(n.node.rotation.y, a, dt * 8)
        n.legs.forEach((l, j) => (l.rotation.x = sin(p.play * 9 + j * PI) * 0.58))
      }
      n.node.position.set(n.x, 0.1, n.z)
    }
    this.people = this.people.filter((n) => {
      if (n.kind === 1 && (dist(n, p) > 68 || (n.hp <= 0 && n.stun <= 0))) {
        this.scene.remove(n.node)
        return false
      }
      return true
    })
    if (this.heat) {
      if (this.seen) this.alert = 6 + this.heat
      else this.alert -= dt * (invisible ? 3 : 1)
      if (this.alert <= 0) this.escape()
    }
  }
}
