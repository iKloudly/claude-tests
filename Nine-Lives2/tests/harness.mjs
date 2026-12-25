import { build } from 'esbuild'
import { readFileSync as read, writeFileSync as write, mkdirSync } from 'node:fs'
mkdirSync('test-results', { recursive: true })
const html = read('index.html', 'utf8')
const result = await build({
  stdin: {
    contents: read('src/main.ts', 'utf8') + '\n' + read('tests/state.ts', 'utf8'),
    loader: 'ts',
    resolveDir: 'src',
  },
  bundle: true,
  write: false,
})
write(
  'test-results/check.html',
  html.slice(0, html.indexOf('<script>')) +
    '<base href="../"><script>' +
    result.outputFiles[0].text.replaceAll('</script', '<\\/script>') +
    '</script>',
)
