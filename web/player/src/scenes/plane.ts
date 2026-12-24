// Points in a plane. With a relief field the plane is a tilted landscape and the points sit
// on its surface; otherwise it is a flat chart seen from the front.

import * as THREE from 'three';
import { Line2 } from 'three/addons/lines/Line2.js';
import { LineGeometry } from 'three/addons/lines/LineGeometry.js';
import { LineMaterial } from 'three/addons/lines/LineMaterial.js';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import type { PlaneState, State, Structure } from '../model';
import { collapsed, fieldAt, formatNumber, placeTags, rampKind, rampPosition, tagCentre, type PlanePoint, type RampKind, type Tag } from '../plane';
import { damp, dampColor, ELEVATION, type SceneView } from '../stage';
import type { Theme } from '../theme';
import type { TraceEvent } from '../trace';
import { label, LEAST, removeLabel, setText } from './labels';

const TILT = THREE.MathUtils.degToRad(50);
const RELIEF_HEIGHT = 3;
const RADIUS = 0.17;
const LINE = 0.07;

interface Dot {
  mesh: THREE.Mesh<THREE.BufferGeometry, THREE.MeshStandardMaterial>;
  text: CSS2DObject | null;
  /** The side of the point its name is on: see placeTags. */
  side: number;
  /** Position in the plane's own coordinates, so a moving point follows the ground. */
  x: number;
  y: number;
  targetX: number;
  targetY: number;
  scale: number;
  targetScale: number;
  pop: number;
  glow: number;
  targetGlow: number;
  color: THREE.Color;
  leaving: boolean;
  /** The width of the shaded box the point is the middle of, in world units, or 0. */
  housed: number;
}

interface Trail {
  line: Line2;
  revision: number;
  color: THREE.Color;
  /** The shaded inside of a filled path. */
  area: THREE.Mesh<THREE.ShapeGeometry, THREE.MeshBasicMaterial> | null;
  /** A path whose points all coincide is drawn as a dot, as a line of no length would not show. */
  dot: THREE.Mesh<THREE.CircleGeometry, THREE.MeshBasicMaterial>;
}


/** How strongly the inside of a filled path is shaded. */
const FILL_OPACITY = 0.16;

/** Keep the part of a segment that lies inside a box (Liang-Barsky), or null if none does. */
export function clipSegment(
  a: [number, number], b: [number, number], box: { xMin: number; xMax: number; yMin: number; yMax: number },
): [[number, number], [number, number]] | null {
  const dx = b[0] - a[0];
  const dy = b[1] - a[1];
  let t0 = 0;
  let t1 = 1;
  const edges: [number, number][] = [
    [-dx, a[0] - box.xMin], [dx, box.xMax - a[0]], [-dy, a[1] - box.yMin], [dy, box.yMax - a[1]],
  ];
  for (const [p, q] of edges) {
    if (p === 0) {
      if (q < 0) return null;
    } else {
      const t = q / p;
      if (p < 0) t0 = Math.max(t0, t);
      else t1 = Math.min(t1, t);
    }
  }
  if (t0 > t1) return null;
  return [[a[0] + t0 * dx, a[1] + t0 * dy], [a[0] + t1 * dx, a[1] + t1 * dy]];
}

export class PlaneView implements SceneView {
  readonly group = new THREE.Group();
  /** Everything drawn in the plane's own frame: x right, y away from the viewer, z up. */
  private readonly board = new THREE.Group();
  private readonly relief: boolean;
  private readonly width: number;
  private readonly depth: number;
  private readonly sphere = new THREE.SphereGeometry(RADIUS, 24, 16);
  private readonly diamond = new THREE.OctahedronGeometry(RADIUS * 1.7);
  /** The dot drawn for a path of no length: a little wider than a line, so it reads as a mark. */
  private readonly disc = new THREE.CircleGeometry(LINE * 1.6, 20);
  private readonly dots = new Map<number, Dot>();
  private readonly trails = new Map<string, Trail>();
  private readonly ticks: CSS2DObject[] = [];
  private readonly floor: THREE.Mesh<THREE.PlaneGeometry, THREE.MeshStandardMaterial>;
  private readonly frame: THREE.LineLoop<THREE.BufferGeometry, THREE.LineBasicMaterial>;
  private surface: THREE.Mesh<THREE.BufferGeometry, THREE.MeshStandardMaterial> | null = null;
  private wire: THREE.LineSegments<THREE.BufferGeometry, THREE.LineBasicMaterial> | null = null;
  private fieldRevision = -1;
  private readonly link: Line2;
  private linkStrength = 0;
  private theme!: Theme;
  private last: { s: PlaneState; focus: TraceEvent | null } | null = null;

