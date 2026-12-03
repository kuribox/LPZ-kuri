// SPDX-License-Identifier: GPL-3.0-or-later
// Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
// Compila source/vg/vg_guard.comp (con common.glsl incluido) -> SPIR-V (glslang wasm) -> codigo PS5 (psbc wasm de LPZ: el mismo compilador
// con el que el Lossless Builder compila el Guard del pack) -> source/mihawk/guard_k.h (GDK_*). Uso: cd tools/fx && node build_guard.mjs [salida.h]
import fs from 'fs'; import path from 'path'; import { createRequire } from 'module'; import { fileURLToPath } from 'url';
import glslang from '@webgpu/glslang/dist/node-devel/glslang.js';
const require = createRequire(import.meta.url), __dirname = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(__dirname, '..', '..');
const rd = (f) => fs.readFileSync(path.join(ROOT, f), 'utf8').split('\r\n').join('\n');
let src = rd('source/vg/vg_guard.comp');
const inc = '#extension GL_GOOGLE_include_directive : require\n#include "common.glsl"';
if (!src.includes(inc)) throw new Error('no encontre el include');
src = src.replace(inc, rd('source/vg/common.glsl'));
const psbc = require(path.join(ROOT, 'builder/lpz_psbc.js'));
const outFile = process.argv[2] || path.join(ROOT, 'source/mihawk/guard_k.h');
(async () => {
  const gl = await new Promise((res) => { const g = glslang({ onRuntimeInitialized() { setTimeout(() => { delete g.then; res(g); }, 0); } }); });
  const m = await psbc();
  const _u = gl.compileGLSL(src, 'compute', false); const spv = Buffer.from(_u.buffer, _u.byteOffset, _u.byteLength);
  fs.writeFileSync(path.join(__dirname, 'vg_guard.spv'), spv);
  const cap = 1 << 20, types = '0,2,2,2,2,2,2,7,7,3,7';   // sampler, 6 texturas, 2 buffers, imagen, buffer (como en mklsfg.py)
  const pS = m._malloc(spv.length), pO = m._malloc(cap), pM = m._malloc(12), nT = types.length + 1, pT = m._malloc(nT);
  m.HEAPU8.set(spv, pS); m.stringToUTF8(types, pT, nT);
  const n = m._lpz_compile(pS, spv.length, pT, pO, cap, pM);
  if (n <= 0) throw new Error('psbc fallo: ' + n);
  const code = Buffer.from(m.HEAPU8.slice(pO, pO + n)), mt = Array.from(m.HEAPU32.subarray(pM >> 2, (pM >> 2) + 3));
  const words = new Uint32Array(code.buffer, code.byteOffset, code.length >> 2);
  const hi = []; words.forEach((x, i) => { if ((x & 0xff80ffff) >>> 0 === 0xb0001234) hi.push(i); });
  console.log('vg_guard bytes', n, 'rsrc1 0x' + mt[0].toString(16), 'rsrc2 0x' + mt[1].toString(16), 'lds', mt[2], 'user sgpr', (mt[1] >> 1) & 31, 'scratch', mt[1] & 1, 'hi-words', hi.join(','));
  if (mt[1] & 1) throw new Error('usa scratch');
  let out = '/* generado por tools/fx/build_guard.mjs (source/vg/vg_guard.comp -> glslang -> psbc) - no editar */\n#pragma once\n#include <stdint.h>\n';
  out += `#define GDK_R1 0x${mt[0].toString(16)}\n#define GDK_R2 0x${mt[1].toString(16)}\n`;
  out += `static const uint16_t GDK_HI[] = {${hi.join(', ') || '0xffff'}};\n`;
  out += `static const uint32_t GDK_CODE[${words.length}] = {\n` + Array.from({ length: Math.ceil(words.length / 8) }, (_, k) => '  ' + Array.from(words.subarray(k * 8, k * 8 + 8)).map(x => '0x' + x.toString(16).padStart(8, '0')).join(', ') + ',\n').join('') + '};\n';
  fs.writeFileSync(outFile, out);
  console.log('escrito', outFile); process.exit(0);
})();
