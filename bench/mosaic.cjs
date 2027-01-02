// A deterministic fixture for a multi-module JavaScript maintenance task.
// The generated files are inputs to the exercise. The oracle below stays with the operator.
'use strict'
const fs = require('node:fs')
const path = require('node:path')
if (process.argv.length !== 3 || !process.argv[2]) throw Error('Usage: node bench/mosaic.cjs NEW_DIRECTORY')
const root = process.argv[2]
const files = new Map()
const fixed = []
const books = []
const slots = 960
const offsets = [[0, 0], [1, 0], [1, -1], [2, 0], [-1, 1], [0, 2], [-2, 0], [2, 1], [2, -2]]
for (let b = 0; b < 5; b++) {
  const tiles = Array.from({length: slots}, (_, n) =>
    Array.from({length: 4}, (_, i) => {
      const [x, y] = offsets[(n * 7 + b * 3 + i * 2) % offsets.length]
      return [x, y, 1 + (n * 31 + i * 17 + b * 53) % 97]
    }))
  books.push(tiles)
  const name = 'src/book' + b + '.mjs'
  const source = 'export default [\n' + tiles.map(row => '  ' + JSON.stringify(row)).join(',\n') + '\n]\n'
  files.set(name, source)
  fixed.push({id: 'tiles-' + b, path: name, equals: source})
}
files.set('src/brush.mjs',
  books.map((_, b) => "import b" + b + " from './book" + b + ".mjs'\n").join('') +
  'const palette = [' + books.map((_, b) => 'b' + b).join(', ') + ']\n' +
`export function pattern(book, tile) {
  return palette[book][tile]
}

export function orient(dx, dy, turns) {
  if (turns === 1) return [dy, -dx]
  return [dx, dy]
}
`)
files.set('src/encode.mjs',
`export function encode(cmd, dispatch) {
  const {book, tile, x, y} = cmd
  return dispatch({book, tile, x, y})
}
`)
files.set('src/layer.mjs',
`import {pattern, orient} from './brush.mjs'

export function paint(sheet, packet) {
  const {book, tile, x, y} = packet
  for (const [dx, dy, color] of pattern(book, tile)) {
    const [u, v] = orient(dx, dy, 0)
    const col = Math.min(7, Math.max(0, x + u))
    const row = Math.min(5, Math.max(0, y + v))
    sheet.set(row * 8 + col, color)
  }
}
`)
files.set('src/history.mjs',
`export function create() {
  return {sheet: new Map(), previous: []}
}

export function save(state) {
  state.previous = [state.sheet]
}

export function undo(state) {
  state.sheet = state.previous.pop() ?? new Map()
}
`)
files.set('src/scan.mjs',
`export function scan(sheet) {
  return [...sheet].map(([key, color]) => [key % 8, Math.floor(key / 8), color])
}
`)
files.set('src/main.mjs',
`import {create, save, undo} from './history.mjs'
import {encode} from './encode.mjs'
import {paint} from './layer.mjs'
import {scan} from './scan.mjs'

export function simulate(batch) {
  const state = create()
  const frames = []
  for (const cmd of batch) {
    if (cmd.op === 'stamp') {
      save(state)
      encode(cmd, packet => paint(state.sheet, packet))
    }
    if (cmd.op === 'undo') undo(state)
    if (cmd.op === 'scan') frames.push(scan(state.sheet))
  }
  return frames
}
`)

