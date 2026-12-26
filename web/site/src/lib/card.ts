// The card of a badge: a picture of 1200 x 630 to post, or to stand beside a link. It is always dark, as the
// site first opens. `layout` works out where everything goes and how large, given a way to measure text;
// `paint` puts that on a canvas. The badge's own page and the dialog on the progress page both draw with
// these, and scripts/cards.mjs takes the link preview images from the pages.
//
// All but `draw`, at the end, is free of the page. A change to this file has the preview images drawn again.

export const WIDTH = 1200;
export const HEIGHT = 630;

export interface CardText {
  name: string;
  how: string;
  /** Who earned it and when, for a reader's own card. */
  earned?: string;
}

/** The width of a text at a size in pixels and a weight. */
export type Measure = (text: string, size: number, weight: number) => number;

export interface Line {
  text: string;
  x: number;
  /** The line the letters stand on. */
  y: number;
  size: number;
  weight: number;
  colour: string;
  align: 'left' | 'right';
}

const COLOURS = { back: '#070b16', panel: '#10172d', border: '#212b49', text: '#e9edf8', muted: '#8f9bbc', done: '#3bd3a4', doneInk: '#04121d' };
export const WEIGHTS = { name: 700, strong: 650, plain: 400 };

const EDGE = 64;
/** The picture on the right: the site's mark in a frame. The words keep clear of it. */
const MEDAL = { x: 872, y: 170, side: 264 };
const WORDS = MEDAL.x - 48 - EDGE;
/** The band between the site's name and the line at the foot, which the words stand in the middle of. */
const BAND = { top: 136, bottom: 506 };
const FOOT = 574;

/** Text in lines no wider than `width`. A word wider than that by itself is broken. */
export function wrap(text: string, width: number, measure: (text: string) => number): string[] {
  const lines: string[] = [];
  let line = '';
  for (const word of text.split(/\s+/).filter(Boolean)) {
    const longer = line === '' ? word : `${line} ${word}`;
    if (measure(longer) <= width) {
      line = longer;
      continue;
    }
    if (line !== '') lines.push(line);
    line = '';
    for (const letter of word) {
      if (line !== '' && measure(line + letter) > width) {
        lines.push(line);
        line = '';
      }
      line += letter;
    }
  }
  if (line !== '') lines.push(line);
  return lines;
}

export interface Box {
  width: number;
  height: number;
  /** The height of a line, as a multiple of the size. */
  leading: number;
  /** The sizes to try, the largest first. */
  sizes: number[];
  weight: number;
}

/** The largest size at which the text fits the box with no word broken. At the smallest, what is left over is cut. */
export function fit(text: string, box: Box, measure: Measure): { size: number; lines: string[] } {
  const words = text.split(/\s+/).filter(Boolean);
  for (const size of box.sizes) {
    const width = (part: string) => measure(part, size, box.weight);
    if (words.some((word) => width(word) > box.width)) continue;
    const lines = wrap(text, box.width, width);
    if (lines.length * size * box.leading <= box.height) return { size, lines };
  }
  const size = box.sizes[box.sizes.length - 1];
  const width = (part: string) => measure(part, size, box.weight);
  const lines = wrap(text, box.width, width);
  const room = Math.max(1, Math.floor(box.height / (size * box.leading)));
  if (lines.length <= room) return { size, lines };
  const kept = lines.slice(0, room);
  let last = kept[room - 1];
  while (last !== '' && width(`${last}…`) > box.width) last = last.slice(0, -1);
  kept[room - 1] = `${last.trimEnd()}…`;
  return { size, lines: kept };
}

/** "Earned by Patient Heap 4821 on 25 December 2026", or without the handle. */
export function earnedLine(at: number, handle: string | null): string {
  const day = new Date(at).toLocaleDateString('en-GB', { day: 'numeric', month: 'long', year: 'numeric' });
  return `Earned ${handle === null ? '' : `by ${handle} `}on ${day}`;
}

