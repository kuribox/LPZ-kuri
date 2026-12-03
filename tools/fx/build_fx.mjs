// SPDX-License-Identifier: GPL-3.0-or-later
// Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
// Compila source/fx/fx.comp (3 variantes: PHASE 0, 1 y 2) -> SPIR-V (glslang wasm) -> codigo PS5 (psbc wasm de LPZ) -> source/mihawk/fx_k.h
// Uso: cd tools/fx && npm i @webgpu/glslang && node build_fx.js     (el resultado, fx_k.h, esta commiteado: no hace falta en cada build)
import fs from 'fs'; import path from 'path'; import { createRequire } from 'module'; import { fileURLToPath } from 'url';
import glslang from '@webgpu/glslang/dist/node-devel/glslang.js';
const require = createRequire(import.meta.url), __dirname = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(__dirname, '..', '..');
const src = fs.readFileSync(path.join(ROOT, 'source/fx/fx.comp'), 'utf8').split('\r\n').join('\n');
const psbc = require(path.join(ROOT, 'builder/lpz_psbc.js'));
(async () => {
  const gl = await new Promise((res) => { const g = glslang({ onRuntimeInitialized() { setTimeout(() => { delete g.then; res(g); }, 0); } }); });   /* (el modulo viejo de emscripten tiene un then() que cuelga el await) */
  const m = await psbc();
  let out = '/* generado por tools/fx/build_fx.js (source/fx/fx.comp -> glslang -> psbc) - no editar */\n#pragma once\n#include <stdint.h>\n';
  const meta = [];
  for (const ph of [0, 1, 2, 3]) {
    const text = src.replace('#ifndef PHASE\n#define PHASE 2\n#endif', '#define PHASE ' + ph);
    if (text === src) throw new Error('no encontre el bloque PHASE');
    const _u = gl.compileGLSL(text, 'compute', false); const spv = Buffer.from(_u.buffer, _u.byteOffset, _u.byteLength);
    fs.writeFileSync(path.join(__dirname, 'fx' + ph + '.spv'), spv);
    const cap = 1 << 20, types = '3,7';
    const pS = m._malloc(spv.length), pO = m._malloc(cap), pM = m._malloc(12), nT = types.length + 1, pT = m._malloc(nT);
    m.HEAPU8.set(spv, pS); m.stringToUTF8(types, pT, nT);
    const n = m._lpz_compile(pS, spv.length, pT, pO, cap, pM);
    if (n <= 0) throw new Error('psbc fallo en PHASE ' + ph + ': ' + n);
    const code = Buffer.from(m.HEAPU8.slice(pO, pO + n)), mt = Array.from(m.HEAPU32.subarray(pM >> 2, (pM >> 2) + 3));
    const words = new Uint32Array(code.buffer, code.byteOffset, code.length >> 2);
    const hi = []; words.forEach((x, i) => { if ((x & 0xff80ffff) >>> 0 === 0xb0001234) hi.push(i); });
    fs.writeFileSync(path.join(__dirname, 'fx' + ph + '.bin'), code);
    console.log('PHASE', ph, 'bytes', n, 'rsrc1', '0x' + mt[0].toString(16), 'rsrc2', '0x' + mt[1].toString(16), 'lds', mt[2], 'user sgpr', (mt[1] >> 1) & 31, 'scratch', mt[1] & 1, 'hi-words', hi.length);
    if (((mt[1] >> 1) & 31) !== 3 || (mt[1] & 1)) throw new Error('ABI inesperada');
    out += `static const uint32_t FX${ph}_CODE[${n / 4}] = {${Array.from(words).map(x => '0x' + x.toString(16)).join(',')}};\n`;
    out += `static const uint16_t FX${ph}_HI[${hi.length}] = {${hi.join(',')}};\n#define FX${ph}_R1 0x${mt[0].toString(16)}u\n#define FX${ph}_R2 0x${mt[1].toString(16)}u\n`;
  }
  fs.writeFileSync(path.join(ROOT, 'source/mihawk/fx_k.h'), out);
  console.log('escrito source/mihawk/fx_k.h'); process.exit(0);
})();
