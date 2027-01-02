// Generate a standalone, deterministic JavaScript maintenance task.
// The answer key stays in the operator's checks. No external files or packages.
'use strict'
const fs = require('node:fs')
const path = require('node:path')
const root = process.argv[2]
const small = process.argv[3] === '--small'
if (!root || process.argv.length !== (small ? 4 : 3)) {
  throw new Error('Usage: node bench/calibration.cjs NEW_DIRECTORY [--small]')
}

const bands = 8
const slots = small ? 16 : 2700
const files = new Map()
const coeff = []
const preserve = []
for (let b = 0; b < bands; b++) {
  const values = Array.from({length: slots}, (_, n) =>
    [875 + ((n * 71 + b * 97) % 251), ((n * 11 + b * 3) % 29) - 14])
  coeff.push(values)
  const name = 'src/band' + b + '.mjs'
  const source = 'export default [\n' + values.map(x => '  ' + JSON.stringify(x)).join(',\n') + '\n]\n'
  files.set(name, source)
  preserve.push({id: 'factory-' + b, path: name, equals: source})
}
const indices = Array.from({length: bands}, (_, b) => 'b' + b)
files.set('src/meter.mjs', indices.map((id, i) =>
  "import " + id + " from './band" + i + ".mjs'\n").join('') +
  'const tables = [' + indices.join(', ') + ']\n' +
`export function convert(row) {
  const [gain, offset] = tables[row.band][row.slot]
  return Math.round(row.raw * gain / 1000) + offset
}
`)
files.set('src/summary.mjs',
`export function summary(data) {
  const out = new Map()
  for (const {band, mv} of data) {
    const row = out.get(band) ?? {band, count: 0, sum: 0, peak: 0}
    row.count++
    row.sum += mv
    row.peak = Math.max(row.peak, mv)
    out.set(band, row)
  }
  return [...out.values()]
}
`)
files.set('src/main.mjs',
`import {convert} from './meter.mjs'
import {summary} from './summary.mjs'
export function simulate(batch) {
  const samples = batch.map(row => ({band: row.band, mv: convert(row)}))
  return summary(samples)
}
`)

// Use independent integer arithmetic for the oracle, including negative ties.
function expected(batch) {
  const out = []
  for (let b = 0; b < bands; b++) {
    let count = 0, sum = 0, peak = -Infinity
    for (const row of batch) {
      if (row.band !== b || row.mode === 'selftest' || row.copies === 0) continue
      const times = row.copies ?? 1
      const [gain, offset] = coeff[b][row.slot]
      const v = BigInt(gain) * BigInt(row.raw + offset)
      const mv = Number((v + (v < 0n ? -500n : 500n)) / 1000n)
      sum += mv * times
      count += times
      peak = Math.max(peak, mv)
    }
    if (count) out.push({band: b, count, sum, peak})
  }
  return out
}
function group(id, batches) {
  return {id, cases: batches.map(input => ({input, expected: expected(input)}))}
}
const sample = (band, slot, raw, extra = {}) => ({band, slot, raw, ...extra})
const last = slots - 1
const checks = [
  group('conversion', [[sample(0, 0, 18)], [sample(5, 2, 437)]]),
  group('aggregation', [[sample(6, 4, -78, {copies: 3}), sample(6, 2, -604)]]),
  group('filtering', [[], [sample(5, 1, 200, {mode: 'selftest'})], [sample(3, 0, 1, {copies: 0})]]),
  group('ordering', [[sample(5, 3, 18), sample(0, last, 700), sample(5, 8, 41)]])
]
const audit = [
  group('bounds', Array.from({length: bands}, (_, b) =>
    [sample(b, 0, -10000), sample(b, last, 9999, {copies: 4})])),
  group('halves', [[sample(0, 0, 10)], [sample(0, 0, 26)], [sample(0, 0, 14)]]),
  group('mixed', Array.from({length: 7}, (_, k) => Array.from({length: 29}, (_, i) =>
    sample((i * 3 + k) % bands, (k * 107 + i * 139) % slots, 10 * k - 307 * i,
      {copies: (i + k) % 6, mode: i % 4 === 1 ? 'selftest' : 'active'})))),
  group('all-ignored', [[sample(1, 1, 33, {copies: 0}), sample(1, 5, 80, {copies: 3, mode: 'selftest'})]]),
  ...preserve
]
const project = {
  format: 'proofloop/1', synthetic: true, id: small ? 'pocket' : 'calibration', stack: 'js',
  request: 'Repair the instrument calibration library. Use the existing factory tables unchanged. Fix conversion and make the batch report count repeated samples and handle negative values.',
  update: 'Ignore selftest rows and rows with zero copies. Drop empty bands and sort by band number ascending. Preserve legacy rows without a copies field.',
  contract: 'src/main.mjs exports simulate(batch). Each item has valid integer band, slot and signed raw. The optional copies is a non-negative integer, default 1. The optional mode is active or selftest. For each included item, look up [gain, offset] at that band and slot. The reading in mV is (raw + offset) * gain / 1000 rounded to the nearest integer, exact halves away from zero. Return an array of {band, count, sum, peak} with one item per included band. Count and sum include each copy. Peak is the largest rounded reading. All integer arithmetic fits safely in a JavaScript number. Keep the existing module boundaries. Do not edit the band modules.',
  inputs: [], outputs: Object.fromEntries([...files.keys()].map(name => [name, 'source'])),
  checks, audit
}
fs.mkdirSync(root, {mode: 0o700})
fs.mkdirSync(path.join(root, 'src'), {mode: 0o700})
for (const [name, body] of files) fs.writeFileSync(path.join(root, name), body, {flag: 'wx'})
fs.writeFileSync(path.join(root, 'proofloop.json'), JSON.stringify(project, null, 2) + '\n', {flag: 'wx'})
console.log(project.id, files.size, 'files,', [...files.values()].reduce((s, f) => s + Buffer.byteLength(f), 0), 'source bytes')
