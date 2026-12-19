// A grid drawn as tiles: a map with raised walls, or a table of numbers with headers.

import * as THREE from 'three';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import type { GridState, Structure } from '../model';
import { damp, dampColor, type SceneView } from '../stage';
import type { Theme } from '../theme';
import type { TraceEvent } from '../trace';
import { tableDecimals, tileNumber } from '../table';
import { label, removeLabel, setText } from './labels';

const TILE = 0.92;
const FLOOR_DEPTH = 0.14;
const WALL_DEPTH = 0.75;
const HEADER = 0.9;
/** Room above the table for its name, when it shares the stage with other structures. */
const TITLE = 0.9;
/** Column headings longer than this are slanted rather than shrunk. */
const SLANT_AFTER = 5;
/** Pixels per world unit at which the numbers in the tiles are comfortable to read. */
const READABLE = 32;

interface Cell {
  mesh: THREE.Mesh<THREE.BoxGeometry, THREE.MeshStandardMaterial>;
  value: CSS2DObject | null;
  wall: boolean;
  depth: number;
  glow: number;
  pop: number;
  target: { depth: number; glow: number; color: THREE.Color };
}

export class GridView implements SceneView {
  readonly group = new THREE.Group();
  private readonly box = new THREE.BoxGeometry(1, 1, 1);
  private readonly cells: Cell[] = [];
  private readonly headers: CSS2DObject[] = [];
  /** Row headings by row, so that rows a table has not grown yet can be hidden. */
  private readonly rowHeaders: CSS2DObject[] = [];
  private readonly rows: number;
  private readonly cols: number;
  private readonly labelled: boolean;
  /** Whether the grid holds text or numbers at some time, rather than only walls and colours. */
  private readonly texty: boolean;
  /** Room to the left of the cells for the row headings, as wide as the longest of them needs. */
  private readonly left: number;
  /** Room to the right of the table for slanted column headings. */
  private readonly right: number;
  private readonly top: number;
  /** Decimals for the reals in each tile, one number for a whole column or row. */
  private decimals: (number | null)[];
  private theme!: Theme;
  private last: { g: GridState; focus: TraceEvent | null } | null = null;

  /**
   * `final` is the grid at the end of the trace; its shape fixes the layout, so a table that grows
   * row by row has room for every row from the start. `titled` says the grid
   * shares the stage with other structures, so its name is shown above it.
   */
  constructor(final: GridState, options: { titled?: boolean; sample?: (number | string | null)[] } = {}) {
    this.rows = final.rows;
    this.cols = final.cols;
    this.decimals = tableDecimals(options.sample ?? final.values, final.rows, final.cols);
    this.labelled = !!(final.rowLabels || final.colLabels);
    this.texty = this.labelled || final.values.some((value) => value !== null);
    const longest = Math.max(0, ...(final.rowLabels ?? []).map((text) => text.length));
    this.left = this.labelled ? Math.max(HEADER, 0.27 * longest + 0.3) : 0;
    // Column headings longer than a few characters are slanted, so they keep their size and need
    // room above the table (and to its right, where the last ones lean) instead.
    const widest = Math.max(1, ...(final.colLabels ?? []).map((text) => text.length));
    const slanted = widest > SLANT_AFTER;
    const rise = slanted ? 0.16 * widest : 0;
    this.right = slanted ? Math.max(0, 0.19 * widest - 0.5) : 0;
    this.top = (options.titled ? TITLE : 0) + rise;
    if (options.titled) {
      const title = label('ap-title', final.id);
      title.position.set(this.x((this.cols - 1) / 2), this.y(final.colLabels ? -1 : 0) + 0.85 + rise, 0);
      this.group.add(title);
      this.headers.push(title);
    }
    for (let r = 0; r < this.rows; r++) {
      for (let c = 0; c < this.cols; c++) {
        const wall = final.walls[r * this.cols + c];
        const mesh = new THREE.Mesh(this.box, new THREE.MeshStandardMaterial({ roughness: 0.5, metalness: 0.05 }));
        const depth = wall ? WALL_DEPTH : FLOOR_DEPTH;
        this.group.add(mesh);
        this.cells.push({ mesh, value: null, wall, depth, glow: 0, pop: 0, target: { depth, glow: 0, color: new THREE.Color() } });
      }
    }
    final.rowLabels?.forEach((text, r) => this.rowHeaders.push(this.header(text, -1, r)));
    // Short column headings are all set at the size the longest of them needs to stay over its own column.
    final.colLabels?.forEach((text, c) => {
      const element = this.header(text, c, -1).element;
      if (!slanted) {
        element.style.setProperty('--fit', String(Math.min(1, 3.2 / widest)));
        return;
      }
      const span = document.createElement('span');
      span.textContent = text;
      element.textContent = '';
      element.classList.add('ap-slanted');
      element.append(span);
    });
  }