  /** The plane's name, shown above it while the stage has other structures, as a table's is. */
  private readonly title: CSS2DObject;

  /** `final` is the plane at the end of the trace: its bounds and kind of field fix the frame. */
  constructor(final: PlaneState) {
    this.relief = !!final.field?.relief;
    const xRange = final.xMax - final.xMin;
    const yRange = final.yMax - final.yMin;
    // Equal ranges are taken to mean comparable axes, so distances must look right.
    const square = Math.abs(xRange - yRange) < 1e-9 * Math.max(1, Math.abs(xRange));
    this.width = this.relief ? 9.5 : square ? 8.5 : 12;
    this.depth = this.relief ? 9.5 : square ? 8.5 : 7.5;

    this.group.add(this.board);
    if (this.relief) {
      this.board.rotation.x = -TILT;
      this.board.position.y = -(RELIEF_HEIGHT * Math.sin(TILT)) / 2;
    } else if (final.field) {
      // A flat field is a picture: it leans back by the camera's elevation, so that it faces the
      // camera square and its rows and columns are not drawn as a trapezoid.
      this.board.rotation.x = -ELEVATION;
    }
    // The name sits in the margin over the frame, which the axes leave free.
    this.title = label('ap-title ap-hidden', final.id);
    this.title.position.set(0, this.size().height / 2 - 0.4, 0);
    this.group.add(this.title);

    this.floor = new THREE.Mesh(
      new THREE.PlaneGeometry(this.width, this.depth),
      new THREE.MeshStandardMaterial({ roughness: 0.9, metalness: 0, transparent: true, opacity: 0.55 }),
    );
    this.floor.position.z = -0.02;
    this.floor.visible = !this.relief;
    this.board.add(this.floor);

    const w = this.width / 2;
    const d = this.depth / 2;
    this.frame = new THREE.LineLoop(
      new THREE.BufferGeometry().setFromPoints([
        new THREE.Vector3(-w, -d, 0), new THREE.Vector3(w, -d, 0), new THREE.Vector3(w, d, 0), new THREE.Vector3(-w, d, 0),
      ]),
      new THREE.LineBasicMaterial({ transparent: true, opacity: 0.6 }),
    );
    this.board.add(this.frame);

    this.link = new Line2(new LineGeometry(), new LineMaterial({ worldUnits: true, linewidth: LINE, transparent: true, depthTest: false }));
    this.link.geometry.setPositions([0, 0, 0, 0, 0, 0]);
    this.link.renderOrder = 5;
    this.link.visible = false;
    this.board.add(this.link);

    if (!this.relief) {
      const tick = (text: string, x: number, y: number, className: string) => {
        const object = label(className, text);
        object.position.set(x, y, 0);
        this.board.add(object);
        this.ticks.push(object);
      };
      // The numbers at a corner keep to their own sides of it: those of the horizontal axis start
      // or end at the frame's corners, and those of the vertical axis end short of the frame. On a
      // small plane, where the text is at its smallest size, centred numbers would meet at the corner.
      tick(formatNumber(final.xMin), -w, -d - 0.35, 'ap-tick ap-start');
      tick(formatNumber(final.xMax), w, -d - 0.35, 'ap-tick ap-end');
      tick(formatNumber(final.yMin), -w - 0.15, -d, 'ap-tick ap-end');
      tick(formatNumber(final.yMax), -w - 0.15, d, 'ap-tick ap-end');
      if (final.xLabel) tick(final.xLabel, 0, -d - 0.4, 'ap-axis');
      if (final.yLabel) {
        // A name of more than a few letters is written up the side: across, it would lie over the frame.
        if ([...final.yLabel].length <= 3) tick(final.yLabel, -w - 0.5, 0, 'ap-axis');
        else {
          tick('', -w - 0.62, 0, 'ap-axis ap-upright');
          const words = document.createElement('span');
          words.textContent = final.yLabel;
          this.ticks[this.ticks.length - 1].element.append(words);
        }
      }
    }
  }

