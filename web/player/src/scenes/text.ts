// Strings drawn as rows of character tiles. A text that is aligned under another (a
// pattern under the text it is searched in) is drawn in the same picture, one row lower,
// and slides sideways as its alignment changes. A long text wraps onto several bands,
// and the texts under it wrap with it, so every character stays under the one it lines up with.

import * as THREE from 'three';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import type { State, Structure } from '../model';
import { damp, dampColor, type SceneView } from '../stage';
import { bandOf, wrapWidth, type TextState, type Wrap } from '../text';
import type { Theme } from '../theme';
import type { TraceEvent } from '../trace';
import { indexStep, label, removeLabel, setText } from './labels';

const PITCH = 1.12;
const TILE = { width: 1, height: 1.25, depth: 0.3 };
/** Room under a row of tiles for its indices, plus what each range bar and pointer adds. */
const INDICES = 0.62;
const RANGE = 0.3;
const POINTER = 0.62;
const GAP = 0.45;
/** Between one band of a wrapped text and the next. */
const BAND_GAP = 0.7;
const RANGE_COLORS = ['#56B4E9', '#E69F00', '#CC79A7', '#009E73'];
/** Marks whose colour is light enough to need dark letters. */
const LIGHT_MARKS = new Set(['frontier']);

interface Tile {
  mesh: THREE.Mesh<THREE.BoxGeometry, THREE.MeshStandardMaterial>;
  char: CSS2DObject;
  index: CSS2DObject;
  lift: number;
  glow: number;
  target: { lift: number; glow: number; color: THREE.Color; depth: number };
  depth: number;
}

interface RangeBar {
  /** One piece for each band the range crosses. */
  pieces: THREE.Mesh<THREE.BoxGeometry, THREE.MeshBasicMaterial>[];
  name: CSS2DObject;
  lo: number;
  hi: number;
  target: { lo: number; hi: number };
}

interface Row {
  id: string;
  /** The middle of the row's tiles in the first band; later bands repeat the rows lower down. */
  y: number;
  tiles: Tile[];
  ranges: Map<string, RangeBar>;
  pointers: Map<string, { object: CSS2DObject; x: number; band: number; targetX: number; level: number }>;
  title: CSS2DObject;
  /** Where the row's first tile is, in tile positions of the top row. Animated. */
  offset: number;
  targetOffset: number;
  /** How far below the tiles the pointers start. */
  pointersAt: number;
}

export class TextView implements SceneView {
  readonly group = new THREE.Group();
  private readonly box = new THREE.BoxGeometry(1, 1, 1);
  private readonly rows: Row[] = [];
  private readonly wrap: Wrap;
  private readonly margin: number;
  /** Height of one band: every row once. */
  private readonly band: number;
  private readonly height: number;
  private unit = 40;
  /** How far under the middle of a tile its number is, and which numbers are written: every one, or every so many. */
  private indexDrop = TILE.height / 2 + 0.32;
  private indexStep = 1;
  private theme!: Theme;
  private last: { state: State; focus: TraceEvent | null } | null = null;

  /**
   * `final` is the text at the end of the trace, and `guests` are the texts that are drawn
   * under it. Together they fix the layout.
   */
  constructor(final: TextState, guests: TextState[]) {
    const columns = Math.max(1, final.extent.length, ...guests.map((guest) => guest.extent.length));
    this.wrap = wrapWidth(columns);
    const texts = [final, ...guests];
    // Names sit left of the tiles, so a long one needs more room than the usual margin.
    this.margin = Math.max(1.7, 0.27 * Math.max(...texts.map((text) => text.id.length)) + 0.45);
    // Each row is as tall as the most it ever has to show underneath.
    const under = texts.map((text) => INDICES + text.extent.ranges * RANGE + text.extent.pointers * POINTER);
    this.band = texts.length * TILE.height + under.reduce((sum, u) => sum + u, 0) + (texts.length - 1) * GAP;
    this.height = this.wrap.bands * this.band + (this.wrap.bands - 1) * BAND_GAP;
    let top = this.height / 2;
    texts.forEach((text, k) => {
      const title = label('ap-title ap-end', text.id);
      const y = top - TILE.height / 2;
      title.position.set(this.columnX(0) - PITCH * 0.5 - 0.15, y, 0);
      this.group.add(title);
      this.rows.push({
        id: text.id, y, tiles: [], ranges: new Map(), pointers: new Map(), title, offset: 0, targetOffset: 0,
        pointersAt: INDICES + text.extent.ranges * RANGE,
      });
      top -= TILE.height + under[k] + GAP;
    });
  }

