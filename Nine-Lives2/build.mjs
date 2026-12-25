import { build } from 'esbuild'
import { readFileSync as read, writeFileSync as write, readdirSync } from 'node:fs'
const clips = Object.fromEntries(
  readdirSync('audio')
    .filter((f) => f.endsWith('.mp3'))
    .map((f) => [f.slice(0, -4), 'data:audio/mpeg;base64,' + read('audio/' + f).toString('base64')]),
)
const bundle = await build({
  define: { CLIPS: JSON.stringify(clips) },
  entryPoints: ['src/main.ts'],
  bundle: true,
  minify: true,
  format: 'iife',
  target: 'es2020',
  write: false,
  legalComments: 'inline',
})
const source = (file) => read('src/' + file, 'utf8')
write(
  'index.html',
  source('shell.html')
    .replace('<head>', '<head><!--' + read('node_modules/three/LICENSE', 'utf8') + '-->')
    .replace('/*STYLE*/', () => source('style.css'))
    .replace('<!--COVER-->', () => source('cover.svg'))
    .replace('/*GAME*/', () => bundle.outputFiles[0].text.replaceAll('</script', '<\\/script')),
)
