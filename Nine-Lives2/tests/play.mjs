import { chromium } from 'playwright'
import assert from 'node:assert/strict'
import { copyFileSync, mkdirSync } from 'node:fs'
mkdirSync('test-results', { recursive: true })
copyFileSync('index.html', 'test-results/standalone.html')
const browser = await chromium.launch({ args: ['--enable-unsafe-swiftshader'] })
try {
  const p = await browser.newPage({ viewport: { width: 1366, height: 768 }, offline: true })
  const errors = []
  p.on('response', (r) => {
    if (/^https?:/.test(r.url())) errors.push(r.url())
  })
  p.on('pageerror', (e) => errors.push(e.message))
  await p.addInitScript(() => {
    window.framesSeen = 0
    window.audioPlayed = false
    const OriginalAudio = window.Audio
    window.Audio = function (...args) {
      const a = new OriginalAudio(...args)
      a.addEventListener('playing', () => (window.audioPlayed = true))
      return a
    }
    const counter = () => {
      window.framesSeen++
      requestAnimationFrame(counter)
    }
    requestAnimationFrame(counter)
  })
  const start = Date.now()
  await p.goto(new URL('../test-results/standalone.html', import.meta.url).href)
  const shot = (name) => p.screenshot({ path: 'test-results/' + name + '.jpg', quality: 92 })
  await shot('title')
  console.log('Title visible in', Date.now() - start, 'ms')
  await p.getByText('Settings').click()
  await p.getByText('Controls').click()
  await p.locator('.key').first().click()
  await p.keyboard.press('i')
  assert.equal(await p.locator('.key').first().textContent(), 'I')
  await p.locator('.key').first().click()
  await p.keyboard.press('w')
  await p.keyboard.press('Escape')
  await p.keyboard.press('Escape')
  await p.getByText('New game').click()
  await p.waitForTimeout(400)
  await shot('pick')
  for (const name of ['Duchess', 'Shadow', 'Tank', 'Miso', 'Pharaoh', 'Biscuit'])
    await p.locator('.tiles').getByText(name).click()
  await p.getByText('Style', { exact: true }).click()
  await p.locator('#hat').selectOption('2')
  await p.getByText('Apply look').click()
  await p.getByText('Hit the streets').click()
  await shot('brief')
  await p.locator('.primary').click()
  await p.waitForTimeout(1300)
  await shot('play')
  await p.keyboard.down('w')
  const frames = await p.evaluate(() => [performance.now(), window.framesSeen])
  await p.waitForTimeout(2200)
  const stop = await p.evaluate(() => [performance.now(), window.framesSeen])
  console.log(
    'Software WebGL, measured animation callbacks/s:',
    ((1000 * (stop[1] - frames[1])) / (stop[0] - frames[0])).toFixed(1),
  )
  await p.keyboard.up('w')
  await shot('move')
  await p.keyboard.press('m')
  await p.locator('#atlas').waitFor()
  await shot('map')
  await p.locator('#atlas').click()
  await p.keyboard.press('Escape')
  await p.getByText('Save & quit').click()
  await p.reload()
  await p.getByText('Continue').click()
  await p.getByText('Play', { exact: true }).click()
  await p.locator('#status').waitFor()
  const save = await p.evaluate(() => JSON.parse(localStorage.getItem('port2:0')))
  assert.ok(save.z < 96)
  assert.equal(save.look.hat, 2)
  await p.waitForFunction(() => window.audioPlayed, null, { timeout: 5000 })
  assert.deepEqual(errors, [])
  console.log('Offline file, audio, settings, all six previews, hat, movement, map, pause and reload passed')
} finally {
  await browser.close()
}