  /** Small print is lost first, so this view keeps more of its size than the pictures when room is short. */
  yields(): number {
    return 0.6;
  }

  /** The indices under the tiles are the smallest text, and they need about this much to be read. */
  readable(): number {
    return 28;
  }

  /** On a small drawing the numbers keep their least size: they move down off the letters, and only some are written. */
  setDensity(unit: number): void {
    if (Math.abs(unit - this.unit) <= this.unit * 0.01) return;
    this.unit = unit;
    const font = Math.min(16, Math.max(8, unit * 0.3));
    const letter = Math.min(40, Math.max(11, unit * 0.62));
    this.indexDrop = Math.max(TILE.height / 2 + 0.32, (letter * 0.42 + font * 0.5 + 1) / unit);
    const step = indexStep(Math.max(...this.rows.map((row) => row.tiles.length), this.wrap.width), PITCH * unit, font);
    if (step === this.indexStep) return;
    this.indexStep = step;
    for (const row of this.rows) row.tiles.forEach((tile, i) => tile.index.element.classList.toggle('ap-hidden', i % step !== 0));
  }

  size(): { width: number; height: number } {
    return { width: this.wrap.width * PITCH + 2 * this.margin, height: this.height + 0.6 };
  }

  /** The x of a column within a band. */
  private columnX(column: number): number {
    return (column - (this.wrap.width - 1) / 2) * PITCH;
  }

  /** Where position `slot` of the top text is drawn, for a row whose tiles are centred at `y` in the first band. */
  private at(slot: number, y: number): { x: number; y: number; band: number } {
    const { band, column } = bandOf(slot, this.wrap);
    return { x: this.columnX(column), y: y - band * (this.band + BAND_GAP), band };
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    if (this.last) this.sync(null, this.last.focus, this.last.state);
  }

