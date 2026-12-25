export const $ = (id: string) => document.getElementById(id)!
export function bay() {
  const c = $('bay') as HTMLCanvasElement,
    w = (c.width = 1800),
    h = (c.height = 1000),
    g = c.getContext('2d')!
  let seed = 3792
  const r = () => (seed = (seed * 16807) % 2147483647) / 2147483647
  const grad = (y: number, ...a: string[]) => {
    let f = g.createLinearGradient(0, y, 0, h)
    a.forEach((s, i) => f.addColorStop(i / (a.length - 1), s))
    return f
  }
  g.fillStyle = grad(
    0,
    '#271969',
    '#7544ab',
    '#ec5496',
    '#ff8973',
    '#ffe390',
    '#f74f8f',
    '#321856',
    '#111235',
  )
  g.fillRect(0, 0, w, h)
  let glow = g.createRadialGradient(973, 425, 40, 973, 425, 510)
  glow.addColorStop(0, '#fffca4')
  glow.addColorStop(0.5, '#ffad455e')
  glow.addColorStop(1, '#fd295500')
  g.fillStyle = glow
  g.fillRect(0, 0, w, h)
  g.fillStyle = '#fff6df'
  for (let i = 0; i < 140; i++) {
    let x = r() * w,
      y = r() * 300,
      s = r() ** 5 * 5
    g.fillRect(x, y, 2, 2)
    g.fillRect(x - s, y, 2 * s, 1)
    g.fillRect(x, y - 1.6 * s, 1, 3.2 * s)
  }
  g.save()
  g.beginPath()
  g.arc(973, 420, 203, 0, 7)
  g.clip()
  g.fillStyle = grad(210, '#fffce1', '#ffeb81', '#ff7266', '#ff3981')
  g.fillRect(745, 200, 440, 184)
  for (let j = 0; j < 11; j++) g.fillRect(745, 386 + j * 25, 440, 23 - j * 1.85)
  g.restore()
  for (let i = 0; i < 34; i++) {
    let x = r() * w,
      y = 210 + r() * 350
    g.fillStyle = '#ffe09450'
    g.beginPath()
    g.moveTo(x - 126, y)
    g.lineTo(x + 80, y)
    g.lineTo(x, y - 5)
    g.fill()
  }
  for (let i = 0; i < 6; i++) {
    let x = 790 + r() * 218,
      y = 110 + r() * 109,
      s = r() * 8 + 6
    g.fillStyle = '#391942'
    g.beginPath()
    g.moveTo(x - s, y)
    g.quadraticCurveTo(x, y - 2, x, y + 4)
    g.quadraticCurveTo(x + s * 0.2, y - s * 0.7, x + s * 1.4, y - s * 0.7)
    g.lineTo(x, y + 9)
    g.fill()
  }
  function palm(x: number, y: number, s: number, t: number, ink: string) {
    g.save()
    g.translate(x, y)
    g.scale(s, s)
    g.rotate(t)
    g.fillStyle = ink
    g.beginPath()
    g.moveTo(-8, 0)
    g.quadraticCurveTo(-60, 200, -16, 550)
    g.lineTo(31, 550)
    g.quadraticCurveTo(-48, 250, 9, 0)
    g.fill()
    for (let i = 0; i < 12; i++) {
      g.save()
      g.rotate(i * 0.53 + r() * 0.25)
      g.scale(0.54 + r() * 0.7, 0.7 + r() * 0.7)
      g.beginPath()
      g.moveTo(0, 0)
      g.bezierCurveTo(40, -62, 160, -60, 215, 18)
      for (let k = 19; k > 0; k--) {
        let x = k * 10,
          y = 0.004 * (x - 94) ** 2 - 13
        g.lineTo(x, y + 8 * r())
        if (r() < 0.52) g.lineTo(x - 15, y - 22)
      }
      g.fill()
      g.restore()
    }
    g.restore()
  }
  for (let j = 0; j < 3; j++) {
    for (let x = -10; x < w; ) {
      let width = 15 + r() * 65,
        height = (20 + r() ** 1.6 * (130 + Math.min(1, Math.abs(x - 940) / 330) * 211)) * (1 - j * 0.18),
        y = 640 - height
      g.fillStyle = ['#aa4981', '#63337e', '#30205c'][j]
      g.fillRect(x, y, width, height + 3)
      g.fillRect(x + 6, y - 10, width * 0.58, 12)
      if (r() < 0.32) g.fillRect(x + 12, y - 46, 3, 48)
      for (let dx = x + 5; dx < x + width - 4; dx += 10)
        for (let dy = y + 8; dy < 630; dy += 14)
          if (r() < 0.32) {
            g.fillStyle = r() < 0.6 ? '#ffb369' : '#ff678b'
            g.fillRect(dx, dy, 4, 6)
          }
      x += width + r() * 9
    }
  }
  g.fillStyle = grad(640, '#f76196', '#562171', '#18133e')
  g.fillRect(0, 640, w, 360)
  for (let i = 0; i < 660; i++) {
    let x = r() * w,
      y = 641 + r() * 360
    g.fillStyle = Math.abs(x - 935) < r() * 200 ? '#ffbd61ab' : r() > 0.5 ? '#ff8fb879' : '#38126488'
    g.fillRect(x, y, r() * 82, 1 + r() * 5)
  }
  for (let i = 0; i < 16; i++) palm(r() * w, 520 + r() * 68, r() * 0.22 + 0.08, r() * 0.5 - 0.25, '#231949')
  palm(687, 461, 0.48, 0.28, '#191439')
  palm(157, 124, 1.64, 0.27, '#171439')
  palm(1610, 57, 1.32, -0.3, '#151232')
  g.fillStyle = grad(605, '#23144400', '#110f32')
  g.fillRect(0, 605, w, 395)
  for (let i = 0; i < 8; i++) palm(r() * 680 - 50, 948 + r() * 130, 0.69, -2.3 + r() * 3, '#100e2c')
  let shade = g.createLinearGradient(0, 0, 850, 0)
  shade.addColorStop(0, '#100c36b5')
  shade.addColorStop(1, '#16103500')
  g.fillStyle = shade
  g.fillRect(0, 0, w, h)
}
const glyphs: Record<string, string> = {
  N: 'M0 100V0H29L55 47V0H82V100H53L27 53V100Z',
  I: 'M0 100V0H31V100Z',
  E: 'M0 100V0H70V24H30V39H64V60H30V76H70V100Z',
  L: 'M0 0H31V74H66V100H0Z',
  V: 'M0 0H32L44 63L56 0H88L61 100H26Z',
  S: 'M1 89L12 66Q31 82 46 76Q55 70 30 64Q-3 55 4 23Q15 -16 80 8L68 32Q51 23 36 25Q25 32 50 37Q89 46 80 78Q69 117 1 89Z',
}
function word(w: string, a: number[]) {
  return [...w].map((k, i) => '<path transform="translate(' + a[i] + ' 0)" d="' + glyphs[k] + '"/>').join('')
}
export const logo = `<svg class="logo" viewBox="0 0 460 324" aria-label="Nine Lives, Port Clawdia"><defs><g id="letters" stroke-linejoin="round">
<g transform="translate(50 10) scale(1.17 1.04)">${word('NINE', [0, 89, 127, 216])}</g>
<g transform="translate(33 122)">${word('LIVES', [0, 72, 108, 201, 276])}</g></g>
</defs><g transform="translate(55 20) skewX(-13) rotate(-5 186 115)">
<use href="#letters" stroke="#15112f" stroke-width="20" y="14"/>
<use href="#letters" stroke="#fb256b" stroke-width="6" fill="#fb256b" y="10"/>
<use href="#letters" fill="#fff6d4" stroke="#15112f" stroke-width="9" paint-order="stroke"/>
<g stroke="#15112f" stroke-width="12" paint-order="stroke" fill="#4ffff1">
<text x="92" y="267" font-family="Trebuchet MS,Arial,sans-serif" font-size="40" letter-spacing="-2" font-style="italic" font-weight="1000">PORT CLAWDIA</text></g>
<path d="M84 285Q230 260 406 278Q245 278 84 295" fill="#4ffff1"/>
<path fill="#fffde0" d="M387 -9Q389 12 410 14Q390 15 387 37Q385 16 365 14Q385 13 387 -9M37 87Q39 104 54 106Q39 107 37 125Q35 107 18 106Q35 104 37 87"/>
</g></svg>`
const paths: Record<string, string> = {
  play: 'M7 4L20 12L7 20Z',
  sound: 'M3 9H7L12 5V19L7 15H3ZM16 8Q20 12 16 16M19 5Q26 12 19 19',
  mute: 'M3 9H7L12 5V19L7 15H3ZM17 10L22 15M17 15L22 10',
  full: 'M3 9V4H9M15 4H21V9M21 15V20H15M9 20H3V15',
  settings:
    'M3 7H13M17 7H21M3 17H7M11 17H21M17 7a2 2 0 1 1 -4 0a2 2 0 1 1 4 0M11 17a2 2 0 1 1 -4 0a2 2 0 1 1 4 0',
  credits: 'M12 2L15 9L22 10L17 15L18 22L12 18L6 22L7 15L2 10L9 9Z',
  next: 'M8 5L15 12L8 19',
  back: 'M20 12H4L11 5M4 12L11 19',
}
export const icon = (s: string) =>
  `<svg viewBox="0 0 24 24" aria-hidden="true"><path d="${paths[s]}" fill="${s === 'play' ? 'currentColor' : 'none'}" stroke="currentColor" stroke-linecap="round" stroke-linejoin="round" stroke-width="2.3"/></svg>`