  /** Pixels for each unit of the plane, which the size of a name on it follows from. */
  private unit = 40;

  setDensity(unit: number): void {
    this.unit = unit;
  }

  /**
   * Put each point's name beside it: above, unless that would lie on another name or point, in
   * which case below it or to one side. A crowd of names is left as it is: there is no room to find.
   */
  private placeNames(): void {
    // The size of the text follows the rule for .ap-point in player.css.
    const font = Math.min(15, Math.max(LEAST, this.unit * 0.3));
    const named = [...this.dots.values()].filter((dot) => {
      if (!dot.text || dot.leaving || !dot.text.element.textContent) return false;
      // The name of a box goes in the box, in place of the point, where it fits.
      const inside = dot.housed * this.unit > [...dot.text.element.textContent].length * font * 0.56;
      dot.mesh.visible = !inside;
      dot.text.element.classList.toggle('ap-inside', inside);
      if (inside) dot.text.position.copy(dot.mesh.position);
      return !inside;
    });
    const tags: Tag[] = named.map((dot) => ({
      x: dot.mesh.position.x,
      y: dot.mesh.position.y,
      half: (([...dot.text!.element.textContent!].length * font * 0.58) / 2 + 2) / this.unit,
      tall: (font * 0.62) / this.unit,
      radius: RADIUS,
      lift: Math.max(dot.mesh.geometry === this.diamond ? RADIUS * 3.4 : RADIUS * 2.7, RADIUS + (font * 0.62 + 3) / this.unit),
      side: dot.side,
    }));
    const sides = named.length <= 60 ? placeTags(tags) : tags.map(() => 0);
    named.forEach((dot, k) => {
      dot.side = sides[k];
      const at = tagCentre(tags[k], sides[k]);
      dot.text!.position.set(at.x, at.y, dot.mesh.position.z);
    });
  }

  size(): { width: number; height: number } {
    if (this.relief) {
      return {
        width: this.width + 2.4,
        height: this.depth * Math.cos(TILT) + RELIEF_HEIGHT * Math.sin(TILT) + 1.6,
      };
    }
    return { width: this.width + 2, height: this.depth + 1.8 };
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    this.floor.material.color.set(theme.cell);
    this.frame.material.color.set(theme.edge);
    this.fieldRevision = -1; // the field is coloured from the theme
    if (this.last) this.sync(this.last.s, this.last.focus);
  }

  // -- coordinates --------------------------------------------------------------------

  private px(s: PlaneState, x: number): number {
    return ((x - s.xMin) / (s.xMax - s.xMin || 1) - 0.5) * this.width;
  }

  private py(s: PlaneState, y: number): number {
    return ((y - s.yMin) / (s.yMax - s.yMin || 1) - 0.5) * this.depth;
  }

  /** Height of the ground at a position, in world units. */
  private ground(s: PlaneState, x: number, y: number): number {
    const f = s.field;
    if (!this.relief || !f || f.max === f.min) return 0;
    // On a fixed scale a value can lie beyond its ends; the ground stays between floor and top.
    return Math.max(0, Math.min(1, (fieldAt(s, x, y) - f.min) / (f.max - f.min))) * RELIEF_HEIGHT;
  }

