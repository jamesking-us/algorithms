// Draws the map of the catalog on a canvas, and moves about it by wheel, pinch, drag and call.
//
// The two directions are scaled apart: the whole map fills whatever shape the canvas has, wide on a desk and
// tall on a phone, and a module, which is a long low band, can fill it too. Dots and names keep their size on
// screen: zooming in makes room for more names.

import type { Layout, Spot } from './map';

export interface Dot extends Spot {
  title: string;
  module: string;
  /** How many topics it leads to in the end: what decides which are named first. */
  weight: number;
  before: string[];
}

/** What the page wants seen. Everything outside it is dimmed. */
export interface Focus {
  chosen: string | null;
  /** The topics that lead to the chosen one. */
  chain: Set<string>;
  /** The topics the chosen one opens up directly. */
  opens: Set<string>;
  /** A course's topics, in order. */
  path: string[];
  module: string | null;
  /** What a search has found, while one is being typed. */
  matches: Set<string> | null;
  /** The topics suggested next, ringed. */
  next: Set<string>;
  watched: Set<string>;
  passed: Set<string>;
}

export const NO_FOCUS: Focus = { chosen: null, chain: new Set(), opens: new Set(), path: [], module: null, matches: null, next: new Set(), watched: new Set(), passed: new Set() };

const HEAD = 24;
const FOOT = 8;
/** Rows of air above the first band and below the last one. */
const AIR = 1.5;
/** Zooming in stops when the rows and columns are this many pixels apart: every name has room by then. */
const ROOMY = 30;
const ROOMY_ACROSS = 340;
const FONT = "Inter, ui-sans-serif, system-ui, -apple-system, 'Segoe UI', Roboto, 'Helvetica Neue', Arial, sans-serif";
const LONGEST_NAME = 36;

interface Colours {
  bg: string; text: string; muted: string; line: string; tint: string; accent: string; done: string; series: string[];
}

interface Zoom { x: number; y: number }
type Box = [left: number, top: number, right: number, bottom: number];
const overlap = (a: Box, b: Box) => a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3];

export class MapView {
  focus: Focus = NO_FOCUS;
  /** Called when a topic is clicked or tapped, or null for a click on nothing. */
  onChoose: (id: string | null) => void = () => {};
  onHover: (id: string | null, x: number, y: number) => void = () => {};

  private readonly byId: Map<string, Dot>;
  private readonly colourOf = new Map<string, number>();
  private readonly pen: CanvasRenderingContext2D;
  private colours!: Colours;
  private width = 0;
  private height = 0;
  private gutter = 0;
  /** How many times larger than the whole map in view, across and down. */
  private zoom: Zoom = { x: 1, y: 1 };
  private left = 0;
  private top = 0;
  private waiting = false;
  private moving = 0;
  private readonly fingers = new Map<number, { x: number; y: number }>();
  private dragged = 0;

  constructor(
    private readonly canvas: HTMLCanvasElement,
    private readonly map: Layout,
    private readonly dots: Dot[],
    private readonly names: Record<string, string>,
  ) {
    this.pen = canvas.getContext('2d')!;
    this.byId = new Map(dots.map((dot) => [dot.id, dot]));
    map.bands.forEach((band, k) => this.colourOf.set(band.module, k));
    // The names most worth reading come first when there is not room for all.
    this.dots = dots.slice().sort((a, b) => b.weight - a.weight || a.y - b.y);
    this.readColours();
    new MutationObserver(() => { this.readColours(); this.draw(); }).observe(document.documentElement, { attributes: true, attributeFilter: ['data-theme'] });
    new ResizeObserver(() => this.resize()).observe(canvas);
    this.resize();
    this.listen();
  }

  /** The colour of a module's dots, as a CSS value. Bands beside each other never share one. */
  colour(module: string): string {
    return `var(--series-${((this.colourOf.get(module) ?? 0) % 8) + 1})`;
  }

