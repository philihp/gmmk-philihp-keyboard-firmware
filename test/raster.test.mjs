import assert from 'node:assert/strict'
import { test } from 'node:test'
import { leds, render } from './harness.mjs'

const HOUR = 3600000
const MINUTE = 60000
const SHOW_HOUR = 1000 // middle of the hour in the 5 s cycle
const SHOW_MINUTE = 3000
const PAUSE = 4500

const LED = { esc: 0, f1: 6, three: 19, q: 8, b: 32, space: 33, zero: 57, p: 58, del: 72 }
const SECONDS_KEYS = [72, 75, 86, 82]

const range = (n) => [...Array(n).keys()]
const at = (hour, minute, offset) => hour * HOUR + minute * MINUTE + offset
const duties = (frame) => frame.map(({ duty }) => duty)
const renderOne = (ms, hits) => duties(render([{ ms, hits }])[0])
const withoutSeconds = (frame) => frame.filter((_, i) => !SECONDS_KEYS.includes(i))
const gamma = (value) => Math.floor(255 * (value / 255) ** 1.8 + 0.5)
const distance = (a, b) => a.reduce((sum, v, i) => sum + Math.abs(v - b[i]), 0)

// 5 and 6 differ in one key only, so one full key is the best possible limit.
test('any two minutes differ by one full key or more', () => {
  const frames = render(range(60).map((minute) => ({ ms: at(9, minute, SHOW_MINUTE) }))).map(duties)
  const pairs = range(60).flatMap((a) => range(a).map((b) => [a, b]))
  const tooClose = pairs.filter(([a, b]) => distance(frames[a], frames[b]) < 255)
  assert.deepEqual(tooClose, [])
})

test('0 has a black center and 8 has a white center', () => {
  const [zero, eight] = render([{ ms: at(9, 0, SHOW_MINUTE) }, { ms: at(9, 8, SHOW_MINUTE) }]).map(duties)
  const center = leds.findIndex(([x, y]) => x === 141 && y === 38) // L
  assert.equal(zero[center], 0)
  assert.equal(eight[center], 255)
})

test('the hour uses a 12-hour clock and has no leading zero', () => {
  const [midnight, noon, seven, nineteen, minuteSeven] = render([
    { ms: at(0, 0, SHOW_HOUR) },
    { ms: at(12, 0, SHOW_HOUR) },
    { ms: at(7, 0, SHOW_HOUR) },
    { ms: at(19, 0, SHOW_HOUR) },
    { ms: at(9, 7, SHOW_MINUTE) },
  ]).map(duties)
  assert.deepEqual(midnight, noon)
  assert.deepEqual(seven, nineteen)
  assert.equal(seven[LED.three], 0)
  assert.equal(minuteSeven[LED.three], 255)
})

test('nothing shows in the pause, except the seconds key', () => {
  const frame = renderOne(at(9, 38, PAUSE))
  assert.ok(withoutSeconds(frame).every((v) => v === 0))
  assert.ok(frame[LED.del] > 0)
})

test('a number fades in and out', () => {
  const [start, half, full, end] = render([0, 75, 150, 1999].map((offset) => ({ ms: at(8, 0, offset) }))).map((f) => duties(f)[LED.zero])
  assert.equal(start, 0)
  assert.equal(half, gamma(127))
  assert.equal(full, 255)
  assert.ok(end < 5)
})

test('the F row, Esc and the side LEDs stay black', () => {
  const frame = renderOne(at(8, 0, SHOW_HOUR))
  const outside = leds.flatMap(([x, y], i) => (y === 0 || x === 0 || (x === 224 && !SECONDS_KEYS.includes(i)) ? [i] : []))
  assert.ok(outside.includes(LED.esc) && outside.includes(LED.f1))
  assert.ok(outside.every((i) => frame[i] === 0))
})

test('a white pixel becomes black and fades back to white', () => {
  const ticks = [0, 250, 500, 750, 1000, 1250]
  const values = render(ticks.map((tick) => ({ ms: at(8, 0, SHOW_HOUR), hits: [{ led: LED.zero, tick }] }))).map((f) => duties(f)[LED.zero])
  assert.equal(values[0], 0)
  assert.equal(values[1], 0)
  assert.equal(values.at(-1), 255)
  assert.ok(values.slice(2).every((v, i) => v > values[i + 1]))
})

test('a black pixel becomes white and fades back to black', () => {
  const ticks = [0, 250, 500, 750, 1000, 1250]
  const values = render(ticks.map((tick) => ({ ms: at(8, 0, SHOW_HOUR), hits: [{ led: LED.f1, tick }] }))).map((f) => duties(f)[LED.f1])
  assert.equal(values[0], 255)
  assert.equal(values[1], 255)
  assert.equal(values.at(-1), 0)
  assert.ok(values.slice(2).every((v, i) => v < values[i + 1]))
})

test('a strike inverts the key and its neighbors, and no other key', () => {
  const ms = at(8, 0, SHOW_HOUR)
  const [before, after] = render([{ ms }, { ms, hits: [{ led: LED.p, tick: 0 }] }]).map(duties)
  const changed = leds.flatMap((_, i) => (before[i] !== after[i] ? [i] : []))
  assert.ok(changed.length >= 6 && changed.length <= 7, `${changed.length} keys changed`)
  assert.ok(changed.includes(LED.p) && changed.includes(LED.zero))
  assert.equal(after[LED.p], 255 - before[LED.p])
  assert.equal(after[LED.zero], 0)
})

test('a new strike starts the fade of the older one', () => {
  const ms = at(9, 0, PAUSE)
  const frame = renderOne(ms, [{ led: LED.q, tick: 200 }, { led: LED.p, tick: 100 }])
  assert.equal(frame[LED.p], 255)
  assert.ok(frame[LED.q] < 255 && frame[LED.q] > 0)
})

test('all pixels use the current hue at full saturation', () => {
  const [red, half] = render([{ ms: at(8, 0, 500) }, { ms: at(8, 0, 30500) }])
  assert.ok(red.every(({ hue, sat }) => hue === 0 && sat === 255))
  assert.ok(half.every(({ hue }) => hue === 128))
})

test('partly lit pixels follow the 1.8 gamma', () => {
  const steps = new Set(range(256).map(gamma))
  const seen = new Set(renderOne(at(8, 8, SHOW_MINUTE)))
  assert.ok([...seen].every((v) => steps.has(v)))
  assert.ok([...seen].some((v) => v > 0 && v < 255))
})

test('without a clock the keys are black, and a strike still shows', () => {
  const [idle, struck] = render([{ ms: -1 }, { ms: -1, hits: [{ led: LED.space, tick: 0 }] }]).map(duties)
  assert.ok(idle.every((v) => v === 0))
  assert.equal(struck[LED.space], 255)
  assert.equal(struck[LED.b], 255)
})
