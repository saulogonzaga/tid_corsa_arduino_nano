// Junta tudo num único simulador.html, que abre direto do disco.
import fs from 'node:fs';
import { build } from 'esbuild';
const { outputFiles } = await build({ entryPoints: ['pagina.js'], bundle: true, minify: true, format: 'esm', write: false, loader: { '.hex': 'text' } });
const codigo = outputFiles[0].text.replaceAll('</script', '<\\/script');
fs.writeFileSync('simulador.html', fs.readFileSync('pagina.html', 'utf8').replace('/*PROGRAMA*/', () => codigo));
