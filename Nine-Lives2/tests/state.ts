// Compiled into the test harness only. Simulation and release share the same source.
Object.assign(window, {
  test: {
    get state() {
      return { p, hero, life, mode, activity, stage, current: current(), input, renderer, world, clock }
    },
    start,
    play,
    home,
    pause,
    choose,
    shop,
    finish,
    phone,
    jobList,
    atlas,
    persist,
    step(n = 1) {
      for (let j = 0; j < n && mode === 'play'; j++) tick(1 / 60)
    },
    render() {
      renderer.render(scene, camera)
    },
    approach(n: Point) {
      for (const [dx, dz] of [
        [0, 1],
        [0, -1],
        [1, 0],
        [-1, 0],
      ]) {
        let pos = { x: n.x + dx, z: n.z + dz }
        if (!wall(pos, 0, 0.4)) {
          Object.assign(p, pos)
          return
        }
      }
      throw Error('No valid approach')
    },
    jumpTo(x: number, z: number, y = 0) {
      Object.assign(p, { x, z, y })
      if (hero.car) Object.assign(hero.car, { x, z, speed: 0, vx: 0, vz: 0 })
      hero.vy = hero.vx = hero.vz = 0
    },
    beat() {
      fishStart = performance.now() - 625
    },
    freeze() {
      window.requestAnimationFrame = () => 0
    },
  },
})