  private readColours(): void {
    const style = getComputedStyle(this.canvas);
    const read = (name: string) => style.getPropertyValue(name).trim();
    this.colours = {
      bg: read('--stage-bg'), text: read('--stage-text'), muted: read('--stage-muted'), line: read('--map-line'), tint: read('--map-tint'),
      accent: read('--accent'), done: read('--done'), series: Array.from({ length: 8 }, (_, k) => read(`--series-${k + 1}`)),
    };
  }

  // -- where things are ---------------------------------------------------------------------

  private get plotWidth(): number { return this.width - this.gutter; }
  private get plotHeight(): number { return this.height - HEAD - FOOT; }
  /** A column and a row in pixels, with the whole map in view. */
  private get least(): Zoom { return { x: this.plotWidth / this.map.columns, y: this.plotHeight / (this.map.rows + 2 * AIR) }; }
  private get closest(): Zoom { return { x: Math.max(1, ROOMY_ACROSS / this.least.x), y: Math.max(1, ROOMY / this.least.y) }; }
  private get across(): number { return this.least.x * this.zoom.x; }
  private get down(): number { return this.least.y * this.zoom.y; }
  private atX(x: number): number { return this.gutter + this.left + x * this.across; }
  private atY(y: number): number { return HEAD + this.top + (y + AIR) * this.down; }

  private resize(): void {
    const { clientWidth, clientHeight } = this.canvas;
    if (clientWidth === 0 || (clientWidth === this.width && clientHeight === this.height)) return;
    const middle = this.width > 0 ? this.middle() : null;
    [this.width, this.height] = [clientWidth, clientHeight];
    this.gutter = clientWidth >= 700 ? 156 : 0;
    const ratio = Math.min(3, window.devicePixelRatio || 1);
    this.canvas.width = Math.round(clientWidth * ratio);
    this.canvas.height = Math.round(clientHeight * ratio);
    if (middle) this.centre(middle.x, middle.y);
    this.settle();
    this.draw();
  }

  private middle(): { x: number; y: number } {
    return { x: (this.plotWidth / 2 - this.left) / this.across, y: (this.plotHeight / 2 - this.top) / this.down - AIR };
  }

  private centre(x: number, y: number): void {
    this.left = this.plotWidth / 2 - x * this.across;
    this.top = this.plotHeight / 2 - (y + AIR) * this.down;
  }

  /** Keep the map over the canvas, with no empty edge. */
  private settle(): void {
    this.zoom = this.within(this.zoom);
    this.left = Math.min(0, Math.max(this.plotWidth * (1 - this.zoom.x), this.left));
    this.top = Math.min(0, Math.max(this.plotHeight * (1 - this.zoom.y), this.top));
    // With the whole map in view there is nowhere to drag it to: a finger then scrolls the page.
    this.canvas.style.touchAction = this.zoomed ? 'none' : 'pan-x pan-y';
    this.canvas.classList.toggle('map-zoomed', this.zoomed);
  }

  private get zoomed(): boolean { return this.zoom.x > 1.001 || this.zoom.y > 1.001; }

  private within({ x, y }: Zoom): Zoom {
    const { closest } = this;
    return { x: Math.min(closest.x, Math.max(1, x)), y: Math.min(closest.y, Math.max(1, y)) };
  }

  /** Zoom by a factor about a point of the canvas, by default its middle. */
  zoomBy(factor: number, x = this.gutter + this.plotWidth / 2, y = HEAD + this.plotHeight / 2, glide = false): void {
    // Slower across, so that both directions come to their closest together.
    const { closest } = this;
    const share = closest.y > 1 ? Math.min(1, Math.log(closest.x) / Math.log(closest.y)) : 1;
    const zoom = this.within({ x: this.zoom.x * factor ** share, y: this.zoom.y * factor });
    const [px, py] = [x - this.gutter, y - HEAD];
    this.go({ zoom, left: px - (px - this.left) * (zoom.x / this.zoom.x), top: py - (py - this.top) * (zoom.y / this.zoom.y) }, glide);
  }

