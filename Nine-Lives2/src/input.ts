import { read, options } from './profile'
export const keys: Record<string, string> = {
  Forward: 'KeyW',
  Reverse: 'KeyS',
  Left: 'KeyA',
  Right: 'KeyD',
  Sprint: 'ShiftLeft',
  Jump: 'Space',
  Crouch: 'ControlLeft',
  Interact: 'KeyE',
  Vehicle: 'KeyF',
  Special: 'KeyQ',
  Attack: 'Mouse0',
  Aim: 'Mouse2',
  Wheel: 'Tab',
  Map: 'KeyM',
  Phone: 'KeyP',
  Meow: 'KeyV',
  Dodge: 'KeyR',
  Horn: 'KeyH',
  Pause: 'Escape',
  ...read('keys'),
}
export const label = (a: string) =>
  keys[a]
    .replace('Key', '')
    .replace('Mouse0', 'LMB')
    .replace('Mouse2', 'RMB')
    .replace('ControlLeft', 'Ctrl')
    .replace('ShiftLeft', 'Shift')
export class Input {
  down = new Set<string>()
  press = new Set<string>()
  running = false
  moveX = 0
  moveZ = 0
  dx = 0
  dy = 0
  zoom = 0
  clear() {
    this.down.clear()
    this.press.clear()
    this.dx = this.dy = 0
    this.running = false
  }
  get(a: string) {
    return this.down.has(a) || (a === 'Sprint' && options.toggle && this.running)
  }
  tap(a: string) {
    return this.press.has(a)
  }
  key(code: string, on: boolean) {
    const a = Object.keys(keys).find((x) => keys[x] === code)
    if (!a) return
    if (on) {
      if (!this.down.has(a)) {
        this.press.add(a)
        if (a === 'Sprint') this.running = !this.running
      }
      this.down.add(a)
    } else this.down.delete(a)
  }
  poll() {
    const pad = navigator.getGamepads?.()[0],
      axis = (i: number) => (pad && Math.abs(pad.axes[i]) > 0.16 ? pad.axes[i] : 0)
    this.moveX = +this.get('Right') - +this.get('Left') + axis(0)
    this.moveZ = +this.get('Forward') - +this.get('Reverse') - axis(1)
    this.dx += axis(2) * 22
    this.dy += axis(3) * 15
  }
  end() {
    this.press.clear()
    this.dx = this.dy = 0
  }
}
