import * as T from 'three'
import { Obj, PI, cos, sin } from './models'
import { Point } from './map'
// Recycle bursts instead of allocating on each collision.
export class Effects {
  mesh: T.InstancedMesh
  index = 0
  sparks = Array.from({ length: 96 }, () => ({ x: 0, y: 0, z: 0, vx: 0, vy: 0, vz: 0, life: 0 }))
  matrix = new T.Matrix4()
  color = new T.Color()
  constructor(scene: Obj) {
    this.mesh = new T.InstancedMesh(
      new T.OctahedronGeometry(1),
      new T.MeshBasicMaterial(),
      this.sparks.length,
    )
    this.mesh.frustumCulled = false
    this.mesh.count = 0
    scene.add(this.mesh)
  }
  burst(p: Point, color: number, amount = 10, height = 1) {
    for (let i = 0; i < amount; i++) {
      let j = this.index++ % this.sparks.length,
        a = (PI * 2 * i) / amount
      const q = this.sparks[j]
      Object.assign(q, {
        x: p.x,
        y: height,
        z: p.z,
        vx: sin(a) * 3,
        vy: 2 + Math.random() * 3,
        vz: cos(a) * 3,
        life: 0.52,
      })
      this.mesh.setColorAt(j, this.color.set(i % 3 ? color : 0xfff2bb))
    }
    if (this.mesh.instanceColor) this.mesh.instanceColor.needsUpdate = true
  }
  update(dt: number) {
    let count = 0
    this.sparks.forEach((q, i) => {
      if (q.life > 0) {
        q.life -= dt
        q.x += dt * q.vx
        q.y += dt * q.vy
        q.z += dt * q.vz
        q.vy -= dt * 11
        count = i + 1
      }
      const s = Math.max(0, q.life) * 0.29
      this.mesh.setMatrixAt(i, this.matrix.makeScale(s, s * 1.5, s).setPosition(q.x, q.y, q.z))
    })
    this.mesh.count = count
    this.mesh.instanceMatrix.needsUpdate = true
  }
}