  panBy(x: number, y: number, glide = false): void {
    this.go({ zoom: this.zoom, left: this.left + x, top: this.top + y }, glide);
  }

  whole(): void {
    this.go({ zoom: { x: 1, y: 1 }, left: 0, top: 0 }, true);
  }

  /** Bring topics into view, as large as they fit. */
  show(ids: Iterable<string>, glide = true): void {
    const dots = [...ids].flatMap((id) => this.byId.get(id) ?? []);
    if (dots.length === 0) return;
    const [xs, ys] = [dots.map((dot) => dot.x), dots.map((dot) => dot.y)];
    const [x0, x1, y0, y1] = [Math.min(...xs), Math.max(...xs), Math.min(...ys), Math.max(...ys)];
    // Room at the right for the names, which stand to the right of their dots.
    const { least, closest } = this;
    const zoom = this.within({
      x: Math.min(closest.x * 0.7, (this.plotWidth * 0.64) / (Math.max(0.6, x1 - x0) * least.x)),
      y: Math.min(closest.y * 0.8, (this.plotHeight * 0.86) / (Math.max(1, y1 - y0) * least.y)),
    });
    this.go({
      zoom,
      left: this.plotWidth * 0.45 - ((x0 + x1) / 2) * least.x * zoom.x,
      top: this.plotHeight / 2 - ((y0 + y1) / 2 + AIR) * least.y * zoom.y,
    }, glide);
  }

  /** Move just far enough that a topic is well inside the view. */
  reveal(id: string): void {
    const dot = this.byId.get(id);
    if (!dot) return;
    const [x, y] = [this.atX(dot.x), this.atY(dot.y)];
    const [mx, my] = [this.plotWidth * 0.18, this.plotHeight * 0.14];
    const dx = Math.max(0, this.gutter + mx - x) - Math.max(0, x - (this.width - mx));
    const dy = Math.max(0, HEAD + my - y) - Math.max(0, y - (HEAD + this.plotHeight - my));
    if (dx !== 0 || dy !== 0) this.panBy(dx, dy, true);
  }

  private go(to: { zoom: Zoom; left: number; top: number }, glide: boolean): void {
    cancelAnimationFrame(this.moving);
    const from = { zoom: this.zoom, left: this.left, top: this.top };
    const place = (share: number) => {
      this.zoom = { x: from.zoom.x + (to.zoom.x - from.zoom.x) * share, y: from.zoom.y + (to.zoom.y - from.zoom.y) * share };
      this.left = from.left + (to.left - from.left) * share;
      this.top = from.top + (to.top - from.top) * share;
      this.settle();
      this.draw();
    };
    if (!glide || window.matchMedia('(prefers-reduced-motion: reduce)').matches) {
      place(1);
      return;
    }
    const began = performance.now();
    const frame = (now: number) => {
      const t = Math.min(1, Math.max(0, now - began) / 320);
      place(1 - (1 - t) ** 3);
      if (t < 1) this.moving = requestAnimationFrame(frame);
    };
    this.moving = requestAnimationFrame(frame);
  }

  // -- the pointer --------------------------------------------------------------------------

  private find(x: number, y: number, within: number): Dot | null {
    if (x < this.gutter || y < HEAD) return null;
    let best: Dot | null = null;
    let least = within;
    for (const dot of this.dots) {
      const distance = Math.hypot(this.atX(dot.x) - x, this.atY(dot.y) - y);
      // Between two about as near, the one that is lit is the one meant.
      const felt = this.lit(dot.id) ? distance : distance * 1.6;
      if (felt < least) [best, least] = [dot, felt];
    }
    return best;
  }

