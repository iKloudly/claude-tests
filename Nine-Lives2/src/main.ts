import * as T from 'three'
import { bay, logo, icon, $ } from './title'
import { cats, cat, look, PI, sin, group, cyl, shadow, rides, paints, mat, Look } from './models'
import { fresh, load, save, options, write } from './profile'
import { sound, fx } from './audio'
import { keys, label, Input } from './input'
import { Point, places, dist, clamp, wall, tokens, district, districts } from './map'
import { city } from './world'
import { Player, Car } from './physics'
import { Life } from './life'
import { goal, errand, stories, jobs, finales, guns, perks, costs, Goal } from './story'
import { bar, hud, map } from './hud'
const ui = $('ui'),
  canvas = $('world') as HTMLCanvasElement
const scene = new T.Scene(),
  camera = new T.PerspectiveCamera(65, 1, 0.055, 550),
  actors = group(scene)
const input = new Input()
let renderer: T.WebGLRenderer, world: ReturnType<typeof city>, hero: Player, life: Life
let p = fresh(),
  slot = 0,
  mode = '',
  playing = false,
  selection = look(),
  binding = '',
  lastMusic = 32
let activity = -1,
  stage = 0,
  elapsed = 0,
  clock = 0,
  autosave = 0,
  way: Point | undefined,
  weather = '',
  last = 0,
  toastTimer = 0
let introTime = 0,
  lastTick = 0,
  stepTime = 0,
  fishStart = 0
const preview = new T.Scene(),
  lens = new T.PerspectiveCamera(35, 1, 0.1, 80),
  stand = group(preview)
