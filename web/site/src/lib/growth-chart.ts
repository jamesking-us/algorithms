// The chart of counts against input size that the complexity lab and the growth panel of a topic page
// share: measured points, a smooth curve for the law that fits them, and a readout under the pointer
// or the arrow keys. The colours and line styles are the `.lab` rules in site.css.

import { ticks } from './growth';

const SVG = 'http://www.w3.org/2000/svg';
const HUES = 8;

export const number = (value: number): string =>
  value.toLocaleString('en', { maximumFractionDigits: value < 100 && !Number.isInteger(value) ? 1 : 0 });

/** A series keeps its colour and line style whatever else is shown: both come from its place in the experiment. */
export const hue = (index: number): string => `var(--series-${(index % HUES) + 1})`;
const second = (index: number): boolean => index >= HUES;

/** The short line of a series' colour that stands before its name. */
export function colourKey(index: number): HTMLElement {
  const span = document.createElement('span');
  span.className = 'lab-key';
  span.style.setProperty('--c', hue(index));
  if (second(index)) span.dataset.second = '';
  return span;
}

export interface ChartRow {
  title: string;
  /** The series' place in its experiment, which gives its colour. */
  index: number;
  /** One count for each size, or null where it was not measured. */
  counts: (number | null)[];
  /** The law fitted to the counts, if any. */
  at: ((n: number) => number) | null;
}

export interface ChartOptions {
  sizes: number[];
  rows: ChartRow[];
  /** What is counted, written over the vertical axis. */
  measure: string;
  log?: boolean;
  /** Curves without points of their own, drawn dashed as far as the size `upTo`; `style` 0 to 2 tells them apart by their dashes. */
  curves?: { index: number; style: number; upTo: number; at: (n: number) => number }[];
  /** The narrowest the chart is laid out, in pixels; below that it is shrunk to fit. */
  narrowest?: number;
}

function el<K extends keyof SVGElementTagNameMap>(name: K, attrs: Record<string, string | number>, parent: Element): SVGElementTagNameMap[K] {
  const node = document.createElementNS(SVG, name);
  for (const [key, value] of Object.entries(attrs)) node.setAttribute(key, String(value));
  parent.appendChild(node);
  return node;
}

/** Draws in a `.lab-chart` box, which holds an `svg.lab-plot` and a `.lab-tip`. */
export class GrowthChart {
  private readonly plot: SVGSVGElement;
  private readonly tip: HTMLElement;
  private sizes: number[] = [];
  /** The size the readout is on, as an index into the sizes, or -1 when nothing is being read. */
  private reading = -1;
  /** Set by draw(): moves the crosshair and fills the readout. */
  private show: (index: number) => void = () => {};

  constructor(private readonly box: HTMLElement) {
    this.plot = box.querySelector<SVGSVGElement>('.lab-plot')!;
    this.tip = box.querySelector<HTMLElement>('.lab-tip')!;
    this.plot.addEventListener('focus', () => this.read(this.reading < 0 ? this.sizes.length - 1 : this.reading));
    this.plot.addEventListener('blur', () => this.read(-1));
    this.plot.addEventListener('keydown', (event) => {
      const step = event.key === 'ArrowRight' ? 1 : event.key === 'ArrowLeft' ? -1 : 0;
      if (!step) return;
      event.preventDefault();
      // On a topic page the arrow keys also step the player.
      event.stopPropagation();
      this.read(Math.max(0, Math.min(this.sizes.length - 1, this.reading + step)));
    });
  }

  /** Put the readout on one of the sizes, or take it away with -1. */
  read(index: number): void {
    this.reading = index;
    this.show(index);
  }

