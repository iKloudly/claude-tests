import { chromium } from 'playwright'
import './harness.mjs'
import assert from 'node:assert/strict'
const browser = await chromium.launch({ args: ['--enable-unsafe-swiftshader'] })
try {
  const pg = await browser.newPage({ viewport: { width: 800, height: 500 } })
  const errors = []
  pg.on('pageerror', (e) => errors.push(e.message))
  await pg.goto(new URL('../test-results/check.html', import.meta.url).href)
  await pg.evaluate(() => {
    test.freeze()
    document.querySelector('nav button').click()
    document.querySelector('.primary').click()
    test.play()
    test.step(3)
  })
  const results = await pg.evaluate(() => {
    const { p, input, life, hero } = test.state
    const before = performance.memory?.usedJSHeapSize
    let maxPeople = 0
    for (let minute = 0; minute < 30; minute++) {
      test.step(3600)
      if (!Number.isFinite(p.x + p.z + p.y + p.cash + p.time)) throw Error('Non-finite player state')
      maxPeople = Math.max(maxPeople, life.people.length)
    }
    const duration = p.play,
      after = performance.memory?.usedJSHeapSize
    test.jumpTo(-5, 84)
    life.interactCar()
    life.crime(5, true)
    test.step(4)
    if (!life.interceptor || !life.blockade || !life.heli.visible) throw Error('Five-star response missing')
    const patrol = life.interceptor
    life.escape()
    if (life.cars.some((c) => c === patrol) || life.heat) throw Error('Search did not end')
    p.lives = 1
    p.hp = 0
    test.step(1)
    if (p.lives !== 9 || p.hp !== 100) throw Error('Nine lives reset')
    for (let i = 0; i < 6; i++) {
      p.look.id = i
      hero.dress()
      hero.cool = 0
      input.key('KeyQ', true)
      test.step(1)
      input.clear()
      if (hero.boost < 5) throw Error('Ability failed ' + i)
    }
    test.shop(4)
    ;[...document.querySelectorAll('button')].find((b) => b.textContent === 'Dance battle').click()
    for (let j = 0; j < 8; j++) {
      test.beat()
      document.querySelector('.panel button').click()
    }
    if (test.state.mode !== 'play') throw Error('Dance did not exit')
    return { duration, maxPeople, before, after }
  })
  console.log('Accelerated simulation, pursuit, abilities, dance, vet', results)
  assert.ok(results.duration >= 1800)
  assert.deepEqual(errors, [])
} finally {
  await browser.close()
}
