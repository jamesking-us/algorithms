// An array drawn as a row of bars. Each bar follows its value as it moves between
// positions, so swaps read as two bars trading places.

import * as THREE from 'three';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import type { ArrayState, State, Structure } from '../model';
import { formatNumber } from '../plane';
import { damp, dampColor, type SceneView } from '../stage';
import type { Theme } from '../theme';
import type { TraceEvent } from '../trace';
import { nameLayout } from '../labelfit';
import { indexStep, label, LEAST, removeLabel, setText } from './labels';

const PITCH = 1.25;
const BAR = 1;
const BELOW = 2.1; // room under the floor for indices, ranges and pointers
/** More room under the floor when some names under the bars take two lines. */
const NAME_DROP = 0.34;
/** More again when both the pointers and the ranges under it have names, on a line each. */
const CROWDED = 0.9;
const ABOVE = 1.0; // room over the tallest bar for its value

const MIRROR_VERTEX = /* glsl */ `
  varying float vDepth;
  void main() {
    vec4 world = modelMatrix * vec4(position, 1.0);
    vDepth = world.y;
    gl_Position = projectionMatrix * viewMatrix * world;
  }
`;

const MIRROR_FRAGMENT = /* glsl */ `
  uniform vec3 uColor;
  uniform float uFloor;
  uniform float uOpacity;
  varying float vDepth;
  void main() {
    float fade = 1.0 - smoothstep(0.0, 2.2, uFloor - vDepth);
    gl_FragColor = vec4(uColor, uOpacity * fade * fade);
    #include <colorspace_fragment>
  }
`;

interface Bar {
  mesh: THREE.Mesh<THREE.BoxGeometry, THREE.MeshStandardMaterial>;
  mirror: THREE.Mesh<THREE.BoxGeometry, THREE.ShaderMaterial>;
  value: CSS2DObject;
  /** The element's name, under the floor in place of its index, for an array whose elements have names. */
  name: CSS2DObject | null;
  x: number;
  height: number;
  /** How far above the floor the bar starts: above zero for a bar hanging below a zero line. */
  base: number;
  lift: number;
  glow: number;
  opacity: number;
  target: { x: number; height: number; base: number; lift: number; glow: number; opacity: number; color: THREE.Color };
  /** Whether the bar's value is shown. An empty slot has none. */
  labelled: boolean;
  seen: boolean;
}

interface RangeBar {
  mesh: THREE.Mesh<THREE.BoxGeometry, THREE.MeshBasicMaterial>;
  name: CSS2DObject;
  lo: number;
  hi: number;
  /** Which line of labels this range's name sits on, so neighbouring names do not collide. */
  row: number;
  target: { lo: number; hi: number };
}

const RANGE_COLORS = ['#56B4E9', '#E69F00', '#CC79A7', '#009E73'];
const WORLD = new THREE.Vector3();
const WORLD_SCALE = new THREE.Vector3();

export class ArrayView implements SceneView {
  readonly group = new THREE.Group();
  private readonly box = new THREE.BoxGeometry(1, 1, 1);
  private readonly bars = new Map<number, Bar>();
  private readonly indices: CSS2DObject[] = [];
  private readonly ranges = new Map<string, RangeBar>();
  /** Lines along the floor under the stretches an invariant covers (see `invariant`). */
  private readonly kept: THREE.Mesh<THREE.BoxGeometry, THREE.MeshBasicMaterial>[] = [];
  private readonly pointers = new Map<string, { object: CSS2DObject; x: number; row: number; targetX: number; targetRow: number }>();
  private readonly floor: THREE.Mesh<THREE.BoxGeometry, THREE.MeshBasicMaterial>;
  /** The line bars stand on or hang from when some values are negative. */
  private readonly zeroLine: THREE.Mesh<THREE.BoxGeometry, THREE.MeshBasicMaterial>;
  private readonly title: CSS2DObject;
  private theme!: Theme;
  private readonly n: number;
  private readonly tallest: number;
  private last: { a: ArrayState; focus: TraceEvent | null } | null = null;
  private pointerRows = 0;
  /** Whether the elements carry names, which replace the indices under the bars. */
  private readonly labelled: boolean;
  /** Extra room under the floor for names set on two lines, or 0. */
  private readonly drop: number;
  /** Room under the floor for indices, ranges and pointers. */
  private readonly below: number;