/** Every line of text on the card, with its place. */
export function layout({ name, how, earned }: CardText, measure: Measure): Line[] {
  const { name: bold, strong, plain } = WEIGHTS;
  const out: Line[] = [{ text: 'Visual Algorithms', x: EDGE + 60, y: 98, size: 30, weight: strong, colour: COLOURS.text, align: 'left' }];

  const label = { size: 28, height: 50 };
  const title = fit(name, { width: WORDS, height: 222, leading: 1.08, sizes: [88, 80, 72, 66, 60, 54, 48], weight: bold }, measure);
  const line = fit(how, { width: WORDS, height: 86, leading: 1.36, sizes: [31, 28, 25], weight: plain }, measure);
  const gap = 18;
  const tall = label.height + title.lines.length * title.size * 1.08 + gap + line.lines.length * line.size * 1.36;
  let top = BAND.top + (BAND.bottom - BAND.top - tall) / 2;
  const put = (text: string, size: number, leading: number, weight: number, colour: string) => {
    out.push({ text, x: EDGE, y: Math.round(top + size * (leading / 2 + 0.36)), size, weight, colour, align: 'left' });
    top += size * leading;
  };
  put('Badge', label.size, 1, strong, COLOURS.done);
  top += label.height - label.size;
  for (const text of title.lines) put(text, title.size, 1.08, bold, COLOURS.text);
  top += gap;
  for (const text of line.lines) put(text, line.size, 1.36, plain, COLOURS.muted);

  const address = 'visualalgorithms.org';
  if (earned === undefined) out.push({ text: address, x: EDGE, y: FOOT, size: 27, weight: strong, colour: COLOURS.muted, align: 'left' });
  else {
    out.push({ text: address, x: WIDTH - EDGE, y: FOOT, size: 27, weight: strong, colour: COLOURS.muted, align: 'right' });
    const room = WIDTH - 2 * EDGE - 40 - measure(address, 27, strong);
    const said = fit(earned, { width: room, height: 36, leading: 1.2, sizes: [27, 25, 23, 21, 19, 17], weight: strong }, measure);
    out.push({ text: said.lines[0], x: EDGE, y: FOOT, size: said.size, weight: strong, colour: COLOURS.text, align: 'left' });
  }
  return out;
}

/** The site's mark: four bars, in a square of 32. */
const BARS: [x: number, y: number, height: number, colour: string][] = [[3, 17, 12, '#56B4E9'], [10, 9, 20, '#E69F00'], [17, 13, 16, '#009E73'], [24, 4, 25, '#CC79A7']];

/** Draws the card on a canvas of WIDTH x HEIGHT. The fonts must have been loaded before. */
export function paint(context: CanvasRenderingContext2D, text: CardText, family: string): void {
  const shape = (x: number, y: number, width: number, height: number, radius: number) => {
    context.beginPath();
    context.roundRect(x, y, width, height, radius);
  };
  const mark = (x: number, y: number, side: number) => {
    const unit = side / 32;
    for (const [left, top, height, colour] of BARS) {
      context.fillStyle = colour;
      shape(x + left * unit, y + top * unit, 5 * unit, height * unit, 1.5 * unit);
      context.fill();
    }
  };
  const font = (size: number, weight: number) => `${weight} ${size}px ${family}`;

  context.fillStyle = COLOURS.back;
  context.fillRect(0, 0, WIDTH, HEIGHT);
  mark(EDGE, 64, 46);

  // The frame of an earned badge on the progress page, with the same tick.
  const { x, y, side } = MEDAL;
  shape(x, y, side, side, 40);
  context.fillStyle = COLOURS.panel;
  context.fill();
  context.lineWidth = 4;
  context.strokeStyle = COLOURS.done;
  context.stroke();
  mark(x + 44, y + 40, side - 88);
  const [cx, cy] = [x + side - 14, y + side - 14];
  context.beginPath();
  context.arc(cx, cy, 44, 0, 2 * Math.PI);
  context.fillStyle = COLOURS.done;
  context.fill();
  context.lineWidth = 8;
  context.strokeStyle = COLOURS.back;
  context.stroke();
  context.beginPath();
  context.moveTo(cx - 17, cy + 1);
  context.lineTo(cx - 5, cy + 14);
  context.lineTo(cx + 18, cy - 13);
  context.lineCap = 'round';
  context.lineJoin = 'round';
  context.strokeStyle = COLOURS.doneInk;
  context.stroke();

  context.fillStyle = COLOURS.border;
  context.fillRect(EDGE, 522, WIDTH - 2 * EDGE, 2);

  context.textBaseline = 'alphabetic';
  const measure: Measure = (part, size, weight) => {
    context.font = font(size, weight);
    return context.measureText(part).width;
  };
  for (const line of layout(text, measure)) {
    context.font = font(line.size, line.weight);
    context.fillStyle = line.colour;
    context.textAlign = line.align;
    context.fillText(line.text, line.x, line.y);
  }
}

/** Waits for the page's font in the weights of the card, then draws it on the canvas. */
export async function draw(canvas: HTMLCanvasElement, text: CardText): Promise<void> {
  const family = getComputedStyle(document.body).fontFamily;
  // A font that cannot be had is no reason to draw nothing: the next one in the list is used.
  await Promise.all(Object.values(WEIGHTS).map((weight) => document.fonts.load(`${weight} 30px ${family}`))).catch(() => {});
  await document.fonts.ready;
  canvas.width = WIDTH;
  canvas.height = HEIGHT;
  const context = canvas.getContext('2d');
  if (!context) throw new Error('no canvas to draw on');
  paint(context, text, family);
}
