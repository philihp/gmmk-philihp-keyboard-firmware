// Compiles the lighting effect for the host and renders frames with it.
import { execFileSync } from 'node:child_process'
import { mkdtempSync, readFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { fileURLToPath } from 'node:url'

const path = (relative) => fileURLToPath(new URL(relative, import.meta.url))

// [x, y] of each LED, from keyboards/gmmk/pro/rev1/ansi/keyboard.json in QMK.
export const leds = JSON.parse(readFileSync(path('leds.json'), 'utf8'))

const compile = (marquee) => {
  const binary = join(mkdtempSync(join(tmpdir(), 'gmmk-')), 'harness')
  const sources = ['harness.c', '../keymap/clock.c', '../keymap/raster.c'].map(path)
  execFileSync(process.env.CC ?? 'cc', ['-std=gnu11', '-Wall', '-Wextra', '-Werror', `-DHUE_CLOCK_SPLASH_MARQUEE=${marquee}`, '-I', path('../keymap'), ...sources, '-o', binary])
  return binary
}

const frameLine = ({ ms, hits = [] }) => [ms, hits.length, ...hits.flatMap(({ led, tick }) => [led, tick])].join(' ')

const parsePixel = (text) => {
  const [hue, sat, duty] = text.split(',').map(Number)
  return { hue, sat, duty }
}

// Renderers for the firmware with the marquee and without it.
// render([{ ms, hits: [{ led, tick }] }]) -> one array of 98 { hue, sat, duty } per frame
const renderWith = (binary) => (frames) =>
  execFileSync(binary, { input: [...leds.map((p) => p.join(' ')), ...frames.map(frameLine), ''].join('\n'), encoding: 'utf8', maxBuffer: 2 ** 28 })
    .trim()
    .split('\n')
    .map((line) => line.split(' ').map(parsePixel))

export const renderMarquee = renderWith(compile(1))
export const renderPlain = renderWith(compile(0))