  private header(text: string, c: number, r: number): CSS2DObject {
    // A row heading ends just before its first cell, however long it is; a column heading sits over its column.
    const object = label(c < 0 ? 'ap-header ap-end' : 'ap-header', text);
    object.position.set(c < 0 ? this.x(0) - 0.64 : this.x(c), this.y(r) + (r < 0 ? 0.05 : 0), 0);
    this.group.add(object);
    this.headers.push(object);
    return object;
  }

  private get margin(): number {
    return this.labelled ? HEADER : 0;
  }

  /** Small print is lost first, so this view keeps more of its size than the pictures when room is short. */
  yields(): number {
    return this.texty ? 0.6 : 1;
  }

  /** A table of numbers or names asks for room to read them; a map of walls reads at any size. */
  readable(): number {
    return this.texty ? READABLE : 16;
  }

  size(): { width: number; height: number } {
    return { width: this.cols + this.left + this.right + 0.6, height: this.rows + this.margin + this.top + 1.5 };
  }

  private x(c: number): number {
    return c - (this.cols - 1) / 2 + (this.left - this.right) / 2;
  }

  private y(r: number): number {
    return (this.rows - 1) / 2 - r - (this.margin + this.top) / 2;
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    if (this.last) this.sync(this.last.g, this.last.focus);
  }

  sync(structure: Structure, focus: TraceEvent | null): void {
    const g = structure as GridState;
    const fresh = this.last?.focus !== focus;
    this.last = { g, focus };
    const mine = focus && focus.id === g.id ? focus : null;
    const focused = mine && typeof mine.r === 'number' ? mine.r * this.cols + mine.c : -1;
    const added = mine?.op === 'grid.add_row' && fresh ? g.rows - 1 : -1;
    const theme = this.theme;
    this.rowHeaders.forEach((header, r) => (header.visible = r < g.rows));

    this.cells.forEach((cell, k) => {
      const target = cell.target;
      const present = k < g.rows * this.cols;
      cell.mesh.visible = present;
      if (cell.value) cell.value.visible = present;
      if (!present) return;
      if (Math.floor(k / this.cols) === added) cell.pop = 1;
      const mark = g.marks[k];
      if (cell.wall) {
        target.color.set(theme.wall);
        target.depth = WALL_DEPTH;
        target.glow = 0.05;
      } else if (mark) {
        target.color.set(theme.states[mark] ?? theme.idleHigh);
        target.depth = mark === 'path' ? 0.42 : mark === 'active' ? 0.34 : 0.22;
        target.glow = mark === 'rejected' ? 0.05 : mark === 'path' ? 0.7 : 0.4;
      } else {
        target.color.set(theme.cell);
        target.depth = FLOOR_DEPTH;
        target.glow = 0.03;
      }
      if (k === focused && mine) {
        if (mine.op === 'grid.inspect' || mine.op === 'grid.get') {
          target.color.set(theme.focus.read);
          target.glow = 0.9;
          target.depth = Math.max(target.depth, 0.3);
        } else if (mine.op === 'grid.set') {
          target.color.lerp(new THREE.Color(theme.focus.write), mark ? 0.35 : 0.8);
          target.glow = 0.9;
          if (fresh) cell.pop = 1;
        } else if (mine.op === 'grid.mark' && fresh) {
          cell.pop = 1;
        }
      }

      const value = g.values[k];
      if (value !== null && !cell.value) {
        cell.value = label('ap-cell');
        this.group.add(cell.value);
      }
      if (cell.value) {
        const text = value === null ? '' : typeof value === 'string' ? value : tileNumber(value, this.decimals[k] ?? null);
        setText(cell.value, text);
        // A number of four or more characters is set smaller so that it stays inside its tile.
        cell.value.element.style.setProperty('--fit', String(Math.min(1, 3.1 / text.length)));
        cell.value.element.dataset.state = mark ?? '';
      }
    });
  }

  update(dt: number, rate: number): void {
    const lambda = 10 * rate;
    this.cells.forEach((cell, k) => {
      const r = Math.floor(k / this.cols);
      const c = k % this.cols;
      cell.depth = damp(cell.depth, cell.target.depth, lambda, dt);
      cell.glow = damp(cell.glow, cell.target.glow, lambda, dt);
      cell.pop = damp(cell.pop, 0, 6 * Math.min(rate, 4), dt);
      dampColor(cell.mesh.material.color, cell.target.color, lambda, dt);
      const depth = cell.depth + cell.pop * 0.3;
      const side = TILE + cell.pop * 0.06;
      cell.mesh.scale.set(side, side, depth);
      cell.mesh.position.set(this.x(c), this.y(r), depth / 2);
      cell.mesh.material.emissive.copy(cell.mesh.material.color);
      cell.mesh.material.emissiveIntensity = cell.glow;
      cell.value?.position.set(this.x(c), this.y(r), depth + 0.02);
    });
  }

  dispose(): void {
    for (const cell of this.cells) {
      if (cell.value) removeLabel(cell.value);
      cell.mesh.material.dispose();
    }
    for (const header of this.headers) removeLabel(header);
    this.box.dispose();
  }
}