  /** `final` is the array at the end of the trace; its length fixes the layout. */
  /** How far the slots stand right of centre, to leave room on the left for the array's name. */
  readonly shift: number;

  /**
   * `titled` says the array shares the stage with others, so its name is shown beside it; `crowded`
   * that names of places and of stretches of it are written under the bars at the same time.
   */
  constructor(final: ArrayState, options: { tallest?: number; titled?: boolean; crowded?: boolean } = {}) {
    this.shift = options.titled ? Math.min(3.2, 0.27 * final.id.length + 0.2) / 2 : 0;
    this.labelled = !!final.labelled;
    this.drop = this.labelled && final.items.some((item) => nameLayout(item.label ?? '').wrap) ? NAME_DROP : 0;
    this.n = Math.max(1, final.items.length);
    this.tallest = options.tallest ?? Math.max(4, this.n * PITCH * 0.4);
    this.below = BELOW + (options.crowded ? CROWDED : 0);
    this.floor = new THREE.Mesh(this.box, new THREE.MeshBasicMaterial({ transparent: true, opacity: 0.5 }));
    this.floor.scale.set(this.n * PITCH + 0.6, 0.03, 0.03);
    this.floor.position.set(this.shift, this.floorY, BAR / 2);
    this.group.add(this.floor);
    this.zeroLine = new THREE.Mesh(this.box, new THREE.MeshBasicMaterial({ transparent: true, opacity: 0 }));
    this.zeroLine.scale.set(this.n * PITCH + 0.6, 0.025, 0.025);
    this.zeroLine.position.set(this.shift, this.floorY, BAR / 2);
    this.group.add(this.zeroLine);
    // The name ends just short of the first slot, however long it is.
    this.title = label('ap-title ap-end', final.id);
    this.title.position.set(this.slotX(0) - PITCH * 0.5 - 0.12, this.floorY + 0.45, BAR / 2);
    this.group.add(this.title);
    for (let i = 0; i < this.n; i++) {
      const index = label('ap-index', String(i));
      index.position.set(this.slotX(i), this.floorY - 0.5, BAR / 2);
      this.group.add(index);
      this.indices.push(index);
    }
  }

  size(): { width: number; height: number } {
    return { width: this.n * PITCH + 1.5 + 2 * this.shift, height: this.tallest + ABOVE + this.below + this.drop };
  }

  private get floorY(): number {
    return -(this.tallest + ABOVE + this.below + this.drop) / 2 + this.below + this.drop;
  }

  private slotX(i: number): number {
    return (i - (this.n - 1) / 2) * PITCH + this.shift;
  }

  /** How the bar for an item is meant to look now, for a view that draws the item a second time. */
  look(key: number): { color: THREE.Color; glow: number; lift: number } | undefined {
    return this.bars.get(key)?.target;
  }

  /** How high above the floor zero sits: none unless some value is negative. */
  private zeroHeight(a: ArrayState): number {
    if (a.min >= 0) return 0;
    const top = Math.max(a.max, 0);
    return (this.tallest * -a.min) / (top - a.min);
  }

  /** Where a bar starts above the floor and how tall it is. */
  private barShape(a: ArrayState, value: number): { base: number; height: number } {
    if (a.min < 0) {
      // With negative values, bars measure from a zero line: positive ones stand on it,
      // negative ones hang from it, so a sign can be read at a glance.
      const scale = this.tallest / (Math.max(a.max, 0) - a.min);
      const zero = this.zeroHeight(a);
      const height = Math.max(0.12, Math.abs(value) * scale);
      return { base: value >= 0 ? zero : Math.max(0, zero - height), height };
    }
    // Equal values share one height: none at all if they are all zero, half otherwise.
    const span = a.max - a.min;
    const t = span > 0 ? (value - a.min) / span : value === 0 ? 0 : 0.5;
    return { base: 0, height: 0.5 + t * (this.tallest - 0.5) };
  }

