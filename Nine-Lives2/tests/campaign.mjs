import { chromium } from 'playwright'
import assert from 'node:assert/strict'
import './harness.mjs'
const browser = await chromium.launch({ args: ['--enable-unsafe-swiftshader'] })
try {
  const page = await browser.newPage({ viewport: { width: 1024, height: 640 } })
  const errors = []
  page.on('pageerror', (e) => errors.push(e))
  page.on('console', (m) => {
    if (m.type() === 'log') console.log(m.text())
  })
  await page.goto(new URL('../test-results/check.html', import.meta.url).href)
  await page.evaluate(() => {
    test.freeze()
    document.querySelector('nav button').click()
    document.querySelector('.primary').click()
    test.play()
  })
  await page.evaluate(() => {
    const { hero, life, p, input } = test.state
    const assert = (x, s) => {
      if (!x) throw Error(s)
    }
    test.step(8)
    input.key('Space', true)
    test.step(17)
    assert(p.y > 1, 'jump')
    input.clear()
    test.step(60)
    input.key('KeyW', true)
    test.step(100)
    input.clear()
    assert(p.z < 88, 'run')
    input.key('KeyF', true)
    test.step()
    input.clear()
    assert(hero.car && p.stolen === 1, 'steal')
    console.log('Car', hero.car.type, 'heat', life.heat)
    input.key('KeyW', true)
    test.step(58)
    input.clear()
    assert(hero.car.speed > 12, 'accelerate')
    test.render()
  })
  await page.screenshot({ path: 'test-results/drive.jpg' })
  await page.evaluate(() => {
    const { hero, life, p, input } = test.state
    test.jumpTo(-24, 87)
    hero.car = undefined
    p.car = -1
    hero.yaw = 0
    input.key('KeyW', true)
    input.key('Space', true)
    test.step(120)
    input.clear()
    if (p.y < 4.9 || p.z > 84) throw Error('climb ' + p.y + ' ' + p.z)
    console.log('Roof reached', p.y, p.z)
    test.step(750)
    if (life.heat) throw Error('escape')
    p.hp = 0
    test.step()
    if (p.lives !== 8 || p.hp !== 100) throw Error('vet')
  })
  await page.evaluate(() => {
    const t = test
    function use(s) {
      const b = [...document.querySelectorAll('button')].find((b) => b.textContent.includes(s))
      if (!b) throw Error('missing ' + s + ' in ' + t.state.mode)
      b.click()
    }
    function next(k) {
      const { p, hero, life, input } = t.state
      for (let j = 0; j < 100; j++) {
        if (t.state.mode === 'ending') break
        if (t.state.mode === 'brief') t.play()
        const g = t.state.current
        if (g.kind === 'end') console.log('Reached finale', p.mission + 1, 'lives', p.lives)
        if (!g) throw Error('missing objective')
        if (hero.car && g.kind !== 'drive' && g.kind !== 'taxi') {
          hero.car = undefined
          p.car = -1
        }
        if (g.kind === 'car' || g.kind === 'drive' || g.kind === 'taxi') {
          if (!hero.car) {
            const car = life.cars[1]
            t.jumpTo(car.x, car.z)
            life.interactCar()
          }
        }
        if (g.kind === 'escape') {
          t.jumpTo(-24, 72, 5)
          t.step(780)
          continue
        }
        if (g.kind !== 'car') t.jumpTo(g.x, g.z, g.y || 0)
        if (g.kind === 'smash') {
          input.key('Mouse0', true)
          t.step(8)
        } else if (g.kind === 'fight' || g.kind === 'boss') {
          t.step()
          for (let i = 0; i < 460 && life.fighting; i++) {
            const n = life.people.find((n) => n.kind === 2 && n.hp > 0)
            if (n) t.approach(n)
            input.key('Mouse0', true)
            t.step()
          }
        } else {
          if (g.kind === 'sneak') input.key('ControlLeft', true)
          input.key('KeyE', true)
          t.step()
        }
        input.clear()
        if (t.state.mode === 'choice')
          use(
            (g.kind === 'crew'
              ? ['Koi', 'Dot']
              : g.kind === 'plan'
                ? ['Sneak', 'Go loud']
                : ['Give it away', 'Keep the deed'])[k],
          )
        if (t.state.mode === 'timing') {
          t.beat()
          use(g.kind === 'fish' ? 'Reel' : 'Unlock')
        }
        if (t.state.mode === 'shop') t.play()
        if (t.state.activity === -1 && p.ending && t.state.mode !== 'ending') break
      }
    }
    next(0)
    if (t.state.p.ending !== 1) throw Error('ending A')
    const s = structuredClone(t.state.p)
    s.ending = 0
    s.mission = 6
    s.step = 0
    t.start(s, 1, false)
    next(1)
    if (t.state.p.ending !== 2) throw Error('ending B')
    for (let i = 0; i < 13; i++) {
      t.jobList()
      document.querySelectorAll('.tiles button')[i].click()
      next(1)
      if (t.state.activity >= 0) throw Error('job ' + i)
    }
    t.pause()
    use('Save & quit')
    console.log('Both endings, 13 activities, pause and save passed')
  })
  await page.reload()
  await page.getByText('Continue').click()
  await page.locator('.panel button').first().click()
  assert.equal(await page.evaluate(() => test.state.p.ending), 1)
  assert.deepEqual(errors, [])
  console.log('Reload passed')
  await page.evaluate(() => {
    test.persist()
    localStorage.setItem('port2:0', 'corrupted')
  })
  await page.reload()
  await page.getByText('Continue').click()
  await page.locator('.panel button').first().click()
  assert.equal(await page.evaluate(() => test.state.p.ending), 1)
  assert.deepEqual(errors, [])
  console.log('Backup recovery passed')
} finally {
  await browser.close()
}
