// SPDX-License-Identifier: GPL-3.0-or-later
// Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
// Compila source/mihawk/overlay2.comp (contador de FPS discreto con temperaturas) -> glslang (wasm) -> psbc (wasm de LPZ) -> source/mihawk/overlay2_k.h
// Misma interfaz que el contador de LPZ (overlay_k.h): 1 imagen, 3 push constants, 6 SGPR de usuario. Uso: cd tools/fx && node build_ov.mjs
import fs from 'fs'; import path from 'path'; import { createRequire } from 'module'; import { fileURLToPath } from 'url';
import glslang from '@webgpu/glslang/dist/node-devel/glslang.js';
const require = createRequire(import.meta.url), __dirname = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(__dirname, '..', '..');
const src = fs.readFileSync(path.join(ROOT, 'source/mihawk/overlay2.comp'), 'utf8');
const psbc = require(path.join(ROOT, 'builder/lpz_psbc.js'));
(async () => {
  const gl = await new Promise((res) => { const g = glslang({ onRuntimeInitialized() { setTimeout(() => { delete g.then; res(g); }, 0); } }); });
  const m = await psbc();
  const _u = gl.compileGLSL(src, 'compute', false); const spv = Buffer.from(_u.buffer, _u.byteOffset, _u.byteLength);
  const cap = 1 << 20, types = '3';
  const pS = m._malloc(spv.length), pO = m._malloc(cap), pM = m._malloc(12), nT = types.length + 1, pT = m._malloc(nT);
  m.HEAPU8.set(spv, pS); m.stringToUTF8(types, pT, nT);
  const n = m._lpz_compile(pS, spv.length, pT, pO, cap, pM);
  if (n <= 0) throw new Error('psbc fallo: ' + n);
  const code = Buffer.from(m.HEAPU8.slice(pO, pO + n)), mt = Array.from(m.HEAPU32.subarray(pM >> 2, (pM >> 2) + 3));
  const words = new Uint32Array(code.buffer, code.byteOffset, code.length >> 2);
  const hi = []; words.forEach((x, i) => { if ((x & 0xff80ffff) >>> 0 === 0xb0001234) hi.push(i); });
  console.log('OV2 bytes', n, 'rsrc1', '0x' + mt[0].toString(16), 'rsrc2', '0x' + mt[1].toString(16), 'lds', mt[2], 'user sgpr', (mt[1] >> 1) & 31, 'scratch', mt[1] & 1, 'hi-words', hi.length);
  if (((mt[1] >> 1) & 31) !== 6 || (mt[1] & 1) || mt[2]) throw new Error('ABI inesperada (se esperaban 6 SGPR de usuario, sin scratch ni LDS)');
  let out = '/* generado por tools/fx/build_ov.mjs (source/mihawk/overlay2.comp -> glslang -> psbc) - no editar */\n#pragma once\n#include <stdint.h>\n';
  out += `static const uint32_t OV2_CODE[${n / 4}] = {${Array.from(words).map(x => '0x' + x.toString(16)).join(',')}};\n`;
  out += `static const uint16_t OV2_HI[${hi.length}] = {${hi.join(',')}};\n#define OV2_R1 0x${mt[0].toString(16)}u\n#define OV2_R2 0x${mt[1].toString(16)}u\n`;
  fs.writeFileSync(path.join(ROOT, 'source/mihawk/overlay2_k.h'), out);
  console.log('escrito source/mihawk/overlay2_k.h'); process.exit(0);
})();