  private listen(): void {
    const { canvas, fingers } = this;
    const at = (event: { clientX: number; clientY: number }) => {
      const box = canvas.getBoundingClientRect();
      return { x: event.clientX - box.left, y: event.clientY - box.top };
    };
    const spread = () => {
      const [a, b] = [...fingers.values()];
      return { gap: Math.max(1, Math.hypot(a.x - b.x, a.y - b.y)), x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 };
    };
    canvas.addEventListener('pointerdown', (event) => {
      if (event.button !== 0) return;
      if (fingers.size === 0) this.dragged = 0;
      fingers.set(event.pointerId, at(event));
      try {
        canvas.setPointerCapture(event.pointerId);
      } catch {
        // The pointer has already gone: there is nothing to hold on to.
      }
      this.onHover(null, 0, 0);
    });
    canvas.addEventListener('pointermove', (event) => {
      const now = at(event);
      const held = fingers.get(event.pointerId);
      if (!held) {
        if (event.pointerType === 'touch') return;
        const dot = this.find(now.x, now.y, 14);
        canvas.classList.toggle('map-over', dot !== null);
        this.onHover(dot?.id ?? null, dot ? this.atX(dot.x) : 0, dot ? this.atY(dot.y) : 0);
        return;
      }
      if (fingers.size === 2) {
        const before = spread();
        fingers.set(event.pointerId, now);
        const after = spread();
        this.dragged = Infinity;
        this.panBy(after.x - before.x, after.y - before.y);
        this.zoomBy(after.gap / before.gap, after.x, after.y);
        return;
      }
      fingers.set(event.pointerId, now);
      this.dragged += Math.hypot(now.x - held.x, now.y - held.y);
      if (this.dragged > 5) this.panBy(now.x - held.x, now.y - held.y);
    });
    canvas.addEventListener('pointerup', (event) => {
      const now = at(event);
      if (!fingers.delete(event.pointerId) || fingers.size > 0 || this.dragged > 5) return;
      this.onChoose(this.find(now.x, now.y, event.pointerType === 'touch' ? 26 : 14)?.id ?? null);
    });
    canvas.addEventListener('pointercancel', (event) => fingers.delete(event.pointerId));
    canvas.addEventListener('pointerleave', () => this.onHover(null, 0, 0));
    canvas.addEventListener('wheel', (event) => {
      // With the whole map in view, scrolling down goes on down the page.
      if (event.deltaY > 0 && !this.zoomed) return;
      event.preventDefault();
      const { x, y } = at(event);
      const lines = event.deltaMode === 1 ? 30 : 1;
      this.zoomBy(Math.exp(-Math.max(-120, Math.min(120, event.deltaY * lines)) * (event.ctrlKey ? 0.01 : 0.0022)), x, y);
      this.onHover(null, 0, 0);
    }, { passive: false });
  }

  // -- drawing --------------------------------------------------------------------------------

  private lit(id: string): boolean {
    const { matches, chosen, chain, opens, path, module } = this.focus;
    if (matches) return matches.has(id);
    if (chosen) return id === chosen || chain.has(id) || opens.has(id);
    if (path.length > 0) return path.includes(id);
    if (module) return this.byId.get(id)!.module === module;
    return true;
  }

  draw(): void {
    if (this.waiting) return;
    this.waiting = true;
    requestAnimationFrame(() => {
      this.waiting = false;
      this.paint();
    });
  }

  private paint(): void {
    const { pen, colours, width, height, gutter, focus } = this;
    if (width === 0) return;
    const ratio = this.canvas.width / width;
    pen.setTransform(ratio, 0, 0, ratio, 0, 0);
    pen.globalAlpha = 1;
    pen.fillStyle = colours.bg;
    pen.fillRect(0, 0, width, height);
    pen.save();
    pen.beginPath();
    pen.rect(gutter, HEAD, width - gutter, height - HEAD);
    pen.clip();
    this.paintGround();
    this.paintLinks();
    if (focus.path.length > 1 && !focus.chosen && !focus.matches) this.paintPath();
    const lit = new Set(this.dots.filter((dot) => this.lit(dot.id)).map((dot) => dot.id));
    this.paintDots(lit);
    // The names of the bands stand over the map on a narrow screen, and the names of topics keep off them.
    const taken = gutter === 0 ? this.bandNames() : [];
    this.paintNames(lit, taken.map((entry) => entry.box));
    pen.restore();
    if (gutter > 0) {
      pen.fillStyle = colours.bg;
      pen.fillRect(0, 0, gutter, height);
    }
    for (const { module, box, name } of gutter > 0 ? this.bandNames() : taken) this.paintBandName(module, box, name);
    this.paintHead();
  }