  private place(s: PlaneState, x: number, y: number, lift: number, out: THREE.Vector3): THREE.Vector3 {
    return out.set(this.px(s, x), this.py(s, y), this.ground(s, x, y) + lift);
  }

  // -- the field ----------------------------------------------------------------------

  private rampColor(t: number, out: THREE.Color, kind: RampKind = 'sequential'): THREE.Color {
    const ramp = kind === 'picture' ? this.theme.picture : kind === 'diverging' ? this.theme.diverging : this.theme.ramp;
    const scaled = Math.max(0, Math.min(1, t)) * (ramp.length - 1);
    const k = Math.min(ramp.length - 2, Math.floor(scaled));
    return out.set(ramp[k]).lerp(new THREE.Color(ramp[k + 1]), scaled - k);
  }

  private buildField(s: PlaneState): void {
    const f = s.field;
    this.fieldRevision = f ? f.revision : 0;
    if (this.surface) {
      this.surface.geometry.dispose();
      this.surface.material.dispose();
      this.surface.removeFromParent();
      this.surface = null;
    }
    if (this.wire) {
      this.wire.geometry.dispose();
      this.wire.material.dispose();
      this.wire.removeFromParent();
      this.wire = null;
    }
    if (!f) return;

    const count = f.cols * f.rows;
    const positions = new Float32Array(count * 3);
    const colors = new Float32Array(count * 3);
    const color = new THREE.Color();
    const span = f.max - f.min || 1;
    const kind = rampKind(s);
    for (let r = 0; r < f.rows; r++) {
      for (let c = 0; c < f.cols; c++) {
        const k = r * f.cols + c;
        const t = (f.values[k] - f.min) / span;
        positions[k * 3] = (c / (f.cols - 1) - 0.5) * this.width;
        positions[k * 3 + 1] = (r / (f.rows - 1) - 0.5) * this.depth;
        positions[k * 3 + 2] = this.relief ? Math.max(0, Math.min(1, t)) * RELIEF_HEIGHT : 0;
        this.rampColor(kind === 'sequential' ? t : rampPosition(kind, f, f.values[k]), color, kind);
        colors[k * 3] = color.r;
        colors[k * 3 + 1] = color.g;
        colors[k * 3 + 2] = color.b;
      }
    }
    const triangles: number[] = [];
    const lines: number[] = [];
    for (let r = 0; r < f.rows; r++) {
      for (let c = 0; c < f.cols; c++) {
        const k = r * f.cols + c;
        if (c + 1 < f.cols) lines.push(k, k + 1);
        if (r + 1 < f.rows) lines.push(k, k + f.cols);
        if (c + 1 < f.cols && r + 1 < f.rows) triangles.push(k, k + 1, k + f.cols, k + 1, k + f.cols + 1, k + f.cols);
      }
    }
    const geometry = new THREE.BufferGeometry();
    geometry.setAttribute('position', new THREE.BufferAttribute(positions, 3));
    geometry.setAttribute('color', new THREE.BufferAttribute(colors, 3));
    geometry.setIndex(triangles);
    geometry.computeVertexNormals();
    this.surface = new THREE.Mesh(
      geometry,
      new THREE.MeshStandardMaterial({ vertexColors: true, roughness: 0.75, metalness: 0.05, side: THREE.DoubleSide }),
    );
    this.board.add(this.surface);

    if (this.relief) {
      const wire = new THREE.BufferGeometry();
      wire.setAttribute('position', new THREE.BufferAttribute(positions, 3));
      wire.setIndex(lines);
      this.wire = new THREE.LineSegments(
        wire,
        new THREE.LineBasicMaterial({
          color: this.theme.name === 'stage' ? '#bfe6ff' : '#1d2b4f', transparent: true,
          opacity: this.theme.name === 'stage' ? 0.16 : 0.14, depthWrite: false,
        }),
      );
      this.wire.position.z = 0.012;
      this.board.add(this.wire);
    }
    this.floor.visible = false;
  }

  // -- points and paths ---------------------------------------------------------------

