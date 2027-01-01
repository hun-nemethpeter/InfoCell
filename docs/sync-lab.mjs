import { copyFile, mkdir } from 'node:fs/promises'

// The original offline builds remain the single source for the live examples.
const output = new URL('./public/lab/', import.meta.url)
await mkdir(output, { recursive: true })
for (const lang of ['hu', 'en']) {
  const name = 'OpActivator.' + lang + '.html'
  await copyFile(new URL('../doc/' + name, import.meta.url), new URL(name, output))
}