  draw({ sizes, rows: visible, measure, log = false, curves = [], narrowest = 360 }: ChartOptions): void {
    const { plot, tip } = this;
    this.sizes = sizes;
    // -- the plot ---------------------------------------------------------------------
    const width = Math.max(narrowest, this.box.clientWidth);
    const height = Math.round(Math.min(520, Math.max(320, width * 0.5)));
    const m = { left: width < 360 ? 54 : 66, right: width < 640 ? 18 : Math.max(170, 40 + 7 * Math.max(...visible.map((row) => row.title.length))), top: 38, bottom: 46 };
    const labelled = m.right > 100;
    plot.setAttribute('viewBox', `0 0 ${width} ${height}`);
    plot.setAttribute('width', String(width));
    plot.setAttribute('height', String(height));
    plot.setAttribute('aria-label', `${measure} against input size n for ${visible.map((r) => r.title).join(', ') || 'no algorithms'}`);
    plot.replaceChildren();

    const all = visible.flatMap((row) => row.counts).filter((v) => v !== null);
    /** The last size a row was measured at: its curve stops there. */
    const lastOf = (row: ChartRow): number => sizes[row.counts.reduce<number>((at, count, k) => (count === null ? at : k), 0)];
    const top = Math.max(1, ...all, ...visible.map((row) => row.at?.(lastOf(row)) ?? 0));
    const positive = all.filter((v) => v > 0);
    const floor = log ? Math.max(0.5, Math.min(1, ...positive)) : 0;
    const first = sizes[0];
    const last = sizes[sizes.length - 1];
    const x = (n: number): number => {
      const t = log ? (Math.log2(n) - Math.log2(first)) / (Math.log2(last) - Math.log2(first)) : (n - 0) / (last - 0);
      return m.left + t * (width - m.left - m.right);
    };
    const yTicks = log
      ? Array.from({ length: Math.ceil(Math.log10(top)) + 1 }, (_, k) => 10 ** k).filter((v) => v >= floor)
      : ticks(top);
    const ceiling = log ? 10 ** Math.ceil(Math.log10(top)) : Math.max(top, yTicks[yTicks.length - 1]);
    const y = (v: number): number => {
      const t = log
        ? (Math.log10(Math.max(v, floor)) - Math.log10(floor)) / (Math.log10(ceiling) - Math.log10(floor))
        : v / ceiling;
      return height - m.bottom - t * (height - m.top - m.bottom);
    };

    const grid = el('g', { class: 'lab-grid' }, plot);
    for (const v of yTicks) {
      el('line', { x1: m.left, x2: width - m.right, y1: y(v), y2: y(v) }, grid);
      el('text', { x: m.left - 10, y: y(v), dy: '0.32em', 'text-anchor': 'end' }, grid).textContent = number(v);
    }
    // Sizes double, so on a linear axis the small ones crowd together: label from the right and skip any that would touch.
    let free = Infinity;
    let taken = 0;
    for (let k = sizes.length - 1; k >= 0; k--) {
      const at = x(sizes[k]);
      el('line', { x1: at, x2: at, y1: height - m.bottom, y2: height - m.bottom + 5 }, grid);
      const digits = String(sizes[k]).length;
      if (free - at < 30 + 7 * Math.max(0, digits - 3, taken - 3)) continue;
      el('text', { x: at, y: height - m.bottom + 20, 'text-anchor': 'middle' }, grid).textContent = String(sizes[k]);
      [free, taken] = [at, digits];
    }
    el('text', { x: (m.left + width - m.right) / 2, y: height - 6, 'text-anchor': 'middle', class: 'lab-axis' }, grid).textContent =
      'n, the size of the input';
    el('text', { x: 14, y: 14, class: 'lab-axis' }, grid).textContent = measure;

    const cross = el('line', { class: 'lab-cross', y1: m.top, y2: height - m.bottom, visibility: 'hidden' }, plot);

    /** A function of n from the first size to `end`, as the points of a line. */
    const smooth = (f: (n: number) => number, end: number): string => {
      const steps = 48;
      return Array.from({ length: steps + 1 }, (_, k) => {
        const n = log ? first * (end / first) ** (k / steps) : first + ((end - first) * k) / steps;
        return `${x(n).toFixed(1)},${y(f(n)).toFixed(1)}`;
      }).join(' ');
    };
    for (const curve of curves) {
      const group = el('g', { style: `--c: ${hue(curve.index)}`, class: 'lab-book', 'data-style': curve.style }, plot);
      el('polyline', { points: smooth(curve.at, curve.upTo) }, group);
    }

    const dots: SVGGraphicsElement[][] = [];
    for (const row of visible) {
      const group = el('g', { style: `--c: ${hue(row.index)}` }, plot);
      if (second(row.index)) group.setAttribute('data-second', '');
      if (row.at) {
        // The fitted law, drawn as a smooth curve across the sizes measured.
        el('polyline', { class: 'lab-fit', points: smooth(row.at, lastOf(row)) }, group);
      }
      dots.push(
        row.counts.map((count, k) => {
          if (count === null) return el('g', {}, group); // not measured at this size
          // Zero has no place on a logarithmic axis: the readout and the table still give it.
          const hide: Record<string, string> = log && count <= 0 ? { visibility: 'hidden' } : {};
          if (second(row.index)) {
            const side = 7.5;
            return el('rect', {
              class: 'lab-dot', x: x(sizes[k]) - side / 2, y: y(count) - side / 2, width: side, height: side,
              transform: `rotate(45 ${x(sizes[k])} ${y(count)})`, ...hide,
            }, group);
          }
          return el('circle', { class: 'lab-dot', cx: x(sizes[k]), cy: y(count), r: 4.5, ...hide }, group);
        }),
      );
    }

    // Names at the right-hand end of each curve, nudged apart where curves finish close together.
    if (labelled) {
      const end = (row: ChartRow): number => row.counts.reduce<number>((last, count) => count ?? last, 0);
      const ends = visible
        .filter((row) => !log || end(row) > 0)
        .map((row) => ({ row, at: y(end(row)) }))
        .sort((a, b) => a.at - b.at);
      const gap = 17;
      for (let k = 1; k < ends.length; k++) ends[k].at = Math.max(ends[k].at, ends[k - 1].at + gap);
      const over = ends.length ? ends[ends.length - 1].at - (height - m.bottom) : 0;
      if (over > 0) {
        ends[ends.length - 1].at -= over;
        for (let k = ends.length - 2; k >= 0; k--) ends[k].at = Math.min(ends[k].at, ends[k + 1].at - gap);
      }
      for (const { row, at } of ends) {
        const group = el('g', { class: 'lab-end', style: `--c: ${hue(row.index)}` }, plot);
        if (second(row.index)) group.setAttribute('data-second', '');
        el('line', { x1: width - m.right + 12, x2: width - m.right + 26, y1: at, y2: at }, group);
        el('text', { x: width - m.right + 32, y: at, dy: '0.32em' }, group).textContent = row.title;
      }
    }

    // -- the readout ------------------------------------------------------------------
    this.show = (index) => {
      dots.forEach((list) => list.forEach((dot, k) => dot.classList.toggle('lab-on', k === index)));
      if (index < 0 || !visible.length) {
        cross.setAttribute('visibility', 'hidden');
        tip.hidden = true;
        return;
      }
      const at = x(sizes[index]);
      cross.setAttribute('x1', String(at));
      cross.setAttribute('x2', String(at));
      cross.setAttribute('visibility', 'visible');
      const head = document.createElement('div');
      head.className = 'lab-tip-head';
      head.textContent = `n = ${sizes[index]}`;
      const list = visible.filter((row) => row.counts[index] !== null).sort((a, b) => b.counts[index]! - a.counts[index]!).map((row) => {
        const line = document.createElement('div');
        line.className = 'lab-tip-row';
        const value = document.createElement('strong');
        value.textContent = number(row.counts[index]!);
        const name = document.createElement('span');
        name.textContent = row.title;
        line.append(colourKey(row.index), value, name);
        return line;
      });
      tip.replaceChildren(head, ...list);
      tip.hidden = false;
      // Beside the crosshair, on whichever side has room.
      const room = at + 16 + tip.offsetWidth < width - 8;
      tip.style.left = `${room ? at + 16 : Math.max(4, at - 16 - tip.offsetWidth)}px`;
      tip.style.top = `${m.top + 6}px`;
    };
    this.read(Math.min(this.reading, sizes.length - 1));

    plot.onpointermove = (event) => {
      const box = plot.getBoundingClientRect();
      const at = ((event.clientX - box.left) / box.width) * width;
      let nearest = 0;
      sizes.forEach((n, k) => {
        if (Math.abs(x(n) - at) < Math.abs(x(sizes[nearest]) - at)) nearest = k;
      });
      if (nearest !== this.reading) this.read(nearest);
    };
    plot.onpointerleave = () => {
      if (document.activeElement !== plot) this.read(-1);
    };
  }
}