  /** The width, in world units, of the shaded upright rectangle that has its middle at a point: a box that the point's name belongs to. */
  private houseOf(s: PlaneState, x: number, y: number): number {
    for (const path of Object.values(s.paths)) {
      if (!path.fill || !path.closed || path.points.length !== 4) continue;
      const [xs, ys] = [path.points.map((p) => p[0]), path.points.map((p) => p[1])];
      const [left, right, low, high] = [Math.min(...xs), Math.max(...xs), Math.min(...ys), Math.max(...ys)];
      const upright = path.points.every((p) => (p[0] === left || p[0] === right) && (p[1] === low || p[1] === high));
      const near = (a: number, b: number, range: number) => Math.abs(a - b) < 1e-3 * range;
      if (upright && near((left + right) / 2, x, s.xMax - s.xMin) && near((low + high) / 2, y, s.yMax - s.yMin)) {
        return this.px(s, right) - this.px(s, left);
      }
    }
    return 0;
  }

  private colorOf(p: PlanePoint, out: THREE.Color): THREE.Color {
    const theme = this.theme;
    if (p.state) return out.set(theme.states[p.state] ?? theme.point);
    if (p.group !== null) return out.set(theme.groups[p.group % theme.groups.length]);
    return out.set(theme.point);
  }

  private pathPositions(s: PlaneState, points: [number, number][], closed: boolean): number[] {
    const out: number[] = [];
    const box = { xMin: s.xMin, xMax: s.xMax, yMin: s.yMin, yMax: s.yMax };
    const at = new THREE.Vector3();
    const all = closed && points.length > 2 ? [...points, points[0]] : points;
    // On a landscape a straight line would cut through the hills, so follow the ground in short steps.
    const pieces = this.relief ? 12 : 1;
    for (let k = 0; k + 1 < all.length; k++) {
      const clipped = clipSegment(all[k], all[k + 1], box);
      if (!clipped) continue;
      const [a, b] = clipped;
      for (let step = 0; step <= pieces; step++) {
        const t = step / pieces;
        this.place(s, a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, 0.05, at);
        out.push(at.x, at.y, at.z);
      }
    }
    return out;
  }