  sync(_structure: Structure | null, focus: TraceEvent | null, state: State): void {
    this.last = { state, focus };
    const theme = this.theme;
    const several = state.order.filter((id) => state.structures[id].kind === 'text').length > 1;

    for (const row of this.rows) {
      const text = state.structures[row.id] as TextState | undefined;
      row.title.element.classList.toggle('ap-hidden', !text || !several);
      const chars = text?.chars ?? [];
      row.targetOffset = text?.under ? text.offset : 0;

      // The event being shown, as it touches this row: its own position, or the far end of a comparison.
      let touched = -1;
      let verdict: boolean | null = null;
      if (focus && text) {
        if (focus.id === row.id && (focus.op === 'text.get' || focus.op === 'text.compare' || focus.op === 'text.mark')) {
          touched = focus.i;
        }
        if (focus.op === 'text.compare') {
          const a = state.structures[focus.id] as TextState | undefined;
          const b = state.structures[focus.other] as TextState | undefined;
          if (focus.other === row.id && focus.id !== row.id) touched = focus.j;
          if (a && b && (focus.id === row.id || focus.other === row.id)) verdict = a.chars[focus.i] === b.chars[focus.j];
        }
      }
      const second = focus?.op === 'text.compare' && focus.id === row.id && focus.other === row.id ? (focus.j as number) : -1;

      while (row.tiles.length > chars.length) this.removeTile(row.tiles.pop()!);
      chars.forEach((char, i) => {
        let tile = row.tiles[i];
        if (!tile) {
          tile = this.createTile(i);
          row.tiles.push(tile);
        }
        setText(tile.char, char === ' ' ? '␣' : char);
        const target = tile.target;
        const mark = text!.marks[i];
        target.lift = 0;
        target.depth = TILE.depth;
        if (mark === 'rejected') {
          // Ruled out: a dark, thin tile with its letter struck through, plainly unlike an unmarked one.
          target.color.set(theme.states.rejected).lerp(new THREE.Color(theme.background), 0.45);
          target.glow = 0;
          target.depth = TILE.depth * 0.35;
        } else if (mark) {
          target.color.set(theme.states[mark] ?? theme.idleHigh);
          target.glow = 0.4;
        } else {
          target.color.set(theme.idleLow);
          target.glow = 0.05;
        }
        tile.char.element.dataset.state = mark ?? '';
        tile.char.element.dataset.light = mark && LIGHT_MARKS.has(mark) ? 'true' : '';
        if (i === touched || i === second) {
          if (focus!.op === 'text.compare') {
            target.color.set(verdict ? theme.states.done : theme.states.path);
            target.glow = 0.9;
            target.lift = 0.14;
            target.depth = TILE.depth;
            tile.char.element.dataset.light = '';
          } else if (focus!.op === 'text.get') {
            target.color.set(theme.focus.read);
            target.glow = 0.9;
            target.lift = 0.14;
            target.depth = TILE.depth;
            tile.char.element.dataset.light = '';
          } else {
            target.glow = mark === 'rejected' ? 0.3 : 1.0;
          }
        }
      });

      this.syncRanges(row, text?.ranges ?? {});
      this.syncPointers(row, text?.pointers ?? {});
    }
  }

  private createTile(i: number): Tile {
    const mesh = new THREE.Mesh(this.box, new THREE.MeshStandardMaterial({ roughness: 0.35, metalness: 0.05 }));
    mesh.scale.set(TILE.width, TILE.height, TILE.depth);
    const char = label('ap-char');
    const index = label('ap-index', String(i));
    index.element.classList.toggle('ap-hidden', i % this.indexStep !== 0);
    this.group.add(mesh, char, index);
    return {
      mesh, char, index, lift: 0, glow: 0, depth: TILE.depth,
      target: { lift: 0, glow: 0, color: new THREE.Color(), depth: TILE.depth },
    };
  }

  private removeTile(tile: Tile): void {
    this.group.remove(tile.mesh);
    tile.mesh.material.dispose();
    removeLabel(tile.char);
    removeLabel(tile.index);
  }

  private syncRanges(row: Row, ranges: Record<string, { lo: number; hi: number }>): void {
    for (const [name, range] of row.ranges) {
      if (!(name in ranges)) {
        for (const piece of range.pieces) {
          this.group.remove(piece);
          piece.material.dispose();
        }
        removeLabel(range.name);
        row.ranges.delete(name);
      }
    }
    Object.keys(ranges).forEach((name, k) => {
      const { lo, hi } = ranges[name];
      let range = row.ranges.get(name);
      if (!range) {
        const color = RANGE_COLORS[k % RANGE_COLORS.length];
        const pieces = Array.from({ length: this.wrap.bands }, () => new THREE.Mesh(this.box, new THREE.MeshBasicMaterial({ color })));
        const text = label('ap-range ap-start', name);
        text.element.style.color = color;
        this.group.add(...pieces, text);
        range = { pieces, name: text, lo, hi, target: { lo, hi } };
        row.ranges.set(name, range);
      }
      range.target.lo = lo;
      range.target.hi = hi;
    });
  }