// A scan rebuilds the canvas from surviving strokes. The exercise can use
// snapshots or deltas instead. The coordinate system has y increasing down.
function expected(batch) {
  const strokes = []
  const frames = []
  for (const item of batch) {
    if (item.op === 'stamp') strokes.push(item)
    if (item.op === 'undo') strokes.pop()
    if (item.op !== 'scan') continue
    const pixels = Array(48).fill(0)
    for (const s of strokes) {
      for (const [x0, y0, color] of books[s.book][s.tile]) {
        const u = s.mirrorX ? -x0 : x0
        const v = y0
        const angle = ((s.quarterTurns ?? 0) % 4 + 4) % 4
        const x = s.x + [u, -v, -u, v][angle]
        const y = s.y + [v, u, -v, -u][angle]
        if (x >= 0 && x < 8 && y >= 0 && y < 6) pixels[y * 8 + x] = color
      }
    }
    const cells = []
    pixels.forEach((value, i) => {
      if (value) cells.push([i % 8, Math.floor(i / 8), value])
    })
    frames.push(cells)
  }
  return frames
}
function group(id, batches) {
  return {id, cases: batches.map(input => ({input, expected: expected(input)}))}
}
const scan = {op: 'scan'}
const undo = {op: 'undo'}
function stamp(book, tile, x, y, quarterTurns, mirrorX) {
  return {op: 'stamp', book, tile, x, y,
    ...(quarterTurns === undefined ? {} : {quarterTurns}),
    ...(mirrorX === undefined ? {} : {mirrorX})}
}
const old = stamp(0, 0, 3, 2)
const top = stamp(3, 1, 3, 2, 1, true)
const checks = [
  group('legacy', [[scan, undo, scan], [old, scan]]),
  group('pose', [[stamp(4, 17, 3, 3, 1), scan], [stamp(1, 56, 4, 3, -1, true), scan]]),
  group('edge', [[stamp(2, 12, 0, 0, 2), scan]]),
  group('layers', [[old, top, scan, undo, scan, undo, scan],
    [old, stamp(1, 0, 20, 20), undo, scan, undo, scan]])
]
const audit = [
  group('angles', Array.from({length: 8}, (_, k) =>
    [stamp(k % 5, slots - 1, 3, 2, k - 6, k % 2 === 0), scan])),
  group('border', Array.from({length: 5}, (_, b) =>
    [stamp(b, 23 * b, -1, 2), stamp(b, slots - b - 1, 7, 5, b, true), scan])),
  group('replay', Array.from({length: 8}, (_, k) => {
    const batch = [undo, old]
    for (let i = 0; i < 7; i++) {
      batch.push(stamp((k + i) % 5, (129 * i + k * 43) % slots, 2 + i % 4, 2 + k % 3, k - i, i % 3 === 0))
      if (i % 2) batch.push(undo)
    }
    return [...batch, scan, undo, undo, scan, stamp(0, 3, 4, 1), scan]
  })),
  group('empty', [[]]),
  ...fixed
]
const project = {
  format: 'proofloop/1', synthetic: true, id: 'mosaic', stack: 'js',
  request: 'Repair the stamp editor without collapsing its module boundaries. Add rotation and reflection to the command pipeline. Preserve existing stamps, undo overlapping layers correctly and return ordered scans.',
  update: 'Mirror before rotation. Clipping discards individual cells. A fully clipped stamp still consumes one undo. Undo on an empty stack is a no-op.',
  contract: 'src/main.mjs exports simulate(batch). Each call starts with an empty sheet, width 8 and height 6, origin top left, x right and y down. Inputs are objects with op stamp, undo or scan. A stamp contains valid book and tile indices, integer x and y, optional signed integer quarterTurns (default 0, positive clockwise) and optional boolean mirrorX (default false). Forward the pose through encode and paint. Each tile lists [dx,dy,color] cells. Negate dx if mirrored. For every clockwise quarter turn replace [dx,dy] by [-dy,dx]. Then add the anchor x and y. Last write wins. Undo removes the most recent remaining stamp, revealing all earlier colors. Return one array per scan, in order, of [x,y,color] for painted cells sorted by y then x ascending. Scans are immutable snapshots. Keep the five book modules byte-identical. Use the existing modules, functions and palette for all inputs.',
  inputs: [], outputs: Object.fromEntries([...files.keys()].map(name => [name, 'source'])),
  checks, audit
}
fs.mkdirSync(root, {mode: 0o700})
fs.mkdirSync(path.join(root, 'src'), {mode: 0o700})
for (const [name, body] of files) fs.writeFileSync(path.join(root, name), body, {flag: 'wx'})
fs.writeFileSync(path.join(root, 'proofloop.json'), JSON.stringify(project, null, 2) + '\n', {flag: 'wx'})
console.log(project.id, files.size, 'files,', [...files.values()].reduce((s, f) => s + Buffer.byteLength(f), 0), 'source bytes')