  private paintGround(): void {
    const { pen, colours, map, width, gutter } = this;
    pen.fillStyle = colours.tint;
    map.bands.forEach(({ top, bottom }, k) => {
      if (k % 2 === 0) pen.fillRect(gutter, this.atY(top - 0.8), width, (bottom - top + 1.6) * this.down);
    });
    pen.strokeStyle = colours.line;
    pen.lineWidth = 1;
    const end = map.alone.groups.length > 0 ? this.atY(map.alone.top - 2.2) : this.height;
    pen.globalAlpha = 0.6;
    pen.beginPath();
    for (let k = 1; k < map.columns; k++) {
      const x = Math.round(this.atX(k)) + 0.5;
      pen.moveTo(x, HEAD);
      pen.lineTo(x, end);
    }
    pen.stroke();
    pen.globalAlpha = 1;
    if (map.alone.groups.length > 0) {
      pen.setLineDash([4, 5]);
      pen.strokeStyle = colours.muted;
      pen.beginPath();
      pen.moveTo(gutter, Math.round(end) + 0.5);
      pen.lineTo(width, Math.round(end) + 0.5);
      pen.stroke();
      pen.setLineDash([]);
    }
  }

  private curve(from: Dot, to: Dot): void {
    const [x0, y0, x1, y1] = [this.atX(from.x), this.atY(from.y), this.atX(to.x), this.atY(to.y)];
    const bend = (x1 - x0) * 0.5;
    this.pen.moveTo(x0, y0);
    this.pen.bezierCurveTo(x0 + bend, y0, x1 - bend, y1, x1, y1);
  }

  private series(module: string): string {
    return this.colours.series[(this.colourOf.get(module) ?? 0) % 8];
  }

  private paintLinks(): void {
    const { pen, colours, focus } = this;
    const quiet = focus.matches !== null || focus.chosen !== null || focus.path.length > 0 || focus.module !== null;
    const strong: { from: Dot; to: Dot }[] = [];
    // One stroke for all the links of a module: a stroke for each of several hundred is slow on a phone.
    for (const { module } of this.map.bands) {
      const near: [Dot, Dot][] = [];
      const far: [Dot, Dot][] = [];
      for (const to of this.dots) for (const id of to.before) {
        const from = this.byId.get(id)!;
        if (from.module !== module) continue;
        if (!focus.matches && focus.chosen) {
          const leads = focus.chain.has(from.id) && (to.id === focus.chosen || focus.chain.has(to.id));
          if (leads || (from.id === focus.chosen && focus.opens.has(to.id))) strong.push({ from, to });
        } else if (!focus.matches && focus.path.length === 0 && focus.module && (from.module === focus.module || to.module === focus.module)) {
          strong.push({ from, to });
        }
        (to.module === module ? near : far).push([from, to]);
      }
      pen.strokeStyle = this.series(module);
      pen.lineWidth = 1;
      for (const [links, alpha] of [[far, quiet ? 0.05 : 0.17], [near, quiet ? 0.07 : 0.42]] as const) {
        pen.globalAlpha = alpha;
        pen.beginPath();
        for (const [from, to] of links) this.curve(from, to);
        pen.stroke();
      }
    }
    for (const { from, to } of strong) {
      pen.globalAlpha = focus.chosen ? 0.95 : from.module === to.module ? 0.65 : 0.28;
      pen.lineWidth = focus.chosen ? 2 : 1.2;
      pen.strokeStyle = !focus.chosen ? this.series(from.module) : from.id === focus.chosen ? colours.muted : colours.accent;
      if (focus.chosen && from.id === focus.chosen) pen.setLineDash([5, 4]);
      pen.beginPath();
      this.curve(from, to);
      pen.stroke();
      pen.setLineDash([]);
    }
    pen.globalAlpha = 1;
  }

