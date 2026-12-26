// SPDX-License-Identifier: Apache-2.0
// Writes many short lines that exercise the rules for numbers, dates, signs and
// English inside Japanese. Usage: node make_corpus.mjs <count> [seed] > lines.txt
const count = +process.argv[2] || 2000; let s = (+process.argv[3] || 1) >>> 0;
const rnd = n => { s = s + 0x6D2B79F5 >>> 0; let t = Math.imul(s ^ s >>> 15, 1 | s); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) % n; };
const pick = a => a[rnd(a.length)];
const words = '今日 明日 東京 大阪 会議 電車 天気 雨 晴れ 時間 分間 気温 温度 湿度 価格 電話 番号 先生 学生 新入社員 飲み会 歩道橋 人々 国々 佐々木 橋 箸 端 私 彼女 音声 合成 開発 基板 充電 残量 設定 音量 日本 日本語 一日 二日 二十日 三日月 四月 五月 七時 九時 十時 十分 五分五分 三分の一 七分袖 村八分 腹八分目 一番 第二回 数分 約十分 あと一分 走る 食べた 来ました 行きます 始めます 終わる ください です ます でした から まで には では とは の に を は が も と で へ や か ね よ コーヒー スーパー インターネット ヴァイオリン ティー フォント ウォッチ ディスプレイ キャンプ っ ゎ 髙橋 山﨑 𠮷野家 𠮟る 〇 零 百 千 万 億 兆 時 分 秒 日 間 月 年 曜日 割 円 個 本 匹 回 人 度 以内 ごと おき 前 後 半 頃 五月五日 十七日 二十九日 三十一日 四日 七日間 点 点二日 計 星 魂 供 音符 休符 どおり'.split(' ');
const eng = `Hello world I You it's don't Wi-Fi USB ESP32 LED AI NASA iPhone GitHub Dr. Smith Mr. vs. U.S.A. A B&B e.g. the The of read lead tears live ma'am rock'n'roll co-op 3D 4K MP3 Python JavaScript OK okay good-bye I'm we've o'clock 1st 2nd 3rd 21st McDonald's YouTube Claude Kokoro Linux AT&T C++ C# .NET x y z Q&A R&D naïve café résumé supercalifragilistic zxcvb qwrty hmm a an and cats watches wanted jumped`.split(' ');
const marks = ['。', '、', '！', '？', '!', '?', '.', ',', '…', '・', '「', '」', '『', '』', '(', ')', '（', '）', '~', '〜', '-', '−', '+', '×', '÷', '=', '/', '⁄', ':', '%', '％', '&', '#', '@', '°', '℃', '℉', '°C', '° F', '¥', '$', ' ', '  ', '\u3000', '\t', '_', '々', 'ー', '’', "'", '"', '”', '“', '→', '★', '①', '㈱', '㎏', 'ｶﾞ', 'Ａ', '１', '½', 'Ⅳ', '😀', '👩‍💻', 'é', 'e\u0301', 'か\u3099', '한국', 'Привет', 'ß', 'ﬁ', 'İ', '\u200b', '\u00a0'];
const digits = n => Array.from({ length: 1 + rnd(n) }, () => rnd(10)).join('');
const number = () => pick([() => digits(3), () => digits(6), () => digits(18), () => `${digits(3)},${digits(3).padStart(3, '0')}`, () => `${1 + rnd(99)},${digits(3).padStart(3, '0')},${digits(4)}`, () => `${digits(3)}.${digits(3)}`, () => `${digits(2)}/${digits(2)}`, () => `${1 + rnd(9)}/${2 + rnd(9)}`, () => `${digits(2)}:${digits(2)}`, () => `0${digits(3)}-${digits(4)}-${digits(4)}`, () => `-${digits(3)}`, () => `${rnd(24)}時${rnd(60)}分`, () => `${1 + rnd(12)}月${1 + rnd(31)}日`, () => `${digits(4)}年`, () => `${digits(2)} ${pick(['+', '×', '÷', '-', '−', '='])} ${digits(2)} = ${pick(['', '-'])}${digits(3)}`, () => `${digits(2)}${pick(['分', '日', '時', '日間', '分間', '割', '度', '%', '°C', '°F', ' °F', '°'])}`, () => `${digits(2)}-${digits(2)}`])();
const kan = () => Array.from({ length: 1 + rnd(4) }, () => pick([...'〇零一二三四五六七八九十百千万'])).join('') + pick(['日', '分', '時', '月', '日間', '分間', '分の', '日本', '点', '']);
const templates = ['日本語', '英語', '混在', '雑'];
for (let i = 0; i < count; i++) {
  const kind = pick(templates); let o = '';
  const n = 2 + rnd(kind === '雑' ? 14 : 10);
  for (let k = 0; k < n; k++) {
    const r = rnd(100);
    if (kind === '日本語') o += r < 65 ? pick(words) : r < 85 ? number() : r < 93 ? kan() : pick(marks);
    else if (kind === '英語') o += (r < 80 ? pick(eng) : r < 90 ? number() : pick(marks)) + pick([' ', ' ', ' ', ' ', ', ', '. ', '? ', '\n'.replace('\n', '; ')]);
    else if (kind === '混在') o += r < 45 ? pick(words) : r < 75 ? pick(eng) + pick(['', ' ']) : r < 88 ? number() : pick(marks);
    else o += r < 25 ? pick(words) : r < 40 ? pick(eng) : r < 55 ? number() : r < 65 ? kan() : pick(marks);
  }
  if (rnd(3)) o += pick(['。', '？', '！', '.', '?', '!']);
  o = o.replace(/[\r\n]/g, ' ');
  if (o.trim()) console.log(o);
}
