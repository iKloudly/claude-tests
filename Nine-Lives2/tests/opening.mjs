import { chromium } from 'playwright'
import './harness.mjs'
import assert from 'node:assert/strict'
const browser = await chromium.launch({ args: ['--enable-unsafe-swiftshader'] })
try {
  const pg = await browser.newPage({ viewport: { width: 960, height: 600 } })
  const errors = []
  pg.on('pageerror', (e) => errors.push(e))
  await pg.goto(new URL('../test-results/check.html', import.meta.url).href)
  await pg.evaluate(() => {
    test.freeze()
    document.querySelector('nav button').click()
    document.querySelector('.primary').click()
    test.play()
  })
  async function walk(key, seconds) {
    await pg.keyboard.down(key)
    const state = await pg.evaluate(
      (n) => {
        test.step(n)
        const { p, mode } = test.state
        return [p.x, p.z, p.mission, p.step, p.car, mode]
      },
      Math.round(60 * seconds),
    )
    await pg.keyboard.up(key)

    return state
  }
  await walk('w', 6.13)
  await walk('d', 4.08)
  await walk('s', 1.12)
  let state = await walk('e', 0.05)
  assert.equal(state[2], 1)
  await pg.evaluate(() => test.play())
  await walk('w', 1.02)
  await walk('d', 0.88)
  await pg.evaluate(() => {
    test.state.input.key('Mouse0', true)
    test.step(2)
    test.state.input.clear()
  })
  await walk('d', 1.13)
  state = await walk('e', 0.1)
  assert.equal(state[2], 2)
  await pg.evaluate(() => test.play())
  await walk('d', 0.92)
  await walk('s', 1.94)
  state = await walk('f', 0.06)
  assert.notEqual(state[4], -1)
  state = await walk('w', 1.15)
  assert.ok(state[1] < 58)
  await pg.keyboard.press('Escape')
  await pg.evaluate(() => document.querySelectorAll('.tiles button')[8].click())
  await pg.screenshot({ path: 'test-results/resume.jpg' })
  assert.deepEqual(errors, [])
  console.log('First two missions and car theft without teleporting passed')
} finally {
  await browser.close()
}
