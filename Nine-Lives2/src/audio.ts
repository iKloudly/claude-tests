import { options } from './profile'
// The build embeds local clips so the game can be moved as a single HTML file.
declare const CLIPS: Record<string, string>
const clip = (name: string) => (typeof CLIPS === 'undefined' ? 'audio/' + name + '.mp3' : CLIPS[name])
const track = (name: string) => {
  const a = new Audio(clip(name))
  a.loop = true
  return a
}
const music = track('cruise'),
  engine = track('motor'),
  siren = track('siren')
const pool = new Map<string, HTMLAudioElement[]>()
export function fx(name: string, rate = 1) {
  if (!pool.has(name)) pool.set(name, [new Audio(clip(name)), new Audio(clip(name))])
  const list = pool.get(name)!,
    a = list.pop()!
  list.unshift(a)
  a.currentTime = 0
  a.volume = options.sound / 100
  a.playbackRate = rate
  a.play().catch(() => {})
}
function loop(a: HTMLAudioElement, v: number) {
  if (a.volume !== v) a.volume = v
  if (!v || document.hidden) {
    if (!a.paused) a.pause()
  } else if (a.paused) a.play().catch(() => {})
}
export function sound(speed?: number, wanted = 0) {
  loop(music, options.music / 100)
  loop(engine, speed === undefined ? 0 : options.sound * 0.006)
  engine.playbackRate = 0.8 + Math.abs(speed || 0) * 0.06
  loop(siren, wanted ? options.sound * 0.0023 : 0)
}
document.addEventListener('visibilitychange', () => sound())