  private syncPointers(row: Row, pointers: Record<string, number>): void {
    for (const [name, pointer] of row.pointers) {
      if (!(name in pointers)) {
        removeLabel(pointer.object);
        row.pointers.delete(name);
      }
    }
    // Pointers at the same position stack downwards instead of overlapping.
    const levels = new Map<number, number>();
    for (const name of Object.keys(pointers).sort()) {
      const i = pointers[name];
      const level = levels.get(i) ?? 0;
      levels.set(i, level + 1);
      let pointer = row.pointers.get(name);
      if (!pointer) {
        const object = label('ap-pointer', name);
        this.group.add(object);
        pointer = { object, x: Number.NaN, band: -1, targetX: 0, level };
        row.pointers.set(name, pointer);
      }
      pointer.targetX = i;
      pointer.level = level;
    }
  }

  update(dt: number, rate: number): void {
    const lambda = 9 * rate;
    for (const row of this.rows) {
      row.offset = damp(row.offset, row.targetOffset, lambda, dt);
      row.tiles.forEach((tile, i) => {
        const place = this.at(row.offset + i, row.y);
        tile.lift = damp(tile.lift, tile.target.lift, lambda * 1.4, dt);
        tile.glow = damp(tile.glow, tile.target.glow, lambda, dt);
        tile.depth = damp(tile.depth, tile.target.depth, lambda, dt);
        dampColor(tile.mesh.material.color, tile.target.color, lambda * 1.5, dt);
        tile.mesh.scale.z = tile.depth;
        tile.mesh.position.set(place.x, place.y + tile.lift, tile.lift + (tile.depth - TILE.depth) / 2);
        tile.mesh.material.emissive.copy(tile.mesh.material.color);
        tile.mesh.material.emissiveIntensity = tile.glow;
        tile.char.position.set(place.x, place.y + tile.lift, tile.lift + tile.depth - TILE.depth / 2 + 0.02);
        tile.index.position.set(place.x, place.y - this.indexDrop, 0);
      });
      let k = 0;
      for (const range of row.ranges.values()) {
        range.lo = damp(range.lo, range.target.lo, lambda, dt);
        range.hi = damp(range.hi, range.target.hi, lambda, dt);
        const from = this.at(row.offset + range.lo, row.y);
        const to = this.at(row.offset + range.hi, row.y);
        let end = { x: 0, y: 0 };
        range.pieces.forEach((piece, band) => {
          piece.visible = band >= from.band && band <= to.band;
          if (!piece.visible) return;
          // A range that crosses into the next band runs to the end of this one and on from the start of the next.
          const left = (band === from.band ? from.x : this.columnX(0)) - PITCH / 2 + 0.08;
          const right = (band === to.band ? to.x : this.columnX(this.wrap.width - 1)) + PITCH / 2 - 0.08;
          const y = row.y - band * (this.band + BAND_GAP) - TILE.height / 2 - INDICES - 0.08 - k * RANGE;
          piece.scale.set(Math.max(0.05, right - left), 0.07, 0.07);
          piece.position.set((left + right) / 2, y, 0);
          end = { x: right, y };
        });
        range.name.position.set(end.x + 0.12, end.y, 0);
        k++;
      }
      for (const pointer of row.pointers.values()) {
        // Pointers glide along their band; one that moves to another band jumps there.
        const place = this.at(row.offset + pointer.targetX, row.y);
        pointer.x = Number.isNaN(pointer.x) || pointer.band !== place.band ? place.x : damp(pointer.x, place.x, lambda, dt);
        pointer.band = place.band;
        pointer.object.position.set(pointer.x, place.y - TILE.height / 2 - row.pointersAt - 0.3 - pointer.level * POINTER, 0);
      }
    }
  }

  dispose(): void {
    for (const row of this.rows) {
      for (const tile of row.tiles) this.removeTile(tile);
      for (const range of row.ranges.values()) {
        removeLabel(range.name);
        for (const piece of range.pieces) piece.material.dispose();
      }
      for (const pointer of row.pointers.values()) removeLabel(pointer.object);
      removeLabel(row.title);
    }
    this.box.dispose();
  }
}
