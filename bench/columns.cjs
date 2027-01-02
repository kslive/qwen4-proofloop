// Make a deterministic C++20 repair task. The six typesetting faces are fictional.
'use strict'
const fs = require('node:fs')
const path = require('node:path')
if (process.argv.length !== 3) throw new Error('Usage: node bench/columns.cjs NEW_DIRECTORY')
const dest = process.argv[2]
const data = new Map()
const locked = []
function fixed(name, source) {
  data.set(name, source)
  locked.push({id: 'keep-' + locked.length, path: name, equals: source})
}
function advance(face, prev, glyph) {
  const size = 8 + ((glyph * 7 + face * 11) % 9)
  const kern = prev === 95 ? 0 : (prev * 3 + glyph + face * 7) % 5 - 2
  return size + kern
}
const faces = [0, 1, 2, 3, 4, 5]
for (const f of faces) {
  const rows = Array.from({length: 96}, (_, prev) => {
    const row = Array.from({length: 95}, (_, glyph) => advance(f, prev, glyph))
    return '  {' + row.join(', ') + '}'
  })
  fixed('src/face' + f + '.hpp', '#pragma once\ninline constexpr int face' + f +
    '[96][95] = {\n' + rows.join(',\n') + '\n};\n')
}
fixed('src/layout.hpp', [
  '#pragma once',
  '#include <string>',
  '#include <vector>',
  'struct Style { int face, width, tracking; };',
  'using Lines = std::vector<std::string>;',
  'int measure(const Style&, const std::string&);',
  'Lines words(const std::string&);',
  'Lines wrap(const Style&, const Lines&);',
  'Lines simulate(const Lines&);', ''
].join('\n'))
data.set('src/measure.cpp', [
  '#include "layout.hpp"',
  ...faces.map(f => '#include "face' + f + '.hpp"'),
  'static const int (*const tables[])[95] = {face0,face1,face2,face3,face4,face5};',
  'int measure(const Style& style, const std::string& line) {',
  '    int n = 0;',
  '    for (char c : line) n += tables[style.face][95][c - 32];',
  '    return n;',
  '}', ''
].join('\n'))
data.set('src/words.cpp', [
  '#include "layout.hpp"',
  'Lines words(const std::string& paragraph) {',
  '    return {paragraph};',
  '}', ''
].join('\n'))
data.set('src/wrap.cpp', [
  '#include "layout.hpp"',
  'Lines wrap(const Style& style, const Lines& tokens) {',
  '    Lines out;',
  '    std::string line;',
  '    for (const auto& token : tokens) {',
  '        if (int(line.size() + token.size()) > style.width) {',
  '            out.push_back(line);',
  '            line.clear();',
  '        }',
  '        line += token;',
  '    }',
  '    if (!line.empty()) out.push_back(line);',
  '    return out;',
  '}', ''
].join('\n'))
data.set('src/display.cpp', [
  '#include "layout.hpp"',
  'Lines simulate(const Lines& args) {',
  '    Style style{std::stoi(args[0]),std::stoi(args[1]),std::stoi(args[2])};',
  '    Lines output;',
  '    for (auto line : wrap(style, words(args[3])))',
  '        output.push_back(std::to_string(measure(style, line)) + "|" + line);',
  '    return output;',
  '}', ''
].join('\n'))

