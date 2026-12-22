import assert from 'node:assert/strict'
import { test } from 'node:test'
import { leds, renderMarquee as render, renderPlain } from './harness.mjs'

const HOUR = 3600000
const MINUTE = 60000
const PASS = 15000 // one scroll from right to left
const SPEED = 625 / PASS // LED units per ms
const START = 238 // left edge of the text at the start of a pass

const LED = { f1: 6, zero: 57, q: 8, b: 32, space: 33, p: 58 }

const at = (hour, minute, offset) => hour * HOUR + minute * MINUTE + offset

// The left line of the 8 of 08:00 (88 units into the text) is on the 0 key (x = 145, y = 15).
const WHITE_ZERO = at(8, 0, Math.round((START + 88 - 145) / SPEED))
const ALL_BLACK = at(8, 0, 0)

const range = (n) => [...Array(n).keys()]
const duties = (frame) => frame.map(({ duty }) => duty)
const renderOne = (ms, hits) => duties(render([{ ms, hits }])[0])
const gamma = (value) => Math.floor(255 * (value / 255) ** 1.8 + 0.5)

const samples = range(PASS / 50).map((n) => n * 50)
const pass = (hour, minute) => render(samples.map((t) => ({ ms: at(hour, minute, t) }))).map(duties)

// What the eye sees when it follows the text: the brightest light at each
// column of the text (4 LED units wide) and each of the five full key rows.
const ROWS = [0, 15, 26, 38, 49]
const follow = (frames) =>
  frames.reduce(
    (seen, frame, n) =>
      leds.reduce((acc, [x, y], i) => {
        const key = `${Math.floor((x - (START - samples[n] * SPEED)) / 4)},${y}`
        return ROWS.includes(y) ? acc.set(key, Math.max(acc.get(key) ?? 0, frame[i])) : acc
      }, seen),
    new Map(),
  )
const lightAt = (seen, x, y) => seen.get(`${Math.floor(x / 4)},${y}`) ?? 0
// One character for each row and column: # is lit, . is black.
const picture = (seen, columns) => ROWS.map((y) => columns.map((x) => (lightAt(seen, x, y) > 127 ? '#' : '.')).join(''))

test('the eye that follows the text sees 09:04', () => {
  const columns = [2, 22, 42, 90, 110, 130, 168, 206, 226, 246, 294, 314, 334] // 0 (3), 9 (3), colon, 0 (3), 4 (3)
  assert.deepEqual(picture(follow(pass(9, 4)), columns), [
    '######.####.#',
    '#.##.###.##.#',
    '#.####.#.####',
    '#.#..###.#..#',
    '######.###..#',
  ])
})

test('the ten digits all look different to the eye that follows them', () => {
  const columns = [294, 314, 334]
  const digits = range(10).map((minute) => picture(follow(pass(9, minute)), columns).join('/'))
  assert.equal(new Set(digits).size, 10)
})

test('the text moves from right to left', () => {
  const center = (t) => {
    const frame = renderOne(at(9, 4, t))
    const total = frame.reduce((sum, v) => sum + v, 0)
    return frame.reduce((sum, v, i) => sum + v * leds[i][0], 0) / total
  }
  assert.ok(center(1200) > 180)
  assert.ok(center(11500) < 60)
})

test('each pass starts and ends with black keys, for each time of the day', () => {
  const edges = range(1440).flatMap((n) => [n * MINUTE, n * MINUTE + PASS - 1])
  assert.ok(render(edges.map((ms) => ({ ms }))).every((frame) => duties(frame).every((v) => v === 0)))
})

test('the light of a moving line has no dark step between two keys', () => {
  const row = leds.flatMap(([x, y], i) => (y === 38 && x > 20 && x < 160 ? [i] : []))
  // The tens digit of 10:00 is one vertical line. The next digit is 44 units after it.
  const light = range(100).map((n) => {
    const t = Math.round((START - 40 - n) / SPEED)
    const frame = renderOne(at(10, 0, t))
    return row.filter((i) => Math.abs(leds[i][0] - (40 + n)) < 14).reduce((sum, i) => sum + frame[i], 0)
  })
  assert.ok(Math.min(...light) > 0.6 * Math.max(...light), `${Math.min(...light)}..${Math.max(...light)}`)
})

