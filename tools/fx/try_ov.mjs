import fs from 'fs'; import path from 'path'; import { createRequire } from 'module'; import { fileURLToPath } from 'url';
import glslang from '@webgpu/glslang/dist/node-devel/glslang.js';
const require = createRequire(import.meta.url), __dirname = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(__dirname, '..', '..');
const src = fs.readFileSync(process.argv[2], 'utf8');
const psbc = require(path.join(ROOT, 'builder/lpz_psbc.js'));
(async () => {
  const gl = await new Promise((res) => { const g = glslang({ onRuntimeInitialized() { setTimeout(() => { delete g.then; res(g); }, 0); } }); });
  const m = await psbc();
  const _u = gl.compileGLSL(src, 'compute', false); const spv = Buffer.from(_u.buffer, _u.byteOffset, _u.byteLength);
  const cap = 1 << 20, types = process.argv[3] || '3';
  const pS = m._malloc(spv.length), pO = m._malloc(cap), pM = m._malloc(12), nT = types.length + 1, pT = m._malloc(nT);
  m.HEAPU8.set(spv, pS); m.stringToUTF8(types, pT, nT);
  const n = m._lpz_compile(pS, spv.length, pT, pO, cap, pM);
  const mt = Array.from(m.HEAPU32.subarray(pM >> 2, (pM >> 2) + 3));
  console.log('n', n, 'rsrc1', mt[0].toString(16), 'rsrc2', mt[1].toString(16), 'usersgpr', (mt[1] >> 1) & 31, 'lds', mt[2]);
  if (n > 0) fs.writeFileSync(process.argv[4] || 'try.bin', Buffer.from(m.HEAPU8.slice(pO, pO + n)));
  process.exit(0);
})();
