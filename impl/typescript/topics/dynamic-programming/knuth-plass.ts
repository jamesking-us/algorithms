// Knuth-Plass line breaking: split a paragraph into lines of a given width so that the lines are as even as
// possible, instead of filling each line as full as it will go.
//
// A line of words i..j-1 is as long as their letters plus one space between each pair. Its badness is the
// square of the room left over, except on the last line, which may end short for free. First fit puts each
// word on the current line if it fits and starts a new line if not. Least badness tries every place to
// break: best[j], the least total badness of a paragraph that ends a line after word j, is the smallest
// best[i] + badness(i, j) over every line i..j-1 that fits.
import type { TracedArray, TracedGrid, TracedPlane, Tracer } from '#algoviz';

const LINE_STATES = ['frontier', 'tree']; // alternate lines of a layout in these colours

/** The width of a line holding words i..j-1, with one space between neighbours. */
function lineWidth(lengths: number[], i: number, j: number): number {
  let width = j - i - 1;
  for (let k = i; k < j; k++) {
    width += lengths[k];
  }
  return width;
}

/** The square of the space left on a line; the last line may end short for free. */
function badness(width: number, room: number, last: boolean): number {
  return last ? 0 : (room - width) * (room - width);
}

/** Fill each line as far as it will go. Returns the index after the last word of every line. */
function firstFit(words: TracedArray, room: number): number[] {
  const breaks: number[] = [];
  let start = 0;
  let width = 0;
  for (let k = 0; k < words.size(); k++) {
    const length = words.get(k);
    if (k > start && width + 1 + length > room) {
      breaks.push(k); // word k does not fit: the line ends before it
      start = k;
      width = length;
    } else {
      width = k === start ? length : width + 1 + length;
    }
    words.range('line', start, k);
  }
  breaks.push(words.size());
  words.range('line', 1, 0);
  return breaks;
}

/** Fill best[j] for every j by trying each line that can end after word j. Returns the chosen line ends. */
function leastBadness(words: TracedArray, best: TracedGrid, names: string[], lengths: number[], room: number): number[] {
  const n = lengths.length;
  const starts = new Array<number>(n + 1).fill(0); // starts[j]: where the last line of the best paragraph up to j begins
  best.set(0, 0, 0);
  for (let j = 1; j <= n; j++) {
    words.pointer('line ends', j - 1);
    let choice = -1;
    let lowest = 0;
    for (let i = j - 1; i >= 0; i--) { // longer and longer last lines, until one no longer fits
      const width = lineWidth(lengths, i, j);
      if (width > room) {
        break;
      }
      words.range('line', i, j - 1);
      const cost = best.get(0, i) + badness(width, room, j === n);
      if (choice < 0 || cost < lowest) {
        choice = i;
        lowest = cost;
      }
    }
    best.set(0, j, lowest);
    starts[j] = choice;
    best.setText(1, j, names[choice]);
  }
  words.range('line', 1, 0);
  words.pointer('line ends', -1);
  const breaks: number[] = [];
  let j = n;
  while (j > 0) { // follow the choices back from the end
    best.mark(0, j, 'path');
    breaks.push(j);
    j = starts[j];
  }
  best.mark(0, 0, 'path');
  breaks.reverse();
  return breaks;
}

function totalBadness(lengths: number[], breaks: number[], room: number): number {
  let total = 0;
  let start = 0;
  for (const end of breaks) {
    total += badness(lineWidth(lengths, start, end), room, end === lengths.length);
    start = end;
  }
  return total;
}

/** Set the paragraph on the page: a box for each word, and the room left over on each line shaded. */
function draw(page: TracedPlane, names: string[], lengths: number[], breaks: number[], room: number): void {
  let start = 0;
  for (const [line, end] of breaks.entries()) {
    const y = -line;
    let x = 0;
    for (let k = start; k < end; k++) {
      page.path(`word ${k + 1}`, [[x, y - 0.3], [x + lengths[k], y - 0.3], [x + lengths[k], y + 0.3],
        [x, y + 0.3]], false, LINE_STATES[line % 2], true);
      page.add(x + lengths[k] / 2.0, y, names[k]);
      x += lengths[k] + 1;
    }
    x -= 1;
    if (end < lengths.length && x < room) {
      page.path(`room ${line + 1}`, [[x, y - 0.3], [room, y - 0.3], [room, y + 0.3], [x, y + 0.3]],
        false, 'rejected', true);
    }
    start = end;
  }
}

function page(t: Tracer, id: string, room: number, lines: number): TracedPlane {
  const plane = t.plane(id, { x_min: -1, x_max: room + 1, y_min: -lines, y_max: 1 });
  plane.path('margin', [[room, 0.6], [room, 0.4 - lines]], false, 'target');
  return plane;
}

export function run(input: { text: string; width: number }, t: Tracer): void {
  t.legend('rejected', 'Room left over');
  t.legend('target', 'Right margin');
  const names = input.text.split(' ');
  const room = input.width;
  const lengths = names.map((name) => name.length);
  const words = t.labelledArray('words', lengths, names);
  t.set('width', room);

  t.note('First fit: put each word on the current line if it fits there');
  const greedy = firstFit(words, room);
  t.set('first fit badness', totalBadness(lengths, greedy, room));
  draw(page(t, 'first fit', room, greedy.length), names, lengths, greedy, room);

  t.note('Least badness: best[j] is the least total badness of the paragraph up to a line ending after word j');
  const best = t.table('best', ['badness', 'line starts'], ['start', ...names]);
  const chosen = leastBadness(words, best, names, lengths, room);
  t.set('least badness', totalBadness(lengths, chosen, room));
  draw(page(t, 'least badness', room, chosen.length), names, lengths, chosen, room);
}