  sync(structure: Structure, focus: TraceEvent | null, state?: State): void {
    const s = structure as PlaneState;
    const fresh = this.last?.focus !== focus;
    this.last = { s, focus };
    // Named, as a table is, once anything but a queue or stack shares the stage with it.
    if (state) {
      const others = state.order.some((id) => id !== s.id && state.structures[id].kind !== 'seq');
      this.title.element.classList.toggle('ap-hidden', !others);
    }
    const theme = this.theme;
    const mine = focus && focus.id === s.id ? focus : null;

    if ((s.field ? s.field.revision : 0) !== this.fieldRevision) this.buildField(s);

    const seen = new Set<number>();
    for (const p of s.points) {
      seen.add(p.id);
      let dot = this.dots.get(p.id);
      if (!dot) {
        const mesh = new THREE.Mesh(
          p.shape === 'diamond' ? this.diamond : this.sphere,
          new THREE.MeshStandardMaterial({ roughness: 0.35, metalness: 0.1 }),
        );
        mesh.scale.setScalar(0.001);
        this.board.add(mesh);
        dot = {
          mesh, text: null, side: 0, x: p.x, y: p.y, targetX: p.x, targetY: p.y, scale: 0, targetScale: 1,
          pop: 0, glow: 0.1, targetGlow: 0.1, color: this.colorOf(p, new THREE.Color()), leaving: false, housed: 0,
        };
        mesh.material.color.copy(dot.color);
        this.dots.set(p.id, dot);
      }
      dot.leaving = false;
      dot.targetX = p.x;
      dot.targetY = p.y;
      dot.targetScale = p.shape === 'diamond' ? 1 : p.state ? 1.15 : 1;
      dot.targetGlow = p.state ? 0.6 : p.group !== null ? 0.4 : 0.1;
      this.colorOf(p, dot.color);
      dot.housed = p.label && p.shape !== 'diamond' ? this.houseOf(s, p.x, p.y) : 0;
      if (p.label !== null && !dot.text) {
        dot.text = label('ap-point');
        this.board.add(dot.text);
      }
      if (dot.text) setText(dot.text, p.label ?? '');
    }
    for (const [id, dot] of this.dots) {
      if (!seen.has(id)) {
        dot.leaving = true;
        dot.targetScale = 0;
      }
    }

    // Transient highlights for the event being shown.
    let linked: [number, number] | null = null;
    if (mine) {
      const touched: number[] =
        mine.op === 'plane.pair' ? [mine.a, mine.b]
          : mine.op === 'plane.mark' ? mine.points
            : typeof mine.point === 'number' ? [mine.point] : [];
      for (const id of touched) {
        const dot = this.dots.get(id);
        if (!dot || dot.leaving) continue;
        if (fresh) dot.pop = mine.op === 'plane.move' ? 0.5 : 1;
        if (mine.op === 'plane.probe' || mine.op === 'plane.pair') {
          dot.targetGlow = 0.9;
          dot.targetScale *= 1.25;
          if (mine.op === 'plane.pair') dot.color.set(theme.focus.compare);
        }
      }
      if (mine.op === 'plane.pair' && this.dots.has(mine.a) && this.dots.has(mine.b)) linked = [mine.a, mine.b];
    }
    this.linked = linked;
    this.link.material.color.set(theme.focus.compare);

    for (const [name, path] of Object.entries(s.paths)) {
      let trail = this.trails.get(name);
      if (!trail) {
        const line = new Line2(new LineGeometry(), new LineMaterial({ worldUnits: true, linewidth: LINE }));
        line.renderOrder = 2;
        this.board.add(line);
        const dot = new THREE.Mesh(this.disc, new THREE.MeshBasicMaterial());
        dot.renderOrder = 2;
        dot.visible = false;
        this.board.add(dot);
        trail = { line, revision: -1, color: new THREE.Color(), area: null, dot };
        this.trails.set(name, trail);
      }
      // A path without a state wears the first group colour, the blue paths have always had.
      trail.color.set((path.state && theme.states[path.state]) || theme.groups[0]);
      if (trail.revision !== path.revision) {
        trail.revision = path.revision;
        this.shade(s, trail, path.fill ? path.points : null);
        const positions = this.pathPositions(s, path.points, path.closed);
        const point = collapsed(path.points) && clipSegment(path.points[0], path.points[0], s) !== null;
        trail.line.visible = positions.length >= 6 && !point;
        if (trail.line.visible) {
          trail.line.geometry.dispose();
          trail.line.geometry = new LineGeometry();
          trail.line.geometry.setPositions(positions);
        }
        trail.dot.visible = point;
        if (point) this.place(s, path.points[0][0], path.points[0][1], 0.06, trail.dot.position);
      }
    }
    for (const [name, trail] of this.trails) {
      if (!(name in s.paths)) {
        trail.line.geometry.dispose();
        trail.line.material.dispose();
        trail.line.removeFromParent();
        trail.dot.material.dispose();
        trail.dot.removeFromParent();
        this.shade(s, trail, null);
        this.trails.delete(name);
      }
    }
  }

  /**
   * Shade the inside of a closed path in its colour, faintly, under the points; or remove the
   * shading with `points` null. On a landscape the shading lies flat over the lowest ground.
   */
  private shade(s: PlaneState, trail: Trail, points: [number, number][] | null): void {
    if (trail.area) {
      trail.area.geometry.dispose();
      trail.area.material.dispose();
      trail.area.removeFromParent();
      trail.area = null;
    }
    if (!points || points.length < 3) return;
    const clamp = (value: number, low: number, high: number) => Math.max(low, Math.min(high, value));
    const outline = points.map(([x, y]) => new THREE.Vector2(
      clamp(this.px(s, x), -this.width / 2, this.width / 2),
      clamp(this.py(s, y), -this.depth / 2, this.depth / 2),
    ));
    const area = new THREE.Mesh(
      new THREE.ShapeGeometry(new THREE.Shape(outline)),
      new THREE.MeshBasicMaterial({ transparent: true, opacity: FILL_OPACITY, depthWrite: false, side: THREE.DoubleSide }),
    );
    area.position.z = this.relief ? 0.03 : 0.005;
    area.renderOrder = 1;
    area.material.color.copy(trail.color);
    this.board.add(area);
    trail.area = area;
  }

