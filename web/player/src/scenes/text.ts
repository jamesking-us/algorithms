// Strings drawn as rows of character tiles. A text that is aligned under another (a
// pattern under the text it is searched in) is drawn in the same picture, one row lower,
// and slides sideways as its alignment changes.

import * as THREE from 'three';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import type { State, Structure } from '../model';
import { damp, dampColor, type SceneView } from '../stage';
import type { TextState } from '../text';
import type { Theme } from '../theme';
import type { TraceEvent } from '../trace';
import { label, removeLabel, setText } from './labels';

const PITCH = 1.12;
const TILE = { width: 1, height: 1.25, depth: 0.3 };
/** Room under a row of tiles for its indices, plus what each range bar and pointer adds. */
const INDICES = 0.62;
const RANGE = 0.3;
const POINTER = 0.62;
const GAP = 0.45;
const RANGE_COLORS = ['#56B4E9', '#E69F00', '#CC79A7', '#009E73'];

interface Tile {
  mesh: THREE.Mesh<THREE.BoxGeometry, THREE.MeshStandardMaterial>;
  char: CSS2DObject;
  index: CSS2DObject;
  x: number;
  lift: number;
  glow: number;
  target: { x: number; lift: number; glow: number; color: THREE.Color };
}

interface RangeBar {
  mesh: THREE.Mesh<THREE.BoxGeometry, THREE.MeshBasicMaterial>;
  name: CSS2DObject;
  lo: number;
  hi: number;
  target: { lo: number; hi: number };
}

interface Row {
  id: string;
  y: number;
  tiles: Tile[];
  ranges: Map<string, RangeBar>;
  pointers: Map<string, { object: CSS2DObject; x: number; targetX: number; level: number }>;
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
  private readonly columns: number;
  private readonly margin: number;
  private readonly height: number;
  private theme!: Theme;
  private last: { state: State; focus: TraceEvent | null } | null = null;

  /**
   * `final` is the text at the end of the trace, and `guests` are the texts that are drawn
   * under it. Together they fix the layout.
   */
  constructor(final: TextState, guests: TextState[]) {
    this.columns = Math.max(1, final.extent.length, ...guests.map((guest) => guest.extent.length));
    const texts = [final, ...guests];
    // Names sit left of the tiles, so a long one needs more room than the usual margin.
    this.margin = Math.max(1.7, 0.27 * Math.max(...texts.map((text) => text.id.length)) + 0.45);
    // Each row is as tall as the most it ever has to show underneath.
    const under = texts.map((text) => INDICES + text.extent.ranges * RANGE + text.extent.pointers * POINTER);
    this.height = texts.length * TILE.height + under.reduce((sum, u) => sum + u, 0) + (texts.length - 1) * GAP;
    let top = this.height / 2;
    texts.forEach((text, k) => {
      const title = label('ap-title ap-end', text.id);
      const y = top - TILE.height / 2;
      title.position.set(this.slotX(0) - PITCH * 0.5 - 0.15, y, 0);
      this.group.add(title);
      this.rows.push({
        id: text.id, y, tiles: [], ranges: new Map(), pointers: new Map(), title, offset: 0, targetOffset: 0,
        pointersAt: INDICES + text.extent.ranges * RANGE,
      });
      top -= TILE.height + under[k] + GAP;
    });
  }

  size(): { width: number; height: number } {
    return { width: this.columns * PITCH + 2 * this.margin, height: this.height + 0.6 };
  }

  private slotX(i: number): number {
    return (i - (this.columns - 1) / 2) * PITCH;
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
        if (mark) {
          target.color.set(theme.states[mark] ?? theme.idleHigh);
          target.glow = mark === 'rejected' ? 0.05 : 0.4;
        } else {
          target.color.set(theme.idleLow);
          target.glow = 0.05;
        }
        tile.char.element.dataset.state = mark ?? '';
        if (i === touched || i === second) {
          if (focus!.op === 'text.compare') {
            target.color.set(verdict ? theme.states.done : theme.states.path);
            target.glow = 0.9;
            target.lift = 0.14;
          } else if (focus!.op === 'text.get') {
            target.color.set(theme.focus.read);
            target.glow = 0.9;
            target.lift = 0.14;
          } else {
            target.glow = 1.0;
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
    this.group.add(mesh, char, index);
    return { mesh, char, index, x: Number.NaN, lift: 0, glow: 0, target: { x: 0, lift: 0, glow: 0, color: new THREE.Color() } };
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
        this.group.remove(range.mesh);
        removeLabel(range.name);
        range.mesh.material.dispose();
        row.ranges.delete(name);
      }
    }
    Object.keys(ranges).forEach((name, k) => {
      const { lo, hi } = ranges[name];
      let range = row.ranges.get(name);
      if (!range) {
        const color = RANGE_COLORS[k % RANGE_COLORS.length];
        const mesh = new THREE.Mesh(this.box, new THREE.MeshBasicMaterial({ color }));
        const text = label('ap-range ap-start', name);
        text.element.style.color = color;
        this.group.add(mesh, text);
        range = { mesh, name: text, lo, hi, target: { lo, hi } };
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
        pointer = { object, x: Number.NaN, targetX: 0, level };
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
      const bottom = row.y - TILE.height / 2;
      row.tiles.forEach((tile, i) => {
        const x = this.slotX(row.offset + i);
        tile.x = x;
        tile.lift = damp(tile.lift, tile.target.lift, lambda * 1.4, dt);
        tile.glow = damp(tile.glow, tile.target.glow, lambda, dt);
        dampColor(tile.mesh.material.color, tile.target.color, lambda * 1.5, dt);
        tile.mesh.position.set(x, row.y + tile.lift, tile.lift);
        tile.mesh.material.emissive.copy(tile.mesh.material.color);
        tile.mesh.material.emissiveIntensity = tile.glow;
        tile.char.position.set(x, row.y + tile.lift, TILE.depth / 2 + tile.lift + 0.02);
        tile.index.position.set(x, bottom - 0.32, 0);
      });
      let k = 0;
      for (const range of row.ranges.values()) {
        range.lo = damp(range.lo, range.target.lo, lambda, dt);
        range.hi = damp(range.hi, range.target.hi, lambda, dt);
        const left = this.slotX(row.offset + range.lo) - PITCH / 2 + 0.08;
        const right = this.slotX(row.offset + range.hi) + PITCH / 2 - 0.08;
        const y = bottom - INDICES - 0.08 - k * RANGE;
        range.mesh.scale.set(Math.max(0.05, right - left), 0.07, 0.07);
        range.mesh.position.set((left + right) / 2, y, 0);
        range.name.position.set(right + 0.12, y, 0);
        k++;
      }
      for (const pointer of row.pointers.values()) {
        const x = this.slotX(row.offset + pointer.targetX);
        pointer.x = Number.isNaN(pointer.x) ? x : damp(pointer.x, x, lambda, dt);
        pointer.object.position.set(pointer.x, bottom - row.pointersAt - 0.3 - pointer.level * POINTER, 0);
      }
    }
  }

  dispose(): void {
    for (const row of this.rows) {
      for (const tile of row.tiles) this.removeTile(tile);
      for (const range of row.ranges.values()) {
        removeLabel(range.name);
        range.mesh.material.dispose();
      }
      for (const pointer of row.pointers.values()) removeLabel(pointer.object);
      removeLabel(row.title);
    }
    this.box.dispose();
  }
}