  /**
   * Underline the stretches an invariant covers at this step, along the floor the bars stand on:
   * green where it holds, grey while a loop is part way through restoring it, red where it is broken.
   */
  invariant(spans: readonly { lo: number; hi: number; tone: 'holds' | 'between' | 'broken' }[]): void {
    const colours = { holds: '#009E73', between: '#8a8f98', broken: '#D55E00' };
    spans.forEach((span, k) => {
      let line = this.kept[k];
      if (!line) {
        line = new THREE.Mesh(this.box, new THREE.MeshBasicMaterial());
        this.kept.push(line);
        this.group.add(line);
      }
      const left = this.slotX(span.lo) - PITCH / 2 + 0.04;
      const right = this.slotX(span.hi) + PITCH / 2 - 0.04;
      line.visible = true;
      line.material.color.set(colours[span.tone]);
      line.scale.set(Math.max(0.05, right - left), 0.13, 0.06);
      line.position.set((left + right) / 2, this.floorY, BAR / 2 + 0.02);
    });
    for (let k = spans.length; k < this.kept.length; k++) this.kept[k].visible = false;
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    this.floor.material.color.set(theme.idleHigh);
    this.zeroLine.material.color.set(theme.idleHigh);
    if (this.last) this.sync(this.last.a, this.last.focus);
  }

  sync(structure: Structure, focus: TraceEvent | null, state?: State): void {
    const a = structure as ArrayState;
    this.last = { a, focus };
    this.zeroLine.position.y = this.floorY + this.zeroHeight(a);
    this.zeroLine.material.opacity = a.min < 0 ? 0.7 : 0;
    // With several arrays on stage, each one is labelled with its name.
    if (state) {
      const arrays = state.order.filter((id) => state.structures[id].kind === 'array').length;
      this.title.element.classList.toggle('ap-hidden', arrays < 2);
    }
    const mine = focus && focus.id === a.id ? focus : null;
    const theme = this.theme;

    // Bars outside every named range are dimmed, which shows where the work is happening.
    const ranges = Object.values(a.ranges);
    const inRange = (i: number) =>
      a.layout === 'heap' ? i < a.heap : ranges.length === 0 || ranges.some((r) => i >= r.lo && i <= r.hi);

    for (const bar of this.bars.values()) bar.seen = false;
    a.items.forEach((item, i) => {
      let bar = this.bars.get(item.key);
      const { base, height } = this.barShape(a, item.value);
      if (!bar) {
        bar = this.createBar(this.slotX(i), height, base);
        this.bars.set(item.key, bar);
      }
      if (bar.name) {
        const name = item.label ?? '';
        if (bar.name.element.textContent !== name) {
          // A long name is shrunk a little, or set on two lines, rather than cut short.
          const fit = nameLayout(name);
          bar.name.element.style.setProperty('--fit', String(fit.fit));
          bar.name.element.classList.toggle('ap-wrap', fit.wrap);
        }
        setText(bar.name, name);
        bar.name.element.title = name;
      }
      bar.seen = true;
      const target = bar.target;
      target.x = this.slotX(i);
      target.height = height;
      target.base = base;
      target.lift = 0;
      target.opacity = inRange(i) ? 1 : 0.28;

      const span = a.max - a.min;
      const t = span > 0 ? (item.value - a.min) / span : 0.5;
      const mark = a.marks[i];
      if (mark) {
        target.color.set(theme.states[mark] ?? theme.idleHigh);
        target.glow = 0.45;
        if (mark === 'done' || mark === 'rejected') target.opacity = Math.max(target.opacity, mark === 'done' ? 1 : 0.5);
      } else {
        target.color.set(theme.idleLow).lerp(new THREE.Color(theme.idleHigh), t);
        target.glow = 0.06;
      }

      if (mine && (mine.i === i || mine.j === i)) {
        if (mine.op === 'array.compare' || mine.op === 'array.get') {
          target.color.set(mine.op === 'array.compare' ? theme.focus.compare : theme.focus.read);
          target.lift = 0.45;
          target.glow = 0.95;
          target.opacity = 1;
        } else if (mine.op === 'array.swap' || mine.op === 'array.set') {
          target.color.set(mine.op === 'array.swap' ? theme.focus.swap : theme.focus.write);
          target.glow = 0.95;
          target.opacity = 1;
        } else if (mine.op === 'array.mark') {
          target.glow = 1.1;
        }
      }
      // A slot past the values in use is a low, empty tile; one past the capacity is not there at all.
      bar.labelled = i < a.size;
      if (i >= a.size) {
        const touched = mine !== null && (mine.i === i || mine.j === i);
        target.height = 0.16;
        target.base = 0;
        target.opacity = i >= a.capacity ? 0 : touched ? 0.9 : 0.4;
        if (!touched) {
          target.color.set(theme.idleLow);
          target.glow = 0.04;
        }
        target.lift = 0;
      }
      setText(bar.value, formatNumber(item.value));
    });
    for (const [key, bar] of this.bars) {
      if (!bar.seen) {
        this.group.remove(bar.mesh, bar.mirror);
        removeLabel(bar.value);
        if (bar.name) removeLabel(bar.name);
        bar.mesh.material.dispose();
        bar.mirror.material.dispose();
        this.bars.delete(key);
      }
    }

    this.syncRanges(a);
    this.syncPointers(a);
    const dense = this.n > 40;
    // Names stand in for the indices, which the captions still give.
    this.numbered = dense || this.labelled ? 0 : a.capacity;
    this.showIndices();
    for (const bar of this.bars.values()) {
      bar.value.element.classList.toggle('ap-hidden', dense || !bar.labelled);
      bar.name?.element.classList.toggle('ap-hidden', dense);
    }
  }