function width(text, face, tracking) {
  let n = 0
  for (let i = 0; i < text.length; i++) {
    n += advance(face, i ? text.charCodeAt(i - 1) - 32 : 95, text.charCodeAt(i) - 32)
    if (i) n += tracking
  }
  return n
}
function expected([face, limit, tracking, ...paras]) {
  const measure = s => width(s, Number(face), Number(tracking))
  const result = []
  const emit = s => result.push(measure(s) + '|' + s)
  for (const paragraph of paras) {
    let line = ''
    for (let token of paragraph.match(/[^ ]+/g) ?? []) {
      if (line && measure(line + ' ' + token) <= Number(limit)) {
        line += ' ' + token
        continue
      }
      if (line) emit(line)
      while (token.length > 1 && measure(token) > Number(limit)) {
        let n = token.length - 1
        while (n > 1 && measure(token.slice(0, n)) > Number(limit)) n--
        emit(token.slice(0, n))
        token = token.slice(n)
      }
      line = token
    }
    emit(line)
  }
  return result
}
function test(...args) {
  const input = args.map(String)
  return {input, expected: expected(input)}
}
function group(id, ...cases) { return {id, cases} }
const checks = [
  group('pair-widths', test(0, 250, 0, 'A'), test(2, 250, 3, 'AV To')),
  group('whitespace', test(3, 250, 0, '   warm   ink '), test(5, 120, 1, '   ')),
  group('breaks', test(0, 64, 0, 'one two three'), test(4, 42, 1, 'abcdefgh ij')),
  group('paragraphs', test(1, 81, 3, 'paper', 'and  glue', '  ', 'type'))
]
const audit = [
  group('exact', ...faces.map(f => test(f, width('Q x', f, 2), 2, ' Q  x    y'))),
  group('narrow', ...faces.map(f => test(f, f + 1, 2, '~x Y Z', '  @'))),
  group('combined', ...faces.map(f => test(f, 37 + 13 * f, f, 'Aa Bb!   C', '    ', 'zxy long-ish label', 'A| B C '))),
  group('boundary', test(1, width('AV o', 1, 5) - 1, 5, 'AV    o'), test(4, 19, 3, '   ~!@ #$% ^&* () ')),
  ...locked
]
const project = {
  format: 'proofloop/1', synthetic: true, id: 'columns', stack: 'cpp',
  request: 'Repair the text compositor. It drops paragraphs, treats long words incorrectly and ignores kerning. Keep the existing module boundaries and the six supplied font tables.',
  update: 'Preserve every blank paragraph as one empty line. Even at widths below a single glyph, emit the glyph on its own and always make progress.',
  contract: [
    'C++20. Keep all headers byte-for-byte unchanged. Implement each existing function in its own .cpp file.',
    'simulate receives strings [face, width, tracking, paragraph, ...] with at least one paragraph. The first three strings give integers 0..5, 1..500 and 0..5 respectively. Paragraphs contain 1..100 printable ASCII characters including spaces.',
    'words returns the nonempty words of one paragraph split on ordinary spaces. wrap receives these words. For each paragraph independently, greedily fit as many whole words as possible on a line, using one space between words, none at the ends. A candidate fits at or below the requested width. If a word fails to fit, start it on a fresh line. Only split a word when it cannot fit on an empty line. Emit the longest fitting nonempty prefix (at least one glyph) then continue with the rest. The last part may share its line with later words. No hyphens added.',
    'measure returns total line width. For each character, including a space, add tables[style.face][previous][current]. Indices are ASCII code minus 32, with previous = 95 at the beginning of each new line. Add tracking once per adjacent pair. An empty line has width 0.',
    'Flatten the lines in order. Each result string contains decimal measured width, a single | separator, then the line itself. Include the separator for empty lines too.'
  ].join(' '),
  inputs: [], outputs: Object.fromEntries([...data.keys()].map(name => [name, 'source'])),
  checks, audit
}
fs.mkdirSync(dest, {mode: 0o700})
fs.mkdirSync(path.join(dest, 'src'), {mode: 0o700})
for (const [file, text] of data) fs.writeFileSync(path.join(dest, file), text, {flag: 'wx'})
fs.writeFileSync(path.join(dest, 'proofloop.json'), JSON.stringify(project, null, 2) + '\n', {flag: 'wx'})
console.log(project.id, data.size, 'files,', [...data.values()].reduce((s, f) => s + Buffer.byteLength(f), 0), 'source bytes')