let model = cat(stand, selection)
preview.add(new T.HemisphereLight(0xfff6ed, 0xffb1c7, 2.1))
const keyLight = new T.DirectionalLight(0xfff1c7, 2.1)
keyLight.position.set(-4, 8, 4)
preview.add(keyLight)
const rim = new T.DirectionalLight(0xff478a, 3)
rim.position.set(2, 2, -3)
preview.add(rim)
cyl(preview, 0x272143, 0, -0.14, 0, 1.78, 0.26)
cyl(preview, -0x39ffe1, 0, -0.104, 0, 1.8, 0.04)
shadow(preview, 0.6, 0.86)
function resize() {
  if (!renderer) return
  renderer.setPixelRatio([0.62, 1, Math.min(1.55, devicePixelRatio)][options.quality])
  renderer.setSize(innerWidth, innerHeight, false)
  camera.aspect = lens.aspect = innerWidth / innerHeight
  camera.updateProjectionMatrix()
  lens.setViewOffset(
    innerWidth,
    innerHeight,
    innerWidth * 0.5 - innerWidth * (innerWidth < innerHeight * 0.8 ? 0.5 : 0.731),
    innerWidth < innerHeight * 0.8 ? 0.28 * innerHeight : 0,
    innerWidth,
    innerHeight,
  )
  lens.position.set(0, 1.55, innerWidth < innerHeight * 0.8 ? 8 : 4.85)
  lens.lookAt(0, 0.8, 0)
}
function init() {
  if (!renderer) {
    try {
      renderer = new T.WebGLRenderer({ canvas, alpha: true, antialias: true })
      resize()
    } catch {
      note('WebGL 2 is unavailable. Enable hardware acceleration and reopen the game.', 9000)
      return false
    }
  }
  return true
}
window.addEventListener('resize', resize)
function note(s: string, ms = 2400) {
  clearTimeout(toastTimer)
  $('toast').textContent = s
  toastTimer = window.setTimeout(() => ($('toast').textContent = ''), ms)
}
type Action = () => void
let handlers: Action[] = []
function btn(s: string, fn: Action, css = 'btn', title = '') {
  return `<button class="${css}" data-id="${handlers.push(fn) - 1}" title="${title}">${s}</button>`
}
ui.onclick = (e) => {
  const b = (e.target as Element).closest('button')
  if (!b) return
  sound()
  handlers[Number(b.dataset.id)]?.()
}
const key = (k: string) => '<kbd>' + label(k) + '</kbd>'
function modeSet(name: string) {
  mode = name
  arrows.clear()
  handlers = []
  binding = ''
  input.clear()
  ui.innerHTML = ''
  const play = mode === 'play',
    pick = mode === 'pick'
  ui.className = play || mode === 'home' || pick ? '' : 'overlay'
  $('poster').hidden = playing
  $('hero').style.visibility = pick ? 'hidden' : 'visible'
  canvas.hidden = !playing && !pick
  $('hud').hidden = !play
  if (!play) {
    document.exitPointerLock?.()
    if (playing) sound()
  }
}
function panel(name: string, title: string, content: () => string, back?: Action, wide = false) {
  modeSet(name)
  ui.innerHTML =
    '<section class="panel ' +
    (wide ? 'wide' : '') +
    '">' +
    (title ? '<h2>' + title + '</h2>' : '') +
    content() +
    (back ? '<div class="actions">' + btn(icon('back') + ' Back', back) + '</div>' : '') +
    '</section>'
}
function home() {
  playing = false
  modeSet('home')
  note('')
  const resume = [0, 1, 2].some((n) => load(n))
  const line = (s: string, ico: string, a: Action, prime = false) =>
    btn(icon(ico) + s + icon('next'), a, prime ? 'primary' : '')
  ui.innerHTML =
    '<div class="title">' +
    logo +
    '<nav>' +
    (resume ? line('Continue', 'play', () => slots(false), true) : '') +
    line('New game', 'play', () => (resume ? slots(true) : pick(0)), !resume) +
    line('Settings', 'settings', settings) +
    line('Credits', 'credits', credits) +
    '</nav></div>' +
    '<div class="tools">' +
    btn(
      icon(options.music ? 'sound' : 'mute'),
      () => {
        if (options.music) {
          lastMusic = options.music
          options.music = 0
        } else options.music = lastMusic
        write('settings', options)
        sound()
        home()
      },
      '',
      'Toggle music',
    ) +
    btn(icon('full'), fullscreen, '', 'Fullscreen') +
    '</div><div class="footer"><kbd>↑</kbd><kbd>↓</kbd> Navigate &nbsp; <kbd>Enter</kbd> Select</div>'
}
function fullscreen() {
  if (document.fullscreenElement) document.exitFullscreen()
  else document.documentElement.requestFullscreen?.().catch(() => note('Fullscreen unavailable'))
}
function credits() {
  panel(
    'credits',
    'Nine Lives',
    () =>
      '<h3>Port Clawdia</h3><p>An original open-world crime comedy built for Kloud. Design, illustration, story and programming by Codex.</p><p>3D graphics by Three.js. Original soundtrack and effects generated with OpenAI Sound.</p><small>Browser edition &nbsp; • &nbsp; 1.0</small>',
    home,
  )
}
function slots(create: boolean) {
  panel(
    'slots',
    create ? 'New game • Choose slot' : 'Continue',
    () =>
      [0, 1, 2]
        .map((n) => {
          const s = load(n)
          if (!create && !s) return ''
          return (
            '<div class="line"><span><small>Slot ' +
            (n + 1) +
            '</small><br>' +
            (s
              ? cats[s.look.id][0] +
                ' • ' +
                (s.ending ? 'Free roam' : 'Mission ' + (s.mission + 1)) +
                ' • $' +
                s.cash
              : 'Empty') +
            '</span>' +
            btn(create ? (s ? 'Replace' : 'Select') : 'Play', () => {
              if (create && s)
                panel(
                  'confirm',
                  'Replace slot ' + (n + 1) + '?',
                  () =>
                    '<p>Your previous game in this slot will be replaced when you start.</p>' +
                    btn('Choose cat', () => pick(n), 'btn primary'),
                  () => slots(true),
                )
              else if (create) pick(n)
              else if (s) start(s, n, false)
            }) +
            '</div>'
          )
        })
        .join(''),
    home,
  )
}
function color(v: number) {
  return '#' + v.toString(16).padStart(6, '0')
}
function pick(n: number) {
  slot = n
  selection = look()
  choose()
}
function choose() {
  if (!init()) return
  modeSet('pick')
  stand.clear()
  model = cat(stand, selection)
  stand.rotation.y = -0.5
  const a = selection,
    c = cats[a.id]
  ui.innerHTML =
    '<section class="panel pick"><small>Choose your stray &nbsp; / &nbsp; 0' +
    (a.id + 1) +
    '</small><div class="tiles">' +
    cats
      .map((v, i) =>
        btn(
          '<i class="dot" style="background:' + color(v[5]) + '"></i>' + v[0],
          () => {
            selection = look(i)
            choose()
          },
          i === a.id ? 'btn selected' : 'btn',
        ),
      )
      .join('') +
    '</div><h1>' +
    c[0] +
    '</h1><p>' +
    c[1] +
    ' • ' +
    c[2] +
    '</p>' +
    ['Agility', 'Health', 'Power']
      .map(
        (s, i) => '<div class="line"><span style="width:5em">' + s + '</span>' + bar(c[8][i] * 20) + '</div>',
      )
      .join('') +
    '<h3>' +
    key('Special') +
    ' ' +
    c[3] +
    '</h3><p>' +
    c[4] +
    '</p><div class="actions">' +
    btn('Back', home) +
    btn('Style', () => style(false)) +
    btn('Hit the streets', () => start({ ...fresh(), look: a }, slot, true), 'btn primary') +
    '</div></section>'
}
function style(inGame: boolean) {
  const a = { ...(inGame ? p.look : selection) }
  panel(
    'style',
    'Wardrobe',
    () =>
      ['fur', 'eye', 'collar']
        .map(
          (k) =>
            '<label class="line">' +
            k.toUpperCase() +
            '<input type="color" data-color="' +
            k +
            '" value="' +
            color(a[k as keyof Look]) +
            '"></label>',
        )
        .join('') +
      Object.entries({
        pattern: ['Plain', 'Stripes', 'Mask'],
        shirt: ['None', 'Lagoon', 'Punch', 'Grape', 'Onyx'],
        hat: ['None', 'Top hat', 'Cap', 'Crown'],
        shades: ['Off', 'Sunset'],
      })
        .map(([k, list]) => select(k, k.toUpperCase(), list, a[k as keyof Look]))
        .join('') +
      '<div class="actions">' +
      btn(
        'Apply look',
        () => {
          if (inGame) {
            p.look = a
            hero.dress()
            life.alert *= 0.45
            play()
          } else {
            selection = a
            choose()
          }
        },
        'btn primary',
      ) +
      '</div>',
    inGame ? pause : choose,
  )
  ui.querySelectorAll('input,select').forEach((el) =>
    el.addEventListener('change', () => {
      const v = el as HTMLInputElement
      a[(v.dataset.color || v.id) as keyof Look] = v.dataset.color ? parseInt(v.value.slice(1), 16) : +v.value
    }),
  )
}
function select(k: string, s: string, items: string[], v: number) {
  return (
    '<label class="line">' +
    s +
    '<select id="' +
    k +
    '">' +
    items
      .map((t, i) => '<option value="' + i + '" ' + (v === i ? 'selected' : '') + '>' + t + '</option>')
      .join('') +
    '</select></label>'
  )
}
function settings() {
  const o = options
  panel(
    'settings',
    'Settings',
    () =>
      '<div class="grid"><div>' +
      (['music', 'sound', 'sensitivity', 'fov'] as const)
        .map(
          (k, i) =>
            '<label class="line">' +
            ['Music', 'Effects', 'Mouse speed', 'Field of view'][i] +
            '<input type="range" min="' +
            [0, 0, 5, 48][i] +
            '" max="' +
            [100, 100, 100, 93][i] +
            '" value="' +
            o[k] +
            '" id="' +
            k +
            '"></label>',
        )
        .join('') +
      select('quality', 'Resolution', ['Low', 'Native', 'High'], o.quality) +
      select('difficulty', 'Difficulty', ['Laid-back', 'Street', 'Nine lives'], o.difficulty) +
      select('fps', 'Frame limit', ['30', '60', '120'], [30, 60, 120].indexOf(o.fps)) +
      '</div><div>' +
      (['shake', 'subtitles', 'contrast', 'invert', 'toggle'] as const)
        .map(
          (k, i) =>
            '<label class="line">' +
            ['Camera shake', 'Street dialogue', 'White GPS route', 'Invert camera Y', 'Toggle sprint'][i] +
            '<input type="checkbox" id="' +
            k +
            '" ' +
            (o[k] ? 'checked' : '') +
            '></label>',
        )
        .join('') +
      '<div class="actions">' +
      btn('Controls', controls) +
      btn('Fullscreen', fullscreen) +
      '</div></div></div>',
    playing ? pause : home,
    true,
  )
  ui.querySelectorAll<HTMLInputElement>('input,select').forEach(
    (el) =>
      (el.oninput = () => {
        Object.assign(o, {
          [el.id]:
            el.type === 'checkbox' ? el.checked : el.id === 'fps' ? [30, 60, 120][+el.value] : +el.value,
        })
        write('settings', o)
        resize()
        sound()
      }),
  )
}
function controls() {
  panel(
    'controls',
    'Controls',
    () =>
      '<p>Choose an action to rebind it. Drag or lock the mouse to look around. Hold jump against a wall to climb. Space drifts in a vehicle.</p><div class="grid">' +
      Object.keys(keys)
        .map(
          (a) =>
            '<div class="line">' +
            a +
            btn(
              binding === a ? 'Press key' : label(a),
              () => {
                binding = a
                controlsBind(a)
              },
              'key',
            ) +
            '</div>',
        )
        .join('') +
      '</div>',
    settings,
    true,
  )
}
function controlsBind(a: string) {
  binding = a
  note('Press a key or mouse button for ' + a)
}
function bind(code: string) {
  const old = Object.keys(keys).find((a) => keys[a] === code)
  if (old) keys[old] = keys[binding]
  keys[binding] = code
  write('keys', keys)
  binding = ''
  note('Controls saved')
  controls()
}
function persist() {
  autosave = p.play
  if (!save(slot, p)) note('Storage unavailable. Keep this window open.', 5000)
}
function start(s: typeof p, n: number, isNew: boolean) {
  if (!init()) return
  if (!world) world = city(scene)
  actors.clear()
  p = s
  slot = n
  playing = true
  hero = new Player(actors, p)
  life = new Life(actors, hero, note)
  world.chips.forEach((v, i) => (v.visible = !p.tokens.includes(i)))
  marker = makeMarker()
  activity = -1
  stage = 0
  way = undefined
  lastTick = -1
  autosave = p.play
  stepTime = p.play
  introTime = isNew ? 18 : 0
  hero.step(0, input, camera)
  weather = world.update(p.time, camera, 1)
  renderer.render(scene, camera)
  if (p.mission === 9 && p.step === 0) life.crime(p.crew === 1 ? 2 : 4, true)
  if (isNew) {
    persist()
    brief()
  } else play()
}
function play() {
  modeSet('play')
  last = performance.now()
  sound(hero.car?.speed, life.heat)
}
function pause() {
  persist()
  panel(
    'pause',
    'On paws',
    () =>
      '<small>Slot ' +
      (slot + 1) +
      ' &nbsp; / &nbsp; ' +
      districts[district(p)] +
      '</small><div class="tiles">' +
      btn('Resume', play, 'btn primary') +
      btn('Map', atlas) +
      btn('Phone', phone) +
      btn('Wardrobe', () => style(true)) +
      btn('Settings', settings) +
      btn('Stats', stats) +
      btn('Field guide', guide) +
      btn('Return home', recover) +
      btn('Save & quit', () => {
        persist()
        home()
      }) +
      '</div><p>Progress saves at checkpoints and every 12 seconds. Return home takes you back to Alley HQ on foot.</p>',
    undefined,
    true,
  )
}
function recover() {
  hero.car = undefined
  hero.vy = hero.vx = hero.vz = hero.yaw = 0
  Object.assign(p, { x: -3, z: 96, y: 0, car: -1 })
  life.hiding = false
  life.escape()
  life.clearFight()
  play()
}
function stats() {
  panel(
    'stats',
    'Rap sheet',
    () =>
      '<p>' +
      p.stolen +
      ' rides taken • ' +
      p.escapes +
      ' escapes • $' +
      p.damage +
      ' in damages<br>' +
      p.medals.length +
      ' gold medals • ' +
      p.jobs.length +
      '/10 side jobs • ' +
      p.tokens.length +
      '/50 coins<br>' +
      p.properties.length +
      ' properties • ' +
      Math.floor(p.play / 60) +
      ' min played' +
      (p.best ? '<br>Best lap • ' + p.best.toFixed(2) + 's' : '') +
      '</p>' +
      perks
        .map(
          (k, i) =>
            '<div class="line"><span style="width:6em">' +
            k +
            '</span>' +
            bar(p.skills[i]) +
            Math.floor(p.skills[i]) +
            '</div>',
        )
        .join('') +
      '<h3>Achievements</h3>' +
      ['First ride', 'Clean getaway', 'Property mogul', 'Paw collector', 'The new boss']
        .map(
          (k, i) =>
            '<p>' +
            ([p.stolen, p.escapes, p.properties.length >= 5, p.tokens.length === 50, p.ending][i]
              ? '★ '
              : '☆ ') +
            k +
            '</p>',
        )
        .join(''),
    pause,
  )
}
function guide() {
  panel(
    'guide',
    'Street smarts',
    () =>
      '<p>' +
      key('Forward') +
      ' Move with WASD. Drag to turn, or click the city for mouse look. Arrow keys rotate too. Hold ' +
      key('Sprint') +
      ' to dash and ' +
      key('Jump') +
      ' to climb walls and trees.</p><p>' +
      key('Interact') +
      ' Use gold objectives, enter shops, or hide in crates. ' +
      key('Vehicle') +
      ' Take a ride. Hold jump to drift. ' +
      key('Meow') +
      ' Beg for cash.</p><p>' +
      key('Attack') +
      ' Swipe nearby targets, pounce in midair or fire. ' +
      key('Aim') +
      ' Aim. ' +
      key('Wheel') +
      ' Swap gear. ' +
      key('Dodge') +
      ' Dodge. ' +
      key('Special') +
      ' Special.</p><p>Stay out of sight until the search ends. Kill your speed before tight turns. If stuck, use Return home in Pause.</p><p>Blue dots are police. Red dots are enemies. White dots are vehicles. Green dots are venues. Gold is your job.</p>',
    pause,
  )
}
function brief() {
  const s = stories[p.mission]
  if (!s) {
    play()
    return
  }
  panel(
    'brief',
    '',
    () =>
      '<small>Act ' +
      ['I', 'II', 'III'][Math.floor(p.mission / 4)] +
      ' &nbsp; / &nbsp; Mission ' +
      (p.mission + 1) +
      ' of 12</small><h1 style="margin-top:.28em">' +
      s[0] +
      '</h1><h3>' +
      s[1] +
      '</h3><p>“' +
      s[2] +
      '”</p>' +
      (p.mission === 0
        ? '<p>WASD to move • Drag to look • Shift to sprint<br>Follow the gold marker. Esc opens your field guide.</p>'
        : '') +
      '<small>★ Gold &nbsp; / &nbsp; Finish in ' +
      limit() +
      's</small><div class="actions">' +
      btn('Let’s go ' + icon('next'), play, 'btn primary') +
      '</div>',
  )
}
function limit() {
  return [45, 28, 65, 82, 90, 42, 98, 80, 62, 80, 95, 70][p.mission]
}
function current(): Goal | undefined {
  const g = activity < 0 ? goal(p) : errand(activity, stage)
  if (g?.y === -1) g.y = wall(g, 0)?.h || 0
  return g
}
function atlas() {
  panel(
    'map',
    'Port Clawdia',
    () =>
      '<canvas id="atlas" width="1296" height="972"></canvas><div class="line"><small>Click to route • Gold mission • Mint venue • White vehicle</small>' +
      btn('Clear pin', () => {
        way = undefined
        atlas()
      }) +
      btn('Back', play) +
      '</div>',
    undefined,
    true,
  )
  const c = $('atlas') as HTMLCanvasElement
  map(c, hero, life, current(), way, true)
  c.onclick = (e) => {
    way = { x: (e.offsetX / c.clientWidth - 0.5) * 432, z: (e.offsetY / c.clientHeight - 0.5) * 324 }
    play()
  }
}
function phone() {
  panel(
    'phone',
    'Pawphone',
    () =>
      '<small>' +
      String(Math.floor(p.time / 60) % 24).padStart(2, '0') +
      ':' +
      String(Math.floor(p.time % 60)).padStart(2, '0') +
      ' • ' +
      districts[district(p)] +
      '</small><div class="tiles">' +
      btn('Map', atlas) +
      btn('Story', () => {
        activity = -1
        life.clearFight()
        brief()
      }) +
      btn('Jobs', jobList) +
      btn('Gear', gear) +
      btn('Venues', venues) +
      btn('Stats', stats) +
      btn('Selfie', selfie) +
      btn('Wire', feed) +
      btn('Field guide', guide) +
      '</div><h3>' +
      title() +
      '</h3><p>' +
      (current()?.text || finales[p.ending]) +
      '</p>',
    play,
  )
}
function selfie() {
  const old = hero.yaw
  hero.yaw = hero.face + PI
  hero.step(0, input, camera)
  renderer.render(scene, camera)
  const href = canvas.toDataURL('image/png')
  hero.yaw = old
  panel(
    'selfie',
    'Wish you were here',
    () =>
      '<img style="width:100%" src="' +
      href +
      '"><div class="actions">' +
      btn('Save photo', () => {
        const a = document.createElement('a')
        a.href = href
        a.download = 'Port-Clawdia.png'
        a.click()
      }) +
      '</div>',
    phone,
  )
}
function feed() {
  panel(
    'feed',
    'The wire',
    () =>
      '<h3>@portwatch</h3><p>' +
      p.stolen +
      ' vehicles reported missing. Police investigating one very short suspect.</p><h3>@dot</h3><p>' +
      (stories[p.mission]?.[2] || finales[p.ending]) +
      '</p><h3>@payday</h3><p>Your properties earn $' +
      p.properties.length * 35 +
      ' per minute.</p>',
    phone,
  )
}
function venues() {
  panel(
    'venues',
    'City directory',
    () =>
      '<p>Set a waypoint to a venue. Walk into its open storefront and press ' +
      label('Interact') +
      '.</p><div class="tiles">' +
      places
        .map((v) =>
          btn(v.name, () => {
            way = v
            play()
          }),
        )
        .join('') +
      '</div>',
    phone,
  )
}
function jobList() {
  panel(
    'jobs',
    'Hustles',
    () =>
      '<p>Taking a job pauses the story. Return to Story on your phone to pick it back up.</p><div class="tiles">' +
      [...jobs.map((j) => j[0]), 'Street race', 'Roof run', 'Go fishing']
        .map((s, i) =>
          btn((p.jobs.includes(i) ? '★ ' : '') + s, () => {
            activity = i
            stage = elapsed = 0
            life.clearFight()
            way = undefined
            play()
          }),
        )
        .join('') +
      '</div>',
    phone,
    true,
  )
}
function gear() {
  panel(
    'gear',
    'Gear bag',
    () =>
      '<div class="tiles">' +
      p.weapons
        .map((i) =>
          btn(
            guns[i] + (i ? ' × ' + p.ammo[i] : ''),
            () => {
              life.weapon = i
              play()
            },
            life.weapon === i ? 'btn selected' : 'btn',
          ),
        )
        .join('') +
      '</div><p>Find more gear inside the Salty Paw.</p>',
    play,
  )
}
function price(n: number) {
  return Math.floor(n * (p.look.id === 1 ? 0.75 : 1))
}
function buy(n: number, fn: Action) {
  if (p.cash < price(n)) {
    note('Short by $' + (price(n) - p.cash))
    return
  }
  p.cash -= price(n)
  fx('cash')
  fn()
  persist()
}
function shop(i: number) {
  const v = places[i],
    owned = p.properties.includes(i)
  panel(
    'shop',
    v.name,
    () =>
      '<small>Balance &nbsp; $' +
      p.cash +
      '</small><div class="actions">' +
      (v.cost && !owned
        ? btn('Buy property $' + price(v.cost), () =>
            buy(v.cost, () => {
              p.properties.push(i)
              shop(i)
            }),
          )
        : '') +
      (i === 0 || owned
        ? btn('Nap & save', () => {
            p.time += 360
            p.hp = 100
            life.escape()
            persist()
            play()
            note('Six hours later…')
          }) + btn('Wardrobe', () => style(true))
        : '') +
      (i === 6 || i === 2
        ? btn('Full health $' + price(15), () =>
            buy(15, () => {
              p.hp = 100
              play()
            }),
          )
        : '') +
      (i === 5
        ? btn('Repair $' + price(45), () => {
            const c = hero.car || life.nearCar()
            if (!c) return note('Bring a car closer')
            buy(45, () => {
              c.hp = 100
              play()
            })
          }) +
          btn('Repaint $' + price(25), () => {
            const c = hero.car || life.nearCar()
            if (!c) return note('Bring a car closer')
            buy(25, () => {
              p.paint = (p.paint + 1) % paints.length
              c.model.body.material = mat(paints[p.paint])
              life.escape()
              play()
            })
          })
        : '') +
      (i === 4 ? btn('Dance battle', dance) : '') +
      btn('Rob register', () => {
        if (life.storm > 0) {
          note('Empty till')
          return
        }
        life.storm = 50
        p.cash += 120
        fx('cash')
        life.crime(2, true)
        play()
      }) +
      '</div>' +
      (i === 1
        ? '<h3>Gear</h3><div class="tiles">' +
          guns
            .slice(1)
            .map((s, k) => {
              let j = k + 1,
                own = p.weapons.includes(j),
                n = own ? 25 : costs[j]
              return btn(s + (own ? ' +20' : '') + ' $' + price(n), () =>
                buy(n, () => {
                  if (!own) p.weapons.push(j)
                  p.ammo[j] += 20
                  life.weapon = j
                  shop(i)
                }),
              )
            })
            .join('') +
          '</div>'
        : '') +
      (i === 5
        ? '<h3>Garage</h3><div class="tiles">' +
          rides
            .slice(0, 6)
            .map((s, k) => {
              const n = p.owned.includes(k) ? 0 : 220 + k * 90
              return btn(s + ' $' + price(n), () =>
                buy(n, () => {
                  if (n) p.owned.push(k)
                  const existing = life.cars.find((car) => car.owned && car.type === k)
                  if (existing && hero.car === existing) {
                    play()
                    note('Already driving this ride')
                    return
                  }
                  const c = existing || new Car(actors, k, -72, 52, PI / 2, p.paint)
                  if (!existing) {
                    c.stolen = true
                    c.owned = true
                    life.cars.push(c)
                  }
                  Object.assign(c, { x: -72, z: 52, yaw: PI / 2, speed: 0, vx: 0, vz: 0 })
                  c.sync(0)
                  play()
                  note('Your ride is parked out front')
                }),
              )
            })
            .join('') +
          '</div>'
        : ''),
    play,
  )
}
function dance() {
  let count = 0,
    score = 0
  panel(
    'dance',
    'Velvet Room',
    () =>
      '<p>Click on the beat when the bar is gold. Hit five of eight to win $100.</p><div class="bar"><div id="beat"></div></div><div class="actions">' +
      btn('Dance', () => {
        const v = Math.abs(sin(((performance.now() - fishStart) * PI) / 750))
        if (v > 0.91) score++
        if (++count === 8) {
          if (score >= 5) p.cash += 100
          play()
          note(score + ' / 8 beats' + (score >= 5 ? '  +$100' : ''))
        } else $('count').textContent = score + ' / ' + count
      }) +
      '<span id="count">0 / 0</span></div>',
    play,
  )
  fishStart = performance.now()
}
function title() {
  return activity >= 0
    ? jobs[activity]?.[0] || ['Street race', 'Roof run', 'Fishing'][activity - 10]
    : stories[p.mission]?.[0] || 'Free roam'
}
function finish() {
  fx('cash')
  if (activity >= 0) {
    stage++
    if (!errand(activity, stage)) {
      let prize = activity === 12 ? 55 : activity === 10 ? Math.round(Math.max(80, 450 - elapsed * 3)) : 125
      if (activity === 10) p.best = p.best ? Math.min(p.best, elapsed) : elapsed
      if (!p.jobs.includes(activity)) p.jobs.push(activity)
      note(title() + ' • ' + elapsed.toFixed(1) + 's  +$' + prize)
      p.cash += prize
      activity = -1
      stage = 0
    }
  } else {
    if (p.mission === 3 && p.step === 0) stepTime = p.play
    p.step++
    if (!goal(p)) {
      let gold = p.play - stepTime <= limit()
      if (gold) p.medals.push(p.mission)
      const prize = 100 + p.mission * 25 + (gold ? 50 : 0)
      p.cash += prize
      p.mission++
      p.step = 0
      stepTime = p.play
      note((gold ? '★ Gold' : 'Job done') + '  +$' + prize)
      if (p.mission === 9) {
        life.crime(p.crew === 1 ? 2 : 4, true)
      }
      if (p.mission < 12) brief()
      else
        panel(
          'ending',
          p.ending === 1 ? 'The people’s cat' : 'The landlord',
          () =>
            '<h3>Port Clawdia • Epilogue</h3><p>' +
            finales[p.ending] +
            '</p><p>12 missions complete • ' +
            p.medals.length +
            ' gold medals</p><div class="actions">' +
            btn('Keep exploring', play, 'btn primary') +
            btn('Save & quit', home) +
            '</div>',
        )
    }
  }
  persist()
}
function useGoal(g: Goal) {
  switch (g.kind) {
    case 'crew':
    case 'plan':
    case 'end': {
      const [a, b] =
        g.kind === 'crew'
          ? ['Koi • Less heat', 'Dot • +30 ammo']
          : g.kind === 'plan'
            ? ['Sneak in', 'Go loud']
            : ['Give it away', 'Keep the deed']
      panel(
        'choice',
        title(),
        () =>
          '<p>' +
          g.text +
          '</p><div class="actions">' +
          [a, b]
            .map((s, j) =>
              btn(s, () => {
                if (g.kind === 'crew') {
                  p.crew = j + 1
                  if (j) p.ammo[1] += 30
                }
                if (g.kind === 'plan') {
                  p.approach = j + 1
                  if (j) life.crime(2, true)
                }
                if (g.kind === 'end') p.ending = j + 1
                play()
                finish()
              }),
            )
            .join('') +
          '</div>',
        play,
      )
      return
    }
    case 'vault':
    case 'fish':
      fishStart = performance.now()
      panel(
        'timing',
        g.kind === 'fish' ? 'Reel it in' : 'Crack the vault',
        () =>
          '<p>Press when the bar turns gold.</p><div class="bar"><div id="beat"></div></div><div class="actions">' +
          btn(
            g.kind === 'fish' ? 'Reel' : 'Unlock',
            () => {
              if (Math.abs(sin(((performance.now() - fishStart) * PI) / 1250)) > 0.85) {
                play()
                finish()
              } else note('Missed • Try again', 750)
            },
            'btn primary',
          ) +
          '</div>',
        play,
      )
      return
    default:
      finish()
  }
}
function makeMarker() {
  const o = group(actors)
  const m = new T.Mesh(new T.TorusGeometry(1.42, 0.067, 6, 40), new T.MeshBasicMaterial({ color: 0xffdf41 }))
  m.rotation.x = PI / 2
  o.add(m)
  return o
}
let marker: T.Group
function objectives() {
  const g = current(),
    car = hero.car,
    press = input.tap('Interact')
  if (activity < 0 && p.mission === 3 && p.step === 1 && p.play - stepTime > limit()) {
    p.step = 0
    stepTime = p.play
    note('Missed the courier • Return to the first gate')
    return ''
  }
  let hint = '',
    used = false
  marker.visible = !!g
  if (g) {
    const d = dist(g, p),
      near = d < (car ? 6 : 3.45) && Math.abs((g.y || 0) - p.y) < 2.4
    marker.position.set(g.x, (g.y || 0) + 0.26, g.z)
    if (g.kind === 'fight' || g.kind === 'boss') {
      if (d < 26 && !life.fighting) life.spawnFight(g, g.kind === 'boss')
      if (life.fighting && !life.people.some((n) => n.kind === 2 && n.hp > 0)) {
        life.clearFight()
        finish()
      } else if (d < 18) {
        used = true
        hint = key('Attack') + ' Attack &nbsp; ' + key('Wheel') + ' Gear &nbsp; ' + key('Dodge') + ' Dodge'
      }
    } else if (g.kind === 'escape') {
      marker.visible = false
      if (!life.heat) finish()
      else if (!life.props.some((q) => q.crate && dist(q, p) < 2.4))
        hint = 'Lose sight • Use a rooftop or outrun the dogs'
    } else if (g.kind === 'car') {
      if (car) finish()
      else hint = key('Vehicle') + ' Take a ride'
    } else if (g.kind === 'smash') {
      const crate = life.props.find((o) => o.crate && o.x === 30)!
      if (crate.down) finish()
      else if (near) hint = key('Attack') + ' Smash'
    } else if (g.kind === 'reach' || g.kind === 'drive') {
      if (near && (g.kind === 'reach' || car)) finish()
      else if (near) hint = 'Bring a vehicle'
    } else if (near) {
      if (g.kind === 'taxi' && !car) hint = 'Bring a vehicle'
      else if (g.kind === 'sneak' && (car || !input.get('Crouch'))) hint = 'On foot • Hold ' + key('Crouch')
      else {
        hint = key('Interact') + ' ' + g.text
        if (press) {
          used = true
          useGoal(g)
        }
      }
    }
  }
  if (mode !== 'play') return ''
  const venue = places.find((v) => dist(p, v) < (car ? 7 : 4.5) && p.y < 2),
    prop = life.props.find((q) => q.crate && !q.down && dist(q, p) < 2.4)
  if (!used && !hint && venue) {
    hint = key('Interact') + ' ' + venue.name
    if (press && !life.fighting) shop(venue.i)
  } else if (!used && !hint && prop && !car) {
    hint = key('Interact') + (life.hiding ? ' Leave box' : ' Hide in box')
    if (press) life.hiding = !life.hiding
  } else if (!hint && life.nearCar() && !car) hint = key('Vehicle') + ' Take ' + rides[life.nearCar()!.type]
  else if (!hint && life.nearPerson() && !life.nearPerson()!.paid)
    hint = key('Meow') + ' Beg &nbsp; ' + key('Interact') + ' Pickpocket'
  if (press && !used && !venue && !prop && life.nearPerson() && !life.nearPerson()!.paid) {
    life.nearPerson()!.paid = true
    life.crime()
    p.cash += 25
    fx('cash')
  }
  if (!hint && hero.climbing) hint = 'Climbing • Hold ' + key('Jump')
  if (!hint && introTime > 0 && !car)
    hint = 'WASD Move &nbsp; • &nbsp; Drag to look &nbsp; • &nbsp; ' + key('Jump') + ' Jump / climb'
  if (way && dist(p, way) < 4) way = undefined
  return hint
}
let arrows = new Set<string>()
function tick(dt: number) {
  input.poll()
  if (input.tap('Pause')) return pause()
  if (input.tap('Map')) return atlas()
  if (input.tap('Phone')) return phone()
  if (input.tap('Wheel')) return gear()
  if (input.tap('Vehicle')) life.interactCar()
  input.dx += (+arrows.has('ArrowRight') - +arrows.has('ArrowLeft')) * dt * 720
  input.dy += (+arrows.has('ArrowDown') - +arrows.has('ArrowUp')) * dt * 570
  if (Math.floor(p.play / 60) !== Math.floor((p.play + dt) / 60) && p.properties.length) {
    let profit = p.properties.length * 35
    p.cash += profit
    note('Business income +$' + profit)
  }
  p.play += dt
  p.time += dt
  if (activity >= 0) stepTime += dt
  elapsed += dt
  introTime -= dt
  life.storm -= dt
  hero.step(dt, input, camera)
  life.step(dt, input)
  const hint = objectives()
  input.end()
  if (mode !== 'play') return
  if (p.hp <= 0) {
    p.lives--
    const fee = p.lives ? 40 : 200
    p.cash = Math.max(0, p.cash - fee)
    if (!p.lives) p.lives = 9
    p.hp = 100
    recover()
    p.x = -24
    p.z = 9
    persist()
    note('Back at the vet • Fee $' + fee)
    return
  }
  tokens.forEach((q, j) => {
    if (world.chips[j].visible && dist(p, q) < 1.65 && p.y < 2) {
      world.chips[j].visible = false
      p.tokens.push(j)
      life.effects.burst(p, 0xffda23, 16)
      p.cash += 25
      fx('cash')
      note('Paw coin  ' + p.tokens.length + ' / 50   +$25')
    }
  })
  if (p.play - autosave >= 12) persist()
  weather = world.update(p.time, camera, options.quality === 0 ? 0.75 : 1)
  if (p.play - lastTick > 0.065 || lastTick > p.play) {
    hud(
      hero,
      life,
      camera,
      title() +
        (activity >= 10 && activity < 12
          ? ' • ' + elapsed.toFixed(1) + 's'
          : activity === -1 && p.mission === 3 && p.step === 1
            ? ' • ' + Math.ceil(limit() - p.play + stepTime) + 's'
            : ''),
      weather,
      hint,
      current()?.kind === 'escape' ? { ...current()!, x: p.x, z: p.z } : current(),
      way,
    )
    lastTick = p.play
    $('reticle').hidden = !input.get('Aim')
    sound(hero.car?.speed, life.heat)
  }
}
function frame(now: number) {
  requestAnimationFrame(frame)
  if (mode === 'timing' || mode === 'dance') {
    const dance = mode === 'dance',
      v = Math.abs(sin(((now - fishStart) * PI) / (dance ? 750 : 1250)))
    $('beat').style.width = v * 100 + '%'
    $('beat').style.background = v > (dance ? 0.91 : 0.85) ? '#ffdd48' : '#54ffe0'
  }
  if (now - last < 1000 / options.fps - 0.8) return
  const dt = clamp((now - last) / 1000, 0, 0.16)
  last = now
  clock += dt
  if (mode === 'pick') {
    stand.rotation.y += dt * 0.44
    model.tick(clock, 0, 0)
    renderer.render(preview, lens)
  } else if (mode === 'play') {
    // Keep collisions and jump buffering consistent at low frame rates.
    const steps = Math.ceil(dt * 60)
    for (let j = 0; j < steps && mode === 'play'; j++) tick(dt / steps)
    if (mode === 'play') renderer.render(scene, camera)
  }
}
function back() {
  if (mode === 'home') return
  if (mode === 'pick' || mode === 'slots' || mode === 'credits') return home()
  if (mode === 'controls') return settings()
  if (mode === 'settings') return playing ? pause() : home()
  if (mode === 'style' && !playing) return choose()
  if (playing) play()
  else home()
}
window.addEventListener('keydown', (e) => {
  if (binding) {
    e.preventDefault()
    bind(e.code)
    return
  }
  if (e.code === 'Tab' || e.code === 'Space' || e.code.startsWith('Arrow')) e.preventDefault()
  if (e.repeat) return
  if (mode === 'play') {
    if (e.code === 'Escape') {
      pause()
      return
    }
    arrows.add(e.code)
    input.key(e.code, true)
    return
  }
  if (
    e.code === 'Escape' ||
    (playing &&
      ((mode === 'map' && e.code === keys.Map) ||
        (mode === 'phone' && e.code === keys.Phone) ||
        (mode === 'gear' && e.code === keys.Wheel)))
  ) {
    back()
    return
  }
  const list = [...ui.querySelectorAll<HTMLButtonElement>(mode === 'home' ? 'nav button' : 'button')]
  let i = list.indexOf(document.activeElement as HTMLButtonElement)
  if (e.code.startsWith('Arrow') && list.length) {
    const d = ['ArrowUp', 'ArrowLeft'].includes(e.code) ? -1 : 1
    list[i < 0 ? 0 : (i + d + list.length) % list.length].focus()
  }
  if (e.code === 'Enter' && i >= 0) {
    e.preventDefault()
    list[i].click()
    return
  }
  if (e.code === 'Enter' && i < 0) {
    e.preventDefault()
    ;(ui.querySelector<HTMLButtonElement>('.primary') || list[0])?.click()
  }
})
window.addEventListener('keyup', (e) => {
  arrows.delete(e.code)
  input.key(e.code, false)
})
window.oncontextmenu = (e) => e.preventDefault()
let dragging = false,
  moved = false