  /** A course is one line through its topics, in teaching order. It may run backwards: a course has its own order. */
  private paintPath(): void {
    const { pen, colours, focus } = this;
    const dots = focus.path.flatMap((id) => this.byId.get(id) ?? []);
    pen.strokeStyle = colours.accent;
    pen.lineWidth = 1.8;
    pen.lineJoin = 'round';
    pen.globalAlpha = 0.7;
    pen.beginPath();
    dots.forEach((dot, k) => {
      const [x, y] = [this.atX(dot.x), this.atY(dot.y)];
      if (k === 0) pen.moveTo(x, y);
      else pen.lineTo(x, y);
    });
    pen.stroke();
    pen.globalAlpha = 1;
  }

  private radius(dot: Dot): number {
    const base = Math.min(6, Math.max(1.7, Math.min(this.down * 0.5, this.across * 0.12)));
    const grown = base + Math.min(1.1, Math.log2(1 + dot.weight) * 0.16) * Math.min(2.5, base * 0.75);
    return dot.id === this.focus.chosen ? grown + 2.5 : grown;
  }

  private paintDots(lit: Set<string>): void {
    const { pen, colours, focus } = this;
    // Dim ones first, so that the lit ones lie over them.
    for (const pass of [false, true]) for (const dot of this.dots) {
      if (lit.has(dot.id) !== pass) continue;
      const [x, y, r] = [this.atX(dot.x), this.atY(dot.y), this.radius(dot)];
      if (x < this.gutter - 20 || x > this.width + 20 || y < 0 || y > this.height + 20) continue;
      pen.globalAlpha = pass ? 1 : 0.2;
      pen.fillStyle = this.series(dot.module);
      pen.beginPath();
      pen.arc(x, y, r, 0, 2 * Math.PI);
      pen.fill();
      if (dot.id === focus.chosen) {
        pen.lineWidth = 2.5;
        pen.strokeStyle = colours.text;
        pen.stroke();
      } else if (pass && focus.next.has(dot.id) && !focus.chosen && focus.path.length === 0 && !focus.matches) {
        pen.lineWidth = 1.6;
        pen.strokeStyle = colours.text;
        pen.beginPath();
        pen.arc(x, y, r + 3, 0, 2 * Math.PI);
        pen.stroke();
      }
      const passed = focus.passed.has(dot.id);
      if (passed || focus.watched.has(dot.id)) {
        // A tick on a small disc at the shoulder of the dot, large enough to see on the whole map. The disc is
        // filled for a topic passed.
        const [cx, cy, s] = [x + r * 0.8, y - r * 0.8, Math.max(3.6, r * 0.75)];
        pen.fillStyle = colours.bg;
        pen.beginPath();
        pen.arc(cx, cy, s + (passed ? 2 : 1), 0, 2 * Math.PI);
        pen.fill();
        if (passed) {
          pen.fillStyle = colours.done;
          pen.beginPath();
          pen.arc(cx, cy, s + 0.5, 0, 2 * Math.PI);
          pen.fill();
        }
        pen.strokeStyle = passed ? colours.bg : colours.done;
        pen.lineWidth = Math.max(1.5, s * 0.32);
        pen.lineCap = 'round';
        pen.beginPath();
        pen.moveTo(cx - s * 0.6, cy);
        pen.lineTo(cx - s * 0.1, cy + s * 0.5);
        pen.lineTo(cx + s * 0.65, cy - s * 0.5);
        pen.stroke();
        pen.lineCap = 'butt';
      }
    }
    pen.globalAlpha = 1;
  }