test('the hour uses a 24-hour clock with a leading zero', () => {
  const hours = range(24).map((hour) => pass(hour, 0))
  assert.equal(new Set(hours.map((frames) => JSON.stringify(frames))).size, 24)
  const tens = (hour) => picture(follow(hours[hour]), [2, 22, 42])
  assert.deepEqual(tens(7), tens(0))
  assert.deepEqual(tens(20), tens(23))
})

test('a white pixel becomes black and fades back to white', () => {
  const ticks = [0, 250, 500, 750, 1000, 1250]
  const values = render(ticks.map((tick) => ({ ms: WHITE_ZERO, hits: [{ led: LED.zero, tick }] }))).map((f) => duties(f)[LED.zero])
  assert.equal(values[0], 0)
  assert.equal(values[1], 0)
  assert.equal(values.at(-1), 255)
  assert.ok(values.slice(2).every((v, i) => v > values[i + 1]))
})

test('a black pixel becomes white and fades back to black', () => {
  const ticks = [0, 250, 500, 750, 1000, 1250]
  const values = render(ticks.map((tick) => ({ ms: ALL_BLACK, hits: [{ led: LED.f1, tick }] }))).map((f) => duties(f)[LED.f1])
  assert.equal(values[0], 255)
  assert.equal(values[1], 255)
  assert.equal(values.at(-1), 0)
  assert.ok(values.slice(2).every((v, i) => v < values[i + 1]))
})

test('a strike inverts the key and its neighbors, and no other key', () => {
  const ms = WHITE_ZERO
  const [before, after] = render([{ ms }, { ms, hits: [{ led: LED.p, tick: 0 }] }]).map(duties)
  const changed = leds.flatMap((_, i) => (before[i] !== after[i] ? [i] : []))
  assert.ok(changed.length >= 6 && changed.length <= 7, `${changed.length} keys changed`)
  assert.ok(changed.includes(LED.p) && changed.includes(LED.zero))
  assert.equal(after[LED.p], 255 - before[LED.p])
  assert.equal(after[LED.zero], 0)
})

test('a new strike starts the fade of the older one', () => {
  const ms = ALL_BLACK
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
  const seen = new Set(renderOne(WHITE_ZERO))
  assert.ok([...seen].every((v) => steps.has(v)))
  assert.ok([...seen].some((v) => v > 0 && v < 255))
})

test('without a clock the keys are black, and a strike still shows', () => {
  const [idle, struck] = render([{ ms: -1 }, { ms: -1, hits: [{ led: LED.space, tick: 0 }] }]).map(duties)
  assert.ok(idle.every((v) => v === 0))
  assert.equal(struck[LED.space], 255)
  assert.equal(struck[LED.b], 255)
})

test('with the marquee off, the keys stay black at each second of a pass', () => {
  const frames = renderPlain(range(PASS / 1000).map((s) => ({ ms: at(22, 28, s * 1000) })))
  assert.ok(frames.every((frame) => duties(frame).every((v) => v === 0)))
})

test('with the marquee off, a strike lights the key and its neighbors, and then fades to black', () => {
  const ticks = [0, 250, 500, 750, 1000, 1250]
  const frames = renderPlain(ticks.map((tick) => ({ ms: WHITE_ZERO, hits: [{ led: LED.p, tick }] }))).map(duties)
  const lit = frames[0].filter((v) => v > 0)
  assert.ok(lit.length >= 6 && lit.length <= 7, `${lit.length} keys lit`)
  assert.ok(lit.every((v) => v === 255))
  assert.ok(frames.slice(2).every((frame, i) => frame[LED.p] < frames[i + 1][LED.p]))
  assert.ok(frames.at(-1).every((v) => v === 0))
})