  private createBar(x: number, height: number, base: number): Bar {
    const mesh = new THREE.Mesh(
      this.box,
      new THREE.MeshStandardMaterial({ roughness: 0.32, metalness: 0.05, transparent: true }),
    );
    const mirror = new THREE.Mesh(
      this.box,
      new THREE.ShaderMaterial({
        vertexShader: MIRROR_VERTEX,
        fragmentShader: MIRROR_FRAGMENT,
        transparent: true,
        depthWrite: false,
        uniforms: { uColor: { value: new THREE.Color() }, uFloor: { value: 0 }, uOpacity: { value: 0.3 } },
      }),
    );
    const value = label('ap-value');
    this.group.add(mesh, mirror, value);
    const name = this.labelled ? label('ap-index ap-item-name') : null;
    if (name) this.group.add(name);
    return {
      mesh, mirror, value, name, x, height, base, lift: 0, glow: 0, opacity: 1, seen: true, labelled: true,
      target: { x, height, base, lift: 0, glow: 0, opacity: 1, color: new THREE.Color() },
    };
  }

  private syncRanges(a: ArrayState): void {
    const names = Object.keys(a.ranges);
    for (const [name, range] of this.ranges) {
      if (!(name in a.ranges)) {
        this.group.remove(range.mesh);
        removeLabel(range.name);
        range.mesh.material.dispose();
        this.ranges.delete(name);
      }
    }
    names.forEach((name, k) => {
      const { lo, hi } = a.ranges[name];
      let range = this.ranges.get(name);
      if (!range) {
        const mesh = new THREE.Mesh(this.box, new THREE.MeshBasicMaterial({ color: RANGE_COLORS[k % RANGE_COLORS.length] }));
        const text = label('ap-range', name);
        text.element.style.color = RANGE_COLORS[k % RANGE_COLORS.length];
        this.group.add(mesh, text);
        range = { mesh, name: text, lo, hi, row: 0, target: { lo, hi } };
        this.ranges.set(name, range);
      }
      range.target.lo = lo;
      range.target.hi = hi;
    });

    this.placeRanges();
  }