  private paintNames(lit: Set<string>, taken: Box[]): void {
    const { pen, colours, focus, width, height, gutter } = this;
    const narrow = gutter === 0;
    const size = narrow ? 11 : 12;
    const focused = focus.chosen !== null || focus.path.length > 0 || focus.module !== null || focus.matches !== null;
    const order = new Map(focus.path.map((id, k) => [id, k + 1]));
    const rank = (dot: Dot) =>
      dot.id === focus.chosen ? 0
      : this.byId.get(focus.chosen ?? '')?.before.includes(dot.id) ? 1
      : focus.opens.has(dot.id) ? 2
      : 3;
    const wanted = this.dots.filter((dot) => lit.has(dot.id));
    if (focus.chosen) wanted.sort((a, b) => rank(a) - rank(b));
    const discs = this.dots.flatMap((dot): (Box & { id?: string })[] => {
      const [x, y, r] = [this.atX(dot.x), this.atY(dot.y), Math.min(4, this.radius(dot))];
      if (x < gutter || x > width || y < HEAD || y > height || (focused && !lit.has(dot.id))) return [];
      return [Object.assign([x - r, y - r, x + r, y + r] as Box, { id: dot.id })];
    });
    // On the whole map only a few names: the drawing itself is what is to be seen first.
    let left = focused ? 90 : Math.max(narrow ? 5 : 10, ((this.plotWidth * this.plotHeight) / 42000) * this.zoom.x * this.zoom.y);
    // How many dots a name may lie over: on the whole map it can hardly avoid them.
    const spare = this.zoom.y < 1.6 && !focused ? 2 : 0;
    pen.textBaseline = 'middle';
    pen.lineJoin = 'round';
    const ink: (() => void)[] = [];
    for (const dot of wanted) {
      if (left <= 0) break;
      const [x, y, r] = [this.atX(dot.x), this.atY(dot.y), this.radius(dot)];
      if (x < gutter || x > width || y < HEAD + 4 || y > height - 4) continue;
      const chosen = dot.id === focus.chosen;
      const number = order.get(dot.id);
      const name = dot.title.length > LONGEST_NAME && !chosen ? `${dot.title.slice(0, LONGEST_NAME - 1).trimEnd()}…` : dot.title;
      const text = number !== undefined && !focus.chosen ? `${number}. ${name}` : name;
      pen.font = `${chosen ? 700 : rank(dot) < 3 || !focused ? 600 : 500} ${chosen ? size + 2 : size}px ${FONT}`;
      const long = pen.measureText(text).width;
      const half = size * 0.66;
      const ringed = !focused && focus.next.has(dot.id);
      const aside = r + (focus.watched.has(dot.id) || focus.passed.has(dot.id) || ringed ? 7 : 4);
      const places: Box[] = [
        [x + aside, y - half, x + aside + long, y + half],
        [x - r - (ringed ? 7 : 4) - long, y - half, x - r - (ringed ? 7 : 4), y + half],
        [x - long / 2, y - r - 3 - 2 * half, x + long / 2, y - r - 3],
        [x - long / 2, y + r + 3, x + long / 2, y + r + 3 + 2 * half],
      ];
      // The chosen topic's lines run out to its left and right: its name goes over it if it can.
      if (chosen) places.unshift(...places.splice(2));
      const free = (over: number) => places.find((place) => {
        if (place[0] < gutter + 2 || place[2] > width - 3 || place[1] < HEAD || place[3] > height) return false;
        if (taken.some((other) => overlap(place, other))) return false;
        if (chosen) return true;
        let covered = 0;
        for (const disc of discs) if (disc.id !== dot.id && overlap(place, disc) && ++covered > over) return false;
        return true;
      });
      // Every topic on the way to the chosen one should have its name, even over the edge of another's dot.
      const box = free(spare) ?? (focus.chosen ? free(1) : undefined);
      if (!box) continue;
      left -= 1;
      taken.push([box[0] - 3, box[1] - 1, box[2] + 3, box[3] + 1]);
      const font = pen.font;
      ink.push(() => {
        pen.font = font;
        pen.textAlign = 'left';
        pen.lineWidth = 4;
        pen.strokeStyle = colours.bg;
        pen.globalAlpha = 0.88;
        pen.strokeText(text, box[0], (box[1] + box[3]) / 2);
        pen.globalAlpha = 1;
        pen.fillStyle = colours.text;
        pen.fillText(text, box[0], (box[1] + box[3]) / 2);
      });
    }
    for (const put of ink) put();
  }

