import * as T from 'three'
import { PI, cos, sin, cat, shadow, Obj, vehicle, paints } from './models'
import { Point, wall, ray, X, Z, clamp, dist, trees } from './map'
import { Profile, options } from './profile'
import { Input } from './input'
import { fx } from './audio'
export function turn(a: number, b: number, k: number) {
  return a + Math.atan2(sin(b - a), cos(b - a)) * Math.min(k, 1)
}
export function move(p: Point, dx: number, dz: number, y: number, r: number, margin = 7) {
  let bump = false
  for (let key of ['x', 'z'] as const) {
    const bound = (key === 'x' ? X : Z) + margin,
      prev = p[key]
    p[key] += key === 'x' ? dx : dz
    if (wall(p, y, r) || Math.abs(p[key]) > bound) {
      p[key] = prev
      bump = true
    }
  }
  return bump
}
export class Car {
  model: ReturnType<typeof vehicle>
  speed = 0
  hp = 100
  vx = 0
  vz = 0
  ai = false
  owned = false
  stolen = false
  constructor(
    p: Obj,
    public type: number,
    public x: number,
    public z: number,
    public yaw: number,
    paint = type,
  ) {
    this.model = vehicle(p, type, paints[paint % paints.length])
    this.sync(0)
  }
  sync(dt: number) {
    const { root, wheels, shell, lights } = this.model
    root.position.set(this.x, this.type > 5 ? 0.1 : 0, this.z)
    root.rotation.y = PI - this.yaw
    wheels.forEach((o) => (o.rotation.x += this.speed * dt * 2.6))
    lights.forEach((v, i) => (v.visible = Math.floor(performance.now() / 190) % 2 === i))
    shell.scale.z = 0.82 + (0.18 * this.hp) / 100
  }
  drive(dt: number, input: Input, p: Profile) {
    const { type } = this,
      throttle = input.moveZ,
      drift = input.get('Jump')
    let max =
      [22, 36, 31, 19, 26, 34, 30, 25][type] * (p.look.id === 4 ? 1.18 : 1) * (1 + p.skills[2] * 0.001)
    if (this.hp <= 0) max = 4
    let accel = throttle * this.speed < 0 ? 29 : max * 0.68
    this.speed =
      clamp(this.speed + dt * accel * throttle, -max * 0.45, max) *
      Math.exp(-dt * (drift ? 1.25 : throttle ? 0.25 : 1.46))
    this.yaw +=
      input.moveX * dt * (type === 4 ? 2.66 : 1.91) * (drift ? 1.55 : 1) * clamp(this.speed * 0.23, -1, 1)
    const k = 1 - Math.exp(-dt * (drift ? 2.75 : 10))
    this.vx += (sin(this.yaw) * this.speed - this.vx) * k
    this.vz += (-cos(this.yaw) * this.speed - this.vz) * k
    this.model.shell.rotation.z = input.moveX * clamp(this.speed * 0.007, -0.12, 0.12) * (type === 4 ? -3 : 1)
    const hit = move(this, this.vx * dt, this.vz * dt, 0, type === 4 ? 0.72 : 1.45, type > 5 ? 25 : 10)
    if (hit && Math.abs(this.speed) > 6) {
      this.hp = Math.max(0, this.hp - Math.abs(this.speed) * 0.73)
      this.speed *= -0.22
      this.vx = this.vz = 0
      fx('hit', 0.65)
    }
    p.x = this.x
    p.z = this.z
    p.y = 0
    p.skills[2] = Math.min(100, p.skills[2] + Math.abs(this.speed) * dt * 0.009)
    this.sync(dt)
    return hit
  }
}
export class Player {
  model: ReturnType<typeof cat>
  shade: T.Mesh
  car?: Car
  yaw = 0
  face = 0
  pitch = 0.23
  vx = 0
  vz = 0
  vy = 0
  energy = 100
  grace = 0.16
  buffer = 0
  grounded = false
  climbing = false
  stride = 0
  swipe = 0
  cool = 0
  boost = 0
  dodge = 0
  lookTimer = 0
  shake = 0
  constructor(
    public scene: Obj,
    public p: Profile,
  ) {
    this.model = cat(scene, p.look)
    this.shade = shadow(scene, 0.59, 0.8)
  }
  dress() {
    this.scene.remove(this.model.root)
    this.model = cat(this.scene, this.p.look)
  }
  step(dt: number, i: Input, cam: T.PerspectiveCamera) {
    const { p, car } = this,
      aim = i.get('Aim')
    this.yaw += i.dx * options.sensitivity * 0.000063
    this.pitch = clamp(
      this.pitch + i.dy * options.sensitivity * 0.000052 * (options.invert ? -1 : 1),
      -0.08,
      1.32,
    )
    if (i.dx) this.lookTimer = 1.2
    this.cool -= dt
    this.boost -= dt
    this.dodge -= dt
    this.swipe -= dt * 3.6
    this.lookTimer -= dt
    this.shake = Math.max(0, this.shake - dt)
    const crouch = i.get('Crouch')
    if (car) {
      if (car.drive(dt, i, p)) this.shake = 0.15
      if (this.lookTimer <= 0) this.yaw = turn(this.yaw, car.yaw, dt * 6)
      this.face = car.yaw
    } else {
      let x = i.moveX,
        z = i.moveZ,
        len = Math.max(1, Math.hypot(x, z)),
        s = sin(this.yaw),
        c = cos(this.yaw)
      const dx = (x * c + z * s) / len,
        dz = (x * s - z * c) / len,
        moving = x !== 0 || z !== 0
      const run = i.get('Sprint') && this.energy > 1 && moving && !crouch
      let speed =
        (crouch ? 2.45 : run ? 10.7 : 6.6) *
        (1 + p.skills[0] * 0.0015) *
        (this.boost > 0 && p.look.id === 0 ? 2 : 1)
      if (moving || aim) this.face = turn(this.face, aim ? this.yaw : Math.atan2(dx, -dz), dt * 17)
      const k = 1 - Math.exp(-dt * (this.grounded ? 16 : 7))
      this.vx += (dx * speed - this.vx) * k
      this.vz += (dz * speed - this.vz) * k
      if (i.tap('Dodge') && this.energy > 16) {
        this.dodge = 0.24
        this.energy -= 16
      }
      if (this.dodge > 0) {
        this.vx = sin(this.face) * 14
        this.vz = -cos(this.face) * 14
      }
      if (i.tap('Jump')) this.buffer = 0.18
      this.buffer -= dt
      this.grace -= dt
      if (this.grace > 0 && this.buffer > 0) {
        this.buffer = this.grace = 0
        this.vy = 9.75
        this.grounded = false
      }
      const old = p.y,
        hit = move(p, this.vx * dt, this.vz * dt, p.y, 0.38)
      const free = this.boost > 0 && p.look.id === 5
      this.climbing =
        ((hit && moving) || (trees.some((t) => dist(t, p) < 0.58) && p.y < 6)) &&
        i.get('Jump') &&
        (free || this.energy > 0.3)
      if (this.climbing) {
        this.vy = free ? 15 : p.look.id === 1 ? 4 : 6
        this.energy -= free ? 0 : dt * 12
      } else this.vy -= dt * 23
      this.energy = clamp(this.energy + dt * (this.climbing ? 0 : run ? -9 : this.grounded ? 18 : 0), 0, 100)
      p.y += this.vy * dt
      const below = wall(p, 0, 0.375),
        floor = below?.h || 0
      this.grounded = false
      if (p.y <= floor && old >= floor - 0.05) {
        if (this.vy < -26) {
          p.hp -= 15
          this.shake = 0.25
        }
        p.y = floor
        this.vy = 0
        this.grounded = true
        this.grace = 0.13
      }
      p.y = Math.max(0, p.y)
      const pace = Math.hypot(this.vx, this.vz)
      p.skills[crouch ? 1 : 0] = Math.min(100, p.skills[crouch ? 1 : 0] + dt * pace * 0.018)
      this.stride += dt * pace * 1.95
      this.model.tick(p.play, Math.min(1, pace / 6), this.stride, this.vy, crouch, Math.max(0, this.swipe))
      this.shade.position.set(p.x, floor + 0.116, p.z)
    }
    const root = this.model.root
    root.visible = this.shade.visible = !car
    root.position.set(p.x, p.y + 0.095, p.z)
    root.rotation.y = PI - this.face
    if (this.boost > 0 && p.look.id === 2) root.visible = Math.floor(p.play * 10) % 2 === 0
    const range = car ? 9.6 : aim ? 3.7 : 5.3,
      h = car ? 1.7 : aim ? 1.37 : 1.23
    const target = new T.Vector3(p.x, p.y + h, p.z)
    let end = new T.Vector3(
      -sin(this.yaw) * cos(this.pitch),
      sin(this.pitch),
      cos(this.yaw) * cos(this.pitch),
    )
      .multiplyScalar(range)
      .add(target)
    const safe = ray(target, end, target.y, 0.16)
    if (safe < 1) {
      end.lerp(target, Math.min(0.99, 1 - safe + 0.015))
      end.y += Math.min(1.6, (1 - safe) * 2.3)
    }
    if (options.shake && this.shake > 0) end.y += sin(p.play * 91) * this.shake * 0.4
    cam.position.copy(end)
    cam.lookAt(target)
    cam.rotateX(car ? 0.096 : aim ? 0.004 : 0.113)
    cam.fov = options.fov + (car ? Math.abs(car.speed) * 0.28 : aim ? -15 : 0)
    cam.updateProjectionMatrix()
    cam.updateMatrixWorld()
  }
}