  /** Give each range's name the first line on which it does not run into a name already placed. */
  private placeRanges(): void {
    const unit = Math.max(1, this.unit);
    // The width of a name in the drawing's units: its share of a large drawing, or, on a small
    // one, what its letters take at their least size (.ap-range in player.css: capitals, spaced).
    const letter = Math.max(0.24, (Math.min(15, Math.max(LEAST, unit * 0.3)) * 0.74) / unit);
    const taken: { left: number; right: number }[][] = [];
    for (const [name, range] of [...this.ranges].sort((x, y) => x[1].target.lo - y[1].target.lo)) {
      const centre = (this.slotX(range.target.lo) + this.slotX(range.target.hi)) / 2;
      const half = (name.length * letter) / 2 + 0.15;
      const [left, right] = [centre - half, centre + half];
      let row = 0;
      while (taken[row]?.some((other) => left < other.right && right > other.left)) row++;
      (taken[row] ??= []).push({ left, right });
      range.row = row;
    }
  }

  private syncPointers(a: ArrayState): void {
    for (const [name, pointer] of this.pointers) {
      if (!(name in a.pointers)) {
        removeLabel(pointer.object);
        this.pointers.delete(name);
      }
    }
    // Pointers whose names would run into one another, at the same index or at neighbouring ones,
    // stack downwards: each takes the first line on which it is clear of the names already placed.
    const taken: { left: number; right: number }[][] = [];
    const letter = Math.max(0.108, (Math.max(9, this.unit * 0.36) * 0.3) / Math.max(1, this.unit));
    this.pointerRows = 0;
    for (const name of Object.keys(a.pointers).sort((x, y) => a.pointers[x] - a.pointers[y] || (x < y ? -1 : 1))) {
      const i = a.pointers[name];
      const centre = this.slotX(Math.min(i, this.n));
      const half = [...name].length * letter + 0.06;
      const [left, right] = [centre - half, centre + half];
      let row = 0;
      while (taken[row]?.some((other) => left < other.right && right > other.left)) row++;
      (taken[row] ??= []).push({ left, right });
      this.pointerRows = Math.max(this.pointerRows, row + 1);
      let pointer = this.pointers.get(name);
      if (!pointer) {
        const object = label('ap-pointer', name);
        this.group.add(object);
        pointer = { object, x: this.slotX(i), row, targetX: 0, targetRow: 0 };
        this.pointers.set(name, pointer);
      }
      pointer.targetX = this.slotX(Math.min(i, this.n));
      pointer.targetRow = row;
    }
  }

  /** Pixels for each unit of the drawing, which the smallest sizes of the text are weighed against. */
  private unit = 40;

  setDensity(unit: number): void {
    if (unit === this.unit) return;
    this.unit = unit;
    this.placeRanges();
    this.showIndices();
  }

  /** How many of the places under the bars have a number. */
  private numbered = 0;

  /** Write every index, or on a small drawing every second, fifth and so on, so that none run together. */
  private showIndices(): void {
    const step = indexStep(this.n, PITCH * this.unit, Math.min(16, Math.max(8, this.unit * 0.3)));
    this.indices.forEach((index, i) => index.element.classList.toggle('ap-hidden', i >= this.numbered || i % step !== 0));
  }

  /**
   * How far under the floor the names go. The text is never set smaller than a few pixels
   * (LEAST), so on a small drawing the lines of names need more than their usual share of it.
   */
  private lines(): { pointer: number; pitch: number; range: number } {
    const unit = Math.max(1, this.unit);
    const index = Math.min(16, Math.max(LEAST, unit * 0.3));
    const pointer = Math.min(20, Math.max(9, unit * 0.36));
    const range = Math.min(15, Math.max(LEAST, unit * 0.3));
    return {
      pointer: 0.5 + Math.max(0.5, (index * 0.5 + pointer * 0.95) / unit),
      pitch: Math.max(0.48, (pointer * 1.35) / unit),
      range: 0.5 + Math.max(0.5, (index * 0.5 + range * 0.6 + 1) / unit),
    };
  }