window.addEventListener('mousedown', (e) => {
  if (binding) {
    bind('Mouse' + e.button)
    return
  }
  if (mode !== 'play') return
  if (e.button === 0 && !document.pointerLockElement) {
    dragging = true
    moved = false
  } else input.key('Mouse' + e.button, true)
})
window.addEventListener('mousemove', (e) => {
  if (mode !== 'play' || (!document.pointerLockElement && !dragging)) return
  if (Math.abs(e.movementX) + Math.abs(e.movementY) > 1) moved = true
  input.dx += e.movementX
  input.dy += e.movementY
})
window.addEventListener('mouseup', (e) => {
  if (dragging && mode === 'play' && !moved) {
    input.key('Mouse0', true)
    canvas.requestPointerLock?.()?.catch(() => {})
  }
  dragging = false
  input.key('Mouse' + e.button, false)
})
window.addEventListener('blur', () => {
  arrows.clear()
  dragging = false
  if (mode === 'play') pause()
})
window.addEventListener('pagehide', () => {
  if (playing) persist()
})
let padPrev: boolean[] = []
function padFrame() {
  requestAnimationFrame(padFrame)
  const pad = navigator.getGamepads?.()[0]
  if (!pad) return
  pad.buttons.forEach((b, j) => {
    if (!!padPrev[j] === b.pressed) return
    padPrev[j] = b.pressed
    const action = [
      'Jump',
      'Dodge',
      'Interact',
      'Vehicle',
      'Aim',
      'Special',
      'Crouch',
      'Attack',
      'Map',
      'Pause',
      'Sprint',
      'Meow',
      'Phone',
      'Wheel',
    ][j]
    if (mode === 'play' && action) input.key(keys[action], b.pressed)
    else if (b.pressed) {
      const code = (
        {
          0: 'Enter',
          1: 'Escape',
          9: 'Escape',
          12: 'ArrowUp',
          13: 'ArrowDown',
          14: 'ArrowLeft',
          15: 'ArrowRight',
        } as Record<number, string>
      )[j]
      if (code) window.dispatchEvent(new KeyboardEvent('keydown', { code }))
    }
  })
}
bay()
home()
requestAnimationFrame(frame)
padFrame()
