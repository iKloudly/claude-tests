import * as T from 'three'
import { Point, centers, places, route, dist, clamp, district, districts, tokens } from './map'
import { Player } from './physics'
import { Life } from './life'
import { cats, rides } from './models'
import { Goal, guns } from './story'
import { label } from './input'
import { options } from './profile'
import { $ } from './title'
export const bar = (v: number, color = 'var(--mint)') =>
  `<div class="bar"><div style="width:${clamp(v, 0, 100)}%;background:${color}"></div></div>`
export function text(id: string, s: string) {
  const el = $(id)
  if (el.innerHTML !== s) el.innerHTML = s
}
export function map(c: HTMLCanvasElement, h: Player, life: Life, goal?: Point, way?: Point, full = false) {
  const g = c.getContext('2d')!,
    p = h.p,
    target = way || goal
  g.fillStyle = '#066687'
  g.fillRect(0, 0, c.width, c.height)
  g.save()
  g.translate(c.width / 2, c.height / 2)
  if (!full) {
    g.rotate(-h.yaw)
    g.scale(3, 3)
    g.translate(-p.x, -p.z)
  } else g.scale(c.width / 432, c.width / 432)
  g.fillStyle = '#fcbb86'
  g.fillRect(-207, -159, 414, 318)
  g.fillStyle = '#514f77'
  g.fillRect(-198, -150, 396, 300)
  for (const b of centers) {
    g.fillStyle = ['#33365b', '#292544', '#3f3359', '#153c4a', '#312852', '#482957'][b.zone]
    g.fillRect(b.x - 18, b.z - 18, 36, 36)
    g.fillStyle = '#ffffff0c'
    g.fillRect(b.x - b.w / 2, b.z - b.d / 2, b.w, b.d)
  }
  function dot(p: Point, c: string, r: number) {
    g.beginPath()
    g.fillStyle = c
    g.arc(p.x, p.z, r, 0, 7)
    g.fill()
  }
  g.font = 'bold 5px Arial'
  g.textAlign = 'center'
  for (const q of places) {
    dot(q, '#59ffe2', 1.9)
    if (full) {
      g.fillStyle = '#fff'
      g.fillText(q.name, q.x, q.z + 8)
    }
  }
  tokens.forEach((q, j) => {
    if (!p.tokens.includes(j)) dot(q, '#ffbb45', 0.86)
  })
  for (const n of life.people) if (n.kind && n.hp > 0) dot(n, n.kind === 1 ? '#568cff' : '#ff355e', 2.2)
  for (const car of life.cars) if (!car.ai && car !== h.car) dot(car, '#dedffe', 1.18)
  if (target) {
    g.beginPath()
    for (const a of route(p, target)) g.lineTo(a.x, a.z)
    g.strokeStyle = way ? '#fb5ef2' : options.contrast ? '#fff' : '#ffdc46'
    g.lineWidth = 1.8
    g.stroke()
  }
  if (goal) dot(goal, '#ffdc46', 3.5)
  if (way) dot(way, '#fb5ef2', 3.5)
  g.translate(p.x, p.z)
  g.rotate(h.yaw)
  g.beginPath()
  g.moveTo(0, -5)
  g.lineTo(3.6, 4)
  g.lineTo(0, 2.4)
  g.lineTo(-3.6, 4)
  g.closePath()
  g.lineWidth = 1
  g.strokeStyle = '#111'
  g.stroke()
  g.fillStyle = 'white'
  g.fill()
  g.restore()
}
export function hud(
  h: Player,
  life: Life,
  cam: T.Camera,
  name: string,
  weather: string,
  hint: string,
  goal?: Goal,
  way?: Point,
) {
  const { p, car } = h,
    w = life.weapon,
    t = way || (goal?.kind === 'escape' ? undefined : goal)
  map($('radar') as HTMLCanvasElement, h, life, goal, way)
  text(
    'job',
    '<small>' +
      districts[district(p)] +
      ' &nbsp; / &nbsp; ' +
      weather +
      '</small><br><strong>' +
      name +
      '</strong><br>' +
      (goal?.text || 'Explore Port Clawdia'),
  )
  text(
    'wallet',
    '<strong>$' +
      p.cash.toLocaleString() +
      '</strong> &nbsp; ' +
      String(Math.floor(p.time / 60) % 24).padStart(2, '0') +
      ':' +
      String(Math.floor(p.time % 60)).padStart(2, '0') +
      '<br>' +
      (life.heat
        ? '<b style="color:#ff638e">' +
          (life.seen ? 'WANTED' : 'HIDE ' + Math.ceil(life.alert) + 's') +
          ' ' +
          '★'.repeat(life.heat) +
          '</b>'
        : '<small>' + p.tokens.length + ' / 50 &nbsp; PAW COINS</small>'),
  )
  text(
    'status',
    '<strong>' +
      cats[p.look.id][0] +
      ' &nbsp; <span style="color:#ff6990">♥ × ' +
      p.lives +
      '</span></strong><div class="line">' +
      bar(p.hp, '#ff477c') +
      '</div>' +
      bar(h.energy) +
      '<div style="margin-top:.4em"><small>' +
      label('Special') +
      ' &nbsp; ' +
      (h.cool > 0 ? Math.ceil(h.cool) + 's' : cats[p.look.id][3]) +
      '</small></div>',
  )
  text(
    'ride',
    car
      ? '<strong class="big">' +
          Math.round(Math.abs(car.speed) * 3.6) +
          ' km/h</strong><br>' +
          rides[car.type] +
          bar(car.hp)
      : guns[w] +
          (w ? ' × ' + p.ammo[w] : '') +
          '<br><small>' +
          label('Map') +
          ' Map &nbsp; ' +
          label('Phone') +
          ' Phone &nbsp; Esc</small>',
  )
  text('hint', hint)
  $('flash').style.opacity = String(Math.max(0, life.grace))
  const marker = $('marker')
  marker.hidden = !t
  if (t) {
    let pos = new T.Vector3(t.x, t === goal && goal?.y ? goal.y + 2.4 : 2.55, t.z).project(cam)
    if (pos.z > 1) {
      pos.x = pos.x > 0 ? -1 : 1
      pos.y = 0
    }
    marker.style.left = clamp(pos.x * 50 + 50, 5, 95) + '%'
    marker.style.top = clamp(50 - pos.y * 50, 21, 80) + '%'
    marker.style.color = way ? '#ff77ec' : 'var(--gold)'
    marker.textContent = Math.round(dist(t, p)) + ' m'
  }
}