  private linked: [number, number] | null = null;
  private readonly scratch = new THREE.Vector3();

  update(dt: number, rate: number): void {
    const s = this.last?.s;
    if (!s) return;
    const lambda = 9 * rate;
    for (const [id, dot] of this.dots) {
      dot.x = damp(dot.x, dot.targetX, lambda, dt);
      dot.y = damp(dot.y, dot.targetY, lambda, dt);
      dot.scale = damp(dot.scale, dot.targetScale, 12 * rate, dt);
      dot.pop = damp(dot.pop, 0, 5 * Math.min(rate, 4), dt);
      dot.glow = damp(dot.glow, dot.targetGlow, lambda, dt);
      dampColor(dot.mesh.material.color, dot.color, lambda, dt);
      if (dot.leaving && dot.scale < 0.02) {
        dot.mesh.material.dispose();
        dot.mesh.removeFromParent();
        if (dot.text) removeLabel(dot.text);
        this.dots.delete(id);
        continue;
      }
      const size = Math.max(0.001, dot.scale * (1 + dot.pop * 0.6));
      this.place(s, dot.x, dot.y, RADIUS * size * 0.9 + dot.pop * 0.25, dot.mesh.position);
      dot.mesh.scale.setScalar(size);
      dot.mesh.material.emissive.copy(dot.mesh.material.color);
      dot.mesh.material.emissiveIntensity = dot.glow;
      // On a landscape "above" is up out of the ground. On a flat chart the names are placed together, below.
      if (dot.text && this.relief) dot.text.position.set(dot.mesh.position.x, dot.mesh.position.y, dot.mesh.position.z + RADIUS * 2.2);
    }
    if (!this.relief) this.placeNames();

    const a = this.linked ? this.dots.get(this.linked[0]) : undefined;
    const b = this.linked ? this.dots.get(this.linked[1]) : undefined;
    this.linkStrength = damp(this.linkStrength, a && b ? 1 : 0, 14 * rate, dt);
    if (a && b) {
      const from = a.mesh.position;
      const to = b.mesh.position;
      this.link.geometry.setPositions([from.x, from.y, from.z, to.x, to.y, to.z]);
    }
    this.link.visible = this.linkStrength > 0.02;
    this.link.material.opacity = this.linkStrength * 0.9;

    for (const trail of this.trails.values()) {
      dampColor(trail.line.material.color, trail.color, lambda, dt);
      trail.dot.material.color.copy(trail.line.material.color);
      if (trail.area) dampColor(trail.area.material.color, trail.color, lambda, dt);
    }
  }

  dispose(): void {
    for (const dot of this.dots.values()) {
      dot.mesh.material.dispose();
      if (dot.text) removeLabel(dot.text);
    }
    for (const trail of this.trails.values()) {
      trail.line.geometry.dispose();
      trail.line.material.dispose();
      trail.dot.material.dispose();
      trail.area?.geometry.dispose();
      trail.area?.material.dispose();
    }
    for (const tick of this.ticks) removeLabel(tick);
    removeLabel(this.title);
    this.surface?.geometry.dispose();
    this.surface?.material.dispose();
    this.wire?.geometry.dispose();
    this.wire?.material.dispose();
    this.link.geometry.dispose();
    this.link.material.dispose();
    this.floor.geometry.dispose();
    this.floor.material.dispose();
    this.frame.geometry.dispose();
    this.frame.material.dispose();
    this.sphere.dispose();
    this.diamond.dispose();
    this.disc.dispose();
  }
}