  update(dt: number, rate: number): void {
    const lambda = 9 * rate;
    const floorY = this.floorY;
    const lines = this.lines();
    const worldY = this.group.getWorldPosition(WORLD).y;
    // The stage may draw this view larger or smaller; the floor's height in the world scales with it.
    const worldScale = this.group.getWorldScale(WORLD_SCALE).y;
    for (const bar of this.bars.values()) {
      const target = bar.target;
      bar.x = damp(bar.x, target.x, lambda, dt);
      // What is still to go: nothing, once a jump to a step has put the bar in its place.
      const travel = target.x - bar.x;
      bar.height = damp(bar.height, target.height, lambda, dt);
      bar.base = damp(bar.base, target.base, lambda, dt);
      bar.lift = damp(bar.lift, target.lift, lambda * 1.4, dt);
      bar.glow = damp(bar.glow, target.glow, lambda, dt);
      bar.opacity = damp(bar.opacity, target.opacity, lambda, dt);
      dampColor(bar.mesh.material.color, target.color, lambda * 1.5, dt);

      // A bar in transit rises and swings towards or away from the viewer, so two bars
      // trading places pass around each other instead of through each other.
      const distance = Math.abs(travel);
      const hop = Math.min(1.4, distance * 0.3);
      const swing = THREE.MathUtils.clamp(travel * 0.35, -1.1, 1.1);
      const y = floorY + bar.base + bar.lift + hop;

      bar.mesh.scale.set(BAR, bar.height, BAR);
      bar.mesh.position.set(bar.x, y + bar.height / 2, swing);
      bar.mesh.material.emissive.copy(bar.mesh.material.color);
      bar.mesh.material.emissiveIntensity = bar.glow;
      bar.mesh.material.opacity = bar.opacity;

      bar.mirror.scale.copy(bar.mesh.scale);
      bar.mirror.position.set(bar.x, floorY - bar.base - bar.lift - hop - bar.height / 2, swing);
      const uniforms = bar.mirror.material.uniforms;
      uniforms.uColor.value.copy(bar.mesh.material.color);
      uniforms.uFloor.value = worldY + floorY * worldScale;
      uniforms.uOpacity.value = 0.32 * bar.opacity;

      bar.value.position.set(bar.x, y + bar.height + 0.42, swing);
      bar.value.element.style.opacity = String(Math.max(0.35, bar.opacity));
      if (bar.name) {
        bar.name.position.set(bar.x, floorY - 0.5 - this.drop / 2, BAR / 2);
        bar.name.element.style.opacity = String(Math.max(0.5, bar.opacity));
      }
    }

    for (const range of this.ranges.values()) {
      range.lo = damp(range.lo, range.target.lo, lambda, dt);
      range.hi = damp(range.hi, range.target.hi, lambda, dt);
      const left = this.slotX(range.lo) - PITCH / 2 + 0.08;
      const right = this.slotX(range.hi) + PITCH / 2 - 0.08;
      range.mesh.scale.set(Math.max(0.05, right - left), 0.08, 0.08);
      range.mesh.position.set((left + right) / 2, floorY - 0.14, BAR / 2);
      const under = this.pointerRows > 0 ? lines.pointer + (this.pointerRows + range.row) * lines.pitch : lines.range + range.row * lines.pitch;
      range.name.position.set((left + right) / 2, floorY - under - this.drop, BAR / 2);
    }

    for (const pointer of this.pointers.values()) {
      pointer.x = damp(pointer.x, pointer.targetX, lambda, dt);
      pointer.row = damp(pointer.row, pointer.targetRow, lambda, dt);
      pointer.object.position.set(pointer.x, floorY - lines.pointer - this.drop - pointer.row * lines.pitch, BAR / 2);
    }
  }

  dispose(): void {
    for (const bar of this.bars.values()) {
      removeLabel(bar.value);
      if (bar.name) removeLabel(bar.name);
      bar.mesh.material.dispose();
      bar.mirror.material.dispose();
    }
    for (const range of this.ranges.values()) {
      removeLabel(range.name);
      range.mesh.material.dispose();
    }
    for (const pointer of this.pointers.values()) removeLabel(pointer.object);
    for (const line of this.kept) line.material.dispose();
    for (const index of this.indices) removeLabel(index);
    removeLabel(this.title);
    this.floor.material.dispose();
    this.box.dispose();
  }
}
