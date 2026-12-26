// SPDX-License-Identifier: Apache-2.0
// Runs upstream mame-tts and writes what it computes, for tests/ to compare with.
//   node tools/export_reference.mjs <upstream dir> voice <out dir> [small]
//   node tools/export_reference.mjs <upstream dir> text <lines.txt> <out.jsonl>
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const [upstream, mode, a, b] = process.argv.slice(2);
if (!upstream || !a) { console.error('usage: see the top of this file'); process.exit(1); }
const from = f => import(pathToFileURL(path.resolve(upstream, f)));
const model = f => fs.readFileSync(path.join(upstream, 'models', f));
const Voice = (await from('src/chibi-tts-looped-cnn.js')).default, Yomi = (await from('src/mame-yomi.js')).default, English = (await from('src/english.js')).default;
const Y = Yomi.load(model('mame-yomi.bin')), E = English.load(model('english.bin'));

if (mode === 'text') {
  const out = [];
  for (const line of fs.readFileSync(a, 'utf8').split('\n')) {
    if (!line) continue;
    const text = line.replaceAll('\x1e', '\n');  // a line may stand for several
    const kana = Yomi.mark(Y.read(E.mix(text))), sentences = Voice.sentences(Y, text, E).map(s => ({ text: s.text, en: s.en ? 1 : 0, ids: s.ids, pitch: s.pitch }));
    out.push(JSON.stringify({ text, kana, sentences }));
  }
  fs.writeFileSync(b, out.join('\n') + '\n');
} else if (mode === 'voice') {
  const K = Voice.load(model('chibi-tts-looped-cnn.bin')), noise = (await from('test/fixtures/noise.js')).default;
  fs.mkdirSync(a, { recursive: true });
  const plan = t => Voice.plan(Y, t, E)[0], tuned = plan('橋の端で、箸を拾った。');
  tuned.phrases[0].accent = 1; tuned.phrases[0].moras[2].pitch = 3; tuned.phrases[1].moras[2].lengths[1] = 2; tuned.phrases[1].pauseLength = 1.5;
  const small = [['yamato', plan('はい、どうぞ。'), {}], ['heart', plan('Hello!'), { voice: 2, speed: 1.3 }], ['mio-lead', plan('豆です？'), { voice: 1, lead: 5 }]];
  const full = [['tuned', tuned, { voice: 1, shift: .1, range: .5, speed: .8 }],
    ...JSON.parse(fs.readFileSync(path.join(upstream, 'test/fixtures/golden.json'))).flatMap(g => g.sentences).flatMap((s, i) => [0, 1, 2, 3].map(voice => [`golden-${i}-${voice}`, s, { voice }]))];
  for (const [name, s, o] of b === 'small' ? small : [...small, ...full]) {
    const e = s.phrases ? Voice.encode(s) : s, N = e.ids.length, trace = { base: [], frames: [], f0: [] }, rnd = { noise: noise(3e5, 1), phase: noise(6e5, 2) };
    // Tap the raw frames where the vocoder's input is made.
    const raw = [], last = K.out; K.out = h => { const v = last(h); raw.push(v.slice()); return v; };
    const pcm = K.synth(e, { ...o, rnd, trace }); K.out = last;
    const T = trace.frames.reduce((x, y) => x + y, 0), parts = [Int32Array.of(0x3146544d, N, T, pcm.length, o.voice ?? 0, o.lead ?? -1, e.len ? 1 : 0, e.bend ? 1 : 0),
      Float32Array.of(o.speed ?? 1, o.shift ?? 0, o.range ?? 1), Int32Array.from(e.ids), Int32Array.from(e.pitch), ...(e.len ? [Float32Array.from(e.len)] : []), ...(e.bend ? [Float32Array.from(e.bend.flat())] : []),
      Int32Array.from(trace.frames), ...raw, pcm];
    fs.writeFileSync(path.join(a, name + '.mtf'), Buffer.concat(parts.map(p => Buffer.from(p.buffer, p.byteOffset, p.byteLength))));
  }
}
