import { look, rides, outfits } from './models'
import { stories, guns } from './story'
export function fresh() {
  return {
    version: 1,
    look: look(),
    x: -3,
    z: 96,
    y: 0,
    time: 1080,
    hp: 100,
    lives: 9,
    cash: 80,
    mission: 0,
    step: 0,
    crew: 0,
    approach: 0,
    ending: 0,
    tokens: [] as number[],
    properties: [] as number[],
    medals: [] as number[],
    jobs: [] as number[],
    weapons: [0, 1],
    ammo: [999, 30, 0, 0, 0, 0, 0],
    paint: 0,
    skills: [0, 0, 0, 0, 0],
    damage: 0,
    escapes: 0,
    stolen: 0,
    play: 0,
    car: -1,
    owned: [] as number[],
    best: 0,
  }
}
export type Profile = ReturnType<typeof fresh>
export const defaults = {
  music: 32,
  sound: 65,
  sensitivity: 50,
  fov: 66,
  quality: 1,
  difficulty: 1,
  shake: true,
  subtitles: true,
  toggle: false,
  contrast: false,
  invert: false,
  fps: 60,
}
export function read(key: string) {
  try {
    return JSON.parse(localStorage.getItem('port2:' + key) || 'null')
  } catch {
    return null
  }
}
export function write(key: string, o: unknown) {
  try {
    localStorage.setItem('port2:' + key, JSON.stringify(o))
    return true
  } catch {
    return false
  }
}
export const options: typeof defaults = { ...defaults, ...read('settings') }
export function load(slot: number): Profile | null {
  for (const key of [String(slot), 'backup' + slot]) {
    let obj = read(key),
      base = fresh()
    if (
      !obj ||
      obj.version !== 1 ||
      !Number.isInteger(obj.look?.id) ||
      !Number.isFinite(obj.x) ||
      !Number.isFinite(obj.z) ||
      !Number.isInteger(obj.mission) ||
      obj.mission > 12 ||
      obj.mission < 0 ||
      obj.look.id < 0 ||
      obj.look.id > 5
    )
      continue
    if (
      !Object.entries(base).every(([k, v]) =>
        Array.isArray(v)
          ? Array.isArray(obj[k]) && obj[k].every(Number.isFinite)
          : k === 'look' || Number.isFinite(obj[k]),
      )
    )
      continue
    if (!Object.keys(base.look).every((k) => Number.isInteger(obj.look[k]))) continue
    if (!Number.isInteger(obj.step) || obj.step < 0 || obj.step >= (stories[obj.mission]?.[3].length ?? 1))
      continue
    if (
      !Number.isInteger(obj.car) ||
      obj.car < -1 ||
      obj.car >= rides.length ||
      obj.look.shirt >= outfits.length ||
      obj.look.shirt < 0
    )
      continue
    if (
      obj.ammo.length !== guns.length ||
      obj.skills.length !== 5 ||
      obj.weapons.some((i: number) => !guns[i])
    )
      continue
    if (Math.abs(obj.x) > 218 || Math.abs(obj.z) > 170 || obj.y < 0 || obj.y > 100) continue
    return obj
  }
  return null
}
export function save(slot: number, p: Profile) {
  const prev = load(slot)
  if (prev) write('backup' + slot, prev)
  return write(String(slot), p)
}