  /** The bands' names: in a margin of their own where there is room, else at the right edge, where the map is emptiest. */
  private bandNames(): { module: string; name: string; box: Box }[] {
    const { pen, gutter, width, height, map } = this;
    const size = gutter > 0 ? 12 : 9.5;
    pen.font = `650 ${size}px ${FONT}`;
    const out: { module: string; name: string; box: Box }[] = [];
    const put = (module: string, name: string, top: number, bottom: number) => {
      const [from, to] = [Math.max(HEAD, top), Math.min(height, bottom)];
      if (to - from < Math.min(size, (bottom - top) * 0.6)) return;
      const y = (from + to) / 2;
      const long = pen.measureText(name).width + 14;
      out.push({ module, name, box: gutter > 0 ? [12, y - size * 0.7, 12 + long, y + size * 0.7] : [width - long - 5, y - size * 0.7, width - 3, y + size * 0.7] });
    };
    for (const { module, top, bottom } of map.bands) put(module, this.names[module], this.atY(top - 0.8), this.atY(bottom + 0.8));
    if (map.alone.groups.length > 0) put('', 'Stand on their own', this.atY(map.alone.top - 2.2), this.atY(map.alone.bottom + 1));
    return out;
  }

  private paintBandName(module: string, box: Box, name: string): void {
    const { pen, colours, gutter, focus } = this;
    const quiet = focus.module !== null && focus.module !== module;
    pen.font = `650 ${gutter > 0 ? 12 : 9.5}px ${FONT}`;
    pen.textAlign = 'left';
    pen.textBaseline = 'middle';
    const y = (box[1] + box[3]) / 2;
    if (gutter === 0) {
      pen.globalAlpha = 0.8;
      pen.fillStyle = colours.bg;
      pen.fillRect(box[0] - 2, box[1], box[2] - box[0] + 5, box[3] - box[1]);
    }
    pen.globalAlpha = quiet ? 0.5 : 1;
    if (module) {
      pen.fillStyle = this.series(module);
      pen.beginPath();
      pen.arc(box[0] + 4, y, 3.4, 0, 2 * Math.PI);
      pen.fill();
    }
    pen.fillStyle = module ? colours.text : colours.muted;
    pen.fillText(name, box[0] + (module ? 11 : 0), y + 0.5);
    pen.globalAlpha = 1;
  }

  /** Over each column, how long the longest chain before its topics is. */
  private paintHead(): void {
    const { pen, colours, map, width, gutter } = this;
    pen.fillStyle = colours.bg;
    pen.fillRect(0, 0, width, HEAD);
    pen.fillStyle = colours.muted;
    pen.font = `600 ${gutter > 0 ? 11.5 : 10}px ${FONT}`;
    pen.textBaseline = 'middle';
    pen.textAlign = 'center';
    pen.save();
    pen.beginPath();
    pen.rect(gutter, 0, width - gutter, HEAD);
    pen.clip();
    for (let k = 0; k < map.columns; k++) {
      const text = k > 0 ? String(k) : this.across > 66 ? 'Start here' : 'Start';
      pen.fillText(text, this.atX(k + 0.5), HEAD / 2 + 1);
    }
    pen.restore();
    if (gutter > 0) {
      pen.textAlign = 'left';
      pen.fillText('Topics before it', 12, HEAD / 2 + 1);
    }
    pen.strokeStyle = colours.line;
    pen.lineWidth = 1;
    pen.beginPath();
    pen.moveTo(0, HEAD - 0.5);
    pen.lineTo(width, HEAD - 0.5);
    pen.stroke();
  }
}
