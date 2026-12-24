// Linked nodes: a linked list drawn as boxes in a row, or a tree drawn as discs in levels.
//
// The model decides where each node belongs (see ../nodes.ts). This view creates and removes
// the pieces as nodes and links come and go, and glides everything to its place.

import * as THREE from 'three';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import type { Structure } from '../model';
import { besideBox, labelFit, layoutForest, NO_NAMES, onPlate, spreadOf, TREE_DX, type Forest, type Names } from '../forest';
import { KEY_COLUMNS, nodeText, type LinkedNode, type NodesState } from '../nodes';
import { damp, dampColor, type SceneView } from '../stage';
import type { Theme } from '../theme';
import type { TraceEvent } from '../trace';
import { label, removeLabel, setText } from './labels';

const BORDER = 0.075;
/** List: column spacing, box size, how far an unspliced node floats above the row. */
const LIST = { dx: 2.25, width: 1.3, height: 1.1, raise: 1.9, row: 0.5 };
/** Tree: column and level spacing, disc radius. */
const TREE = { dx: TREE_DX, dy: 1.8, radius: 0.58 };
/** Height of the title row, when there is one. */
const TITLE = 0.9;
const SEGMENTS = 20;
const ARROW = 0.3;
/** Pointers that name a fixed end of the structure rather than a position in a walk. */
const ANCHORS = new Set(['head', 'tail', 'root', 'front', 'back', 'top']);
/** Height of one pointer tag, for stacking several on one node. */
const TAG = 0.62;
/** Fills for painted nodes. The same in every theme: the colours are the names the algorithm uses. */
const PAINT = { red: '#d23645', black: '#11141b' };
/** A node that holds several keys is a box with one cell for each key. */
const BOX = { cell: KEY_COLUMNS * TREE.dx, pad: 0.26, height: 0.92 };
const boxWidth = (keys: number): number => Math.max(1, keys) * BOX.cell + BOX.pad;
/** Stands for the list's terminating null as the target of a link. */
const TO_NULL = -1;
const STANDARD_FIELDS = new Set(['next', 'prev', 'left', 'right', 'parent']);
/** A list link named L1, L2… is an express lane over the row, as in a skip list: its number, or 0. */
const lane = (field: string): number => Number(/^L(\d+)$/.exec(field)?.[1] ?? 0);

interface NodeVisual {
  id: number;
  group: THREE.Group;
  stroke: THREE.Mesh<THREE.BufferGeometry, THREE.MeshBasicMaterial>;
  fill: THREE.Mesh<THREE.BufferGeometry, THREE.MeshBasicMaterial>;
  text: CSS2DObject;
  note: CSS2DObject;
  target: THREE.Vector3;
  strokeColor: THREE.Color;
  fillColor: THREE.Color;
  scale: number;
  targetScale: number;
  pop: number;
  leaving: boolean;
  /** How many keys the node's box was cut for, or -1 for the ordinary shape. */
  cells: number;
  /** Half the node's width and height, for whatever is attached to its outline. */
  half: { w: number; h: number };
  /** What the keys label shows now, so that it is rebuilt only when that changes. */
  written: string;
}

interface EdgeVisual {
  from: number;
  to: number;
  field: string;
  /** Columns from source to target, and whether either end floats above the row. */
  span: number;
  floating: boolean;
  mesh: THREE.Mesh<THREE.BufferGeometry, THREE.MeshBasicMaterial>;
  arrow: THREE.Mesh<THREE.BufferGeometry, THREE.MeshBasicMaterial> | null;
  key: CSS2DObject | null;
  color: THREE.Color;
  thickness: number;
  targetThickness: number;
  /** From a node with several keys: where under its box the link leaves, as an offset from the centre. */
  drop: number | null;
}

interface PointerVisual {
  tag: CSS2DObject;
  position: THREE.Vector3;
  target: THREE.Vector3;
  placed: boolean;
}

export function roundedRect(width: number, height: number, radius: number): THREE.ShapeGeometry {
  const [w, h] = [width / 2, height / 2];
  const shape = new THREE.Shape();
  shape.moveTo(-w + radius, -h);
  shape.lineTo(w - radius, -h);
  shape.quadraticCurveTo(w, -h, w, -h + radius);
  shape.lineTo(w, h - radius);
  shape.quadraticCurveTo(w, h, w - radius, h);
  shape.lineTo(-w + radius, h);
  shape.quadraticCurveTo(-w, h, -w, h - radius);
  shape.lineTo(-w, -h + radius);
  shape.quadraticCurveTo(-w, -h, -w + radius, -h);
  return new THREE.ShapeGeometry(shape, 6);
}

/** A flat strip along a curve, rebuilt in place every frame. */
function ribbonGeometry(): THREE.BufferGeometry {
  const geometry = new THREE.BufferGeometry();
  geometry.setAttribute('position', new THREE.BufferAttribute(new Float32Array((SEGMENTS + 1) * 6), 3));
  const index: number[] = [];
  for (let k = 0; k < SEGMENTS; k++) {
    const a = k * 2;
    index.push(a, a + 1, a + 2, a + 1, a + 3, a + 2);
  }
  geometry.setIndex(index);
  return geometry;
}

const scratch = { a: new THREE.Vector2(), b: new THREE.Vector2(), c: new THREE.Vector2(), d: new THREE.Vector2() };

export class NodesView implements SceneView {
  readonly group = new THREE.Group();
  private readonly isList: boolean;
  /** List: the most columns and rows. Tree: the widest the layout gets in world units, and the most levels. */
  private readonly extent: { width: number; height: number };
  /** The tree layout at the step on screen. */
  private forest: Forest | null = null;
  private readonly outer: THREE.BufferGeometry;
  private readonly inner: THREE.BufferGeometry;
  private readonly triangle = new THREE.CircleGeometry(ARROW * 0.62, 3);
  private readonly boxes = new Map<number, { outer: THREE.BufferGeometry; inner: THREE.BufferGeometry }>();
  private readonly nodes = new Map<number, NodeVisual>();
  private readonly edges = new Map<string, EdgeVisual>();
  private readonly pointers = new Map<string, PointerVisual>();
  private readonly terminal: CSS2DObject | null;
  private readonly terminalAt = new THREE.Vector3();
  private readonly terminalTarget = new THREE.Vector3();
  private theme!: Theme;
  private last: { s: NodesState; focus: TraceEvent | null } | null = null;

  /** Room above the nodes for the structure's name, when the stage shows others of its kind. */
  private readonly top: number;
  /** How many times wider than its layout a tree is drawn, for long names to stand side by side (see stretch). */
  private wide = 1;
  private readonly longest: Names;
  /** From one level of a tree to the next: further when a link's name and a box's note stand one above the other there. */
  private readonly dy: number;
  /** Pixels per world unit, as the stage last said. */
  private unit = 30;

  /**
   * `final` is the structure at the end of the trace; its largest extent fixes the frame. `titled`
   * names it above the nodes, for when several lists or trees share the stage.
   */
  constructor(final: NodesState, options: { titled?: boolean; frame?: { width: number; levels: number }; longest?: Names } = {}) {
    this.isList = final.layout === 'list';
    if (this.isList) this.extent = { ...final.extent };
    else {
      // The frame is the largest the layout gets over the whole trace; without one, the end decides.
      const end = layoutForest(final);
      const frame = options.frame ?? { width: end.right - end.left, levels: end.levels };
      this.extent = { width: frame.width, height: Math.max(1, frame.levels, final.extent.height) };
    }
    this.top = options.titled ? TITLE : 0;
    this.longest = options.longest ?? NO_NAMES;
    this.dy = TREE.dy * (!this.isList && besideBox(final).size > 0 ? 1.65 : 1);
    if (options.titled) {
      const title = label('ap-title', final.id);
      if (this.isList) {
        // Just above the chain, starting over its first node, so it reads as that chain's name.
        const first = this.place(new THREE.Vector3(), 0, 0, false, this.extent.width);
        title.position.set(first.x - LIST.width / 2, first.y + LIST.height / 2 + 0.45, 0);
        title.element.classList.add('ap-start');
      } else {
        title.position.set(0, this.size().height / 2 - 0.55, 0);
      }
      this.group.add(title);
    }
    if (this.isList) {
      this.outer = roundedRect(LIST.width, LIST.height, 0.2);
      this.inner = roundedRect(LIST.width - 2 * BORDER, LIST.height - 2 * BORDER, 0.14);
      this.terminal = label('ap-null', 'null');
      this.group.add(this.terminal);
    } else {
      this.outer = new THREE.CircleGeometry(TREE.radius, 48);
      this.inner = new THREE.CircleGeometry(TREE.radius - BORDER, 48);
      this.terminal = null;
    }
  }

  readable(): number {
    return this.isList ? 26 : 28;
  }

  size(): { width: number; height: number } {
    if (this.isList) return { width: Math.max(4, this.extent.width) * LIST.dx + 1, height: 7.6 + this.top };
    return {
      width: Math.max(5 * TREE.dx, this.extent.width) + 3,
      height: Math.max(3, this.extent.height) * this.dy + 2.4 + this.top,
    };
  }

  /** How many times wider than its layout the tree would be drawn at this density if there were room. */
  wants(unit: number): number {
    return this.isList ? 1 : spreadOf(this.longest, unit, Infinity);
  }

  /**
   * On a small stage names stop shrinking at their least size, and those of neighbours then meet. A
   * tree with room at its sides is spread out until they do not, as far as there is room.
   */
  stretch(unit: number, most: number): number {
    if (this.isList) return 1;
    const wide = spreadOf(this.longest, unit, most);
    if (wide !== this.wide || unit !== this.unit) {
      this.wide = wide;
      this.unit = unit;
      if (this.last) this.sync(this.last.s, this.last.focus);
    }
    return wide;
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    if (this.last) this.sync(this.last.s, this.last.focus);
  }

  /**
   * Where a node is drawn. In a list, (x, y) is its layout position and `width` is unused. In a
   * tree, x is its centre in the tree layout, y its level, and `width` the middle of the layout,
   * which is kept in the middle of the frame.
   */
  private place(out: THREE.Vector3, x: number, y: number, raised: boolean, width: number): THREE.Vector3 {
    if (this.isList) {
      return out.set((x - (this.extent.width - 1) / 2) * LIST.dx, LIST.row + (raised ? LIST.raise : 0) - this.top / 2, 0);
    }
    return out.set((x - width) * this.wide, ((this.extent.height - 1) / 2 - y) * this.dy - 0.1 - this.top / 2, 0);
  }

  /** The position a node is drawn at, in this view's terms: see `place`. */
  private spot(out: THREE.Vector3, node: LinkedNode, middle: number): THREE.Vector3 {
    if (this.isList) return this.place(out, node.x, node.y, node.raised, middle);
    const at = this.forest?.at.get(node.id) ?? { x: 0, level: 0 };
    return this.place(out, at.x, at.level, false, middle);
  }

  private addNode(node: LinkedNode, at: THREE.Vector3): NodeVisual {
    const group = new THREE.Group();
    const stroke = new THREE.Mesh(this.outer, new THREE.MeshBasicMaterial());
    const fill = new THREE.Mesh(this.inner, new THREE.MeshBasicMaterial());
    fill.position.z = 0.01;
    const text = label('ap-node');
    // The note sits at the node's upper right, clear of the links and of pointer tags.
    const note = label('ap-note ap-start');
    if (this.isList) note.position.set(LIST.width / 2 - 0.25, LIST.height / 2 + 0.3, 0);
    else note.position.set(TREE.radius * 0.8, TREE.radius * 0.95, 0.05);
    group.add(stroke, fill, text, note);
    group.position.copy(at);
    group.scale.setScalar(0.001);
    this.group.add(group);
    const visual: NodeVisual = {
      id: node.id, group, stroke, fill, text, note, target: at.clone(),
      strokeColor: new THREE.Color(this.theme.idleHigh), fillColor: new THREE.Color(this.theme.nodeFill),
      scale: 0, targetScale: 1, pop: 0, leaving: false, cells: -1, written: '',
      half: this.isList ? { w: LIST.width / 2, h: LIST.height / 2 } : { w: TREE.radius, h: TREE.radius },
    };
    stroke.material.color.copy(visual.strokeColor);
    fill.material.color.copy(visual.fillColor);
    this.nodes.set(node.id, visual);
    return visual;
  }

  /** Show a node's keys in a box cut to their number, one cell each; `hot` is the key being read. */
  private writeKeys(visual: NodeVisual, keys: number[], hot: number | undefined): void {
    if (visual.cells !== keys.length) {
      let box = this.boxes.get(keys.length);
      if (!box) {
        const wide = boxWidth(keys.length);
        box = { outer: roundedRect(wide, BOX.height, 0.2), inner: roundedRect(wide - 2 * BORDER, BOX.height - 2 * BORDER, 0.14) };
        this.boxes.set(keys.length, box);
      }
      visual.stroke.geometry = box.outer;
      visual.fill.geometry = box.inner;
      visual.cells = keys.length;
      visual.half = { w: boxWidth(keys.length) / 2, h: BOX.height / 2 };
      visual.note.position.set(visual.half.w - 0.2, visual.half.h + 0.3, 0.05);
    }
    const written = `${keys.join(',')}|${hot ?? ''}`;
    if (written === visual.written) return;
    visual.written = written;
    const element = visual.text.element;
    element.classList.add('ap-keys');
    element.replaceChildren(
      ...keys.map((key, at) => {
        const cell = document.createElement('span');
        cell.className = at === hot ? 'ap-key ap-key-hot' : 'ap-key';
        cell.style.width = `calc(var(--u) * ${BOX.cell.toFixed(3)}px)`;
        cell.textContent = String(key);
        return cell;
      }),
    );
  }

  private removeNode(visual: NodeVisual): void {
    removeLabel(visual.text);
    removeLabel(visual.note);
    visual.stroke.material.dispose();
    visual.fill.material.dispose();
    visual.group.removeFromParent();
    this.nodes.delete(visual.id);
  }

  private addEdge(key: string, from: number, to: number, field: string): EdgeVisual {
    const mesh = new THREE.Mesh(ribbonGeometry(), new THREE.MeshBasicMaterial({ side: THREE.DoubleSide }));
    mesh.frustumCulled = false;
    mesh.position.z = -0.05;
    this.group.add(mesh);
    let arrow: EdgeVisual['arrow'] = null;
    if (this.isList) {
      arrow = new THREE.Mesh(this.triangle, new THREE.MeshBasicMaterial());
      arrow.position.z = -0.04;
      this.group.add(arrow);
    }
    let keyLabel: CSS2DObject | null = null;
    if (!STANDARD_FIELDS.has(field) && !/^\d+$/.test(field) && !(this.isList && lane(field) > 0)) {
      keyLabel = label('ap-weight', field);
      this.group.add(keyLabel);
    }
    const edge: EdgeVisual = {
      from, to, field, span: 1, floating: false, mesh, arrow, key: keyLabel,
      color: new THREE.Color(this.theme.edge), thickness: 0, targetThickness: 0.07, drop: null,
    };
    mesh.material.color.copy(edge.color);
    this.edges.set(key, edge);
    return edge;
  }

  private removeEdge(key: string): void {
    const edge = this.edges.get(key);
    if (!edge) return;
    edge.mesh.geometry.dispose();
    edge.mesh.material.dispose();
    edge.mesh.removeFromParent();
    if (edge.arrow) {
      edge.arrow.material.dispose();
      edge.arrow.removeFromParent();
    }
    if (edge.key) removeLabel(edge.key);
    this.edges.delete(key);
  }

  sync(structure: Structure, focus: TraceEvent | null): void {
    const s = structure as NodesState;
    const fresh = this.last?.focus !== focus;
    this.last = { s, focus };
    const mine = focus && focus.id === s.id ? focus : null;
    const theme = this.theme;
    const boost = theme.bloom > 0 ? 1.35 : 1;
    this.forest = this.isList ? null : layoutForest(s);
    const width = this.forest ? (this.forest.left + this.forest.right) / 2 : 0;
    // The link to a box on the left of its parent arrives from the right: its note goes to the left.
    const leftward = new Set<number>();
    if (this.forest) {
      for (const node of s.nodes) {
        if (!node.keys) continue;
        for (const to of Object.values(node.links)) {
          if ((this.forest.at.get(to)?.x ?? Infinity) < this.forest.at.get(node.id)!.x - 0.01) leftward.add(to);
        }
      }
    }
    const walking = new Set(s.pointers.filter((p) => p.node !== null && !ANCHORS.has(p.name)).map((p) => p.node));

    // Nodes.
    const live = new Set<number>();
    const at = new THREE.Vector3();
    for (const node of s.nodes) {
      live.add(node.id);
      this.spot(at, node, width);
      let visual = this.nodes.get(node.id);
      if (!visual) {
        // A new node appears where it belongs, a little high, and drops into place.
        visual = this.addNode(node, at.clone().setY(at.y + 0.8));
      }
      visual.leaving = false;
      visual.target.copy(at);
      visual.targetScale = 1;
      if (node.keys) this.writeKeys(visual, node.keys, mine && mine.node === node.id && mine.op === 'nodes.read' ? mine.i : undefined);
      else {
        const text = nodeText(node);
        setText(visual.text, text);
        // A label too long for the disc is set smaller, on a plate of its own once it is wider than the disc.
        const length = [...text].length;
        const long = !this.isList && length > 3;
        visual.text.element.dataset.long = long ? (onPlate(length) ? 'plate' : 'small') : '';
        const fit = this.isList ? 1 : labelFit(length);
        visual.text.element.style.setProperty('--fit', String(fit));
      }
      setText(visual.note, node.note ?? '');
      if (visual.cells >= 0) {
        const left = leftward.has(node.id);
        visual.note.position.x = (visual.half.w - 0.2) * (left ? -1 : 1);
        visual.note.element.classList.toggle('ap-end', left);
        visual.note.element.classList.toggle('ap-start', !left);
      }
      visual.text.element.dataset.state = node.state ?? '';
      visual.text.element.dataset.colour = node.colour ?? '';

      const touched = mine && mine.node === node.id;
      const color = node.state ? theme.states[node.state] ?? theme.idleHigh : walking.has(node.id) ? theme.states.active : null;
      if (touched && mine.op === 'nodes.read') {
        visual.strokeColor.set(theme.focus.read).multiplyScalar(boost);
        visual.fillColor.set(theme.nodeFill).lerp(new THREE.Color(theme.focus.read), 0.4);
      } else if (touched && (mine.op === 'nodes.value' || mine.op === 'nodes.keys' || mine.op === 'nodes.children')) {
        visual.strokeColor.set(theme.focus.write).multiplyScalar(boost);
        visual.fillColor.set(theme.nodeFill).lerp(new THREE.Color(theme.focus.write), 0.4);
      } else if (color) {
        visual.strokeColor.set(color).multiplyScalar(boost);
        visual.fillColor.set(theme.nodeFill).lerp(new THREE.Color(color), node.state ? 0.42 : 0.18);
      } else {
        visual.strokeColor.set(theme.idleHigh);
        visual.fillColor.set(theme.nodeFill);
      }
      // Paint is part of the structure, so it fills the node; whatever is happening shows in the outline.
      if (node.colour) {
        const paint = PAINT[node.colour];
        if (touched && (mine.op === 'nodes.read' || mine.op === 'nodes.value')) {
          visual.fillColor.set(paint).lerp(visual.strokeColor, 0.25);
        } else {
          visual.fillColor.set(paint);
          if (!color) visual.strokeColor.set(node.colour === 'red' ? PAINT.red : theme.idleHigh);
        }
      }
      if (fresh && touched && (mine.op === 'nodes.read' || mine.op === 'nodes.value' || mine.op === 'nodes.mark')) visual.pop = 1;
    }
    for (const visual of this.nodes.values()) {
      if (!live.has(visual.id)) {
        visual.leaving = true;
        visual.targetScale = 0;
        visual.strokeColor.set(theme.states.rejected);
      }
    }

    // Links.
    const wanted = new Set<string>();
    const byId = new Map(s.nodes.map((node) => [node.id, node]));
    for (const node of s.nodes) {
      for (const [field, to] of Object.entries(node.links)) {
        const target = byId.get(to);
        if (!target) continue;
        // In a tree, a parent link that mirrors a child link would only draw the edge twice.
        if (!this.isList && field === 'parent' && Object.values(target.links).includes(node.id)) continue;
        const key = `${node.id}:${field}`;
        wanted.add(key);
        let edge = this.edges.get(key);
        if (edge && edge.to !== to) {
          this.removeEdge(key);
          edge = undefined;
        }
        edge ??= this.addEdge(key, node.id, to, field);
        edge.span = this.isList ? target.x - node.x : 0;
        edge.drop = node.keys && /^\d+$/.test(field) ? (Number(field) - node.keys.length / 2) * BOX.cell : null;
        edge.floating = node.raised || target.raised;
        const changed = mine?.op === 'nodes.link' && mine.node === node.id && mine.field === field;
        if (changed) {
          edge.color.set(theme.focus.inspect).multiplyScalar(boost);
          edge.targetThickness = 0.13;
        } else if (mine?.op === 'nodes.children' && mine.node === node.id) {
          // All of a node's children at once: tint them, without the weight of a single changed link.
          edge.color.set(theme.name === 'stage' ? theme.idleHigh : theme.idleLow).lerp(new THREE.Color(theme.focus.inspect), 0.45);
          edge.targetThickness = 0.085;
        } else {
          edge.color.set(theme.name === 'stage' ? theme.idleHigh : theme.idleLow);
          edge.targetThickness = 0.075;
        }
      }
    }
    // The "null" that ends a list sits one column past the last node, which points to it
    // unless its link has been turned elsewhere.
    if (this.terminal) {
      // A list that closes into a ring ends nowhere, so there is no null to show.
      const endless = s.nodes.length > 0 && s.nodes.every((node) => node.links.next !== undefined)
        && s.pointers.every((pointer) => pointer.node !== null);
      this.terminal.element.classList.toggle('ap-hidden', endless);
      this.place(this.terminalTarget, s.order.length, 0, false, width);
      const lastNode = byId.get(s.order[s.order.length - 1]);
      if (lastNode && lastNode.links.next === undefined && !lastNode.raised) {
        const key = `${lastNode.id}:null`;
        wanted.add(key);
        const edge = this.edges.get(key) ?? this.addEdge(key, lastNode.id, TO_NULL, 'next');
        edge.color.set(theme.edge);
        edge.targetThickness = 0.06;
      }
    }
    for (const key of [...this.edges.keys()]) if (!wanted.has(key)) this.removeEdge(key);

    // Named pointers: tags by the node they refer to, stacked when several share one, so that
    // no tag covers another or a neighbouring node. In a list they sit underneath. In a tree the
    // links to the children run underneath, so every tag sits above its node, on a backing that
    // keeps it readable where it crosses the link from the parent.
    const names = new Set<string>();
    const stack = new Map<string, number>();
    // Boxes of keys stand side by side, so a pointer that walks them sits above the first key.
    const boxed = !this.isList && s.nodes.some((node) => node.keys);
    for (const pointer of s.pointers) {
      names.add(pointer.name);
      const side = this.isList ? 'below' : 'above';
      let visual = this.pointers.get(pointer.name);
      if (!visual) {
        const tag = label(side === 'below' ? 'ap-pointer' : 'ap-pointer ap-above ap-tag', pointer.name);
        this.group.add(tag);
        visual = { tag, position: new THREE.Vector3(), target: new THREE.Vector3(), placed: false };
        this.pointers.set(pointer.name, visual);
      }
      const node = pointer.node === null ? undefined : byId.get(pointer.node);
      const slot = `${pointer.node}:${side}`;
      const level = stack.get(slot) ?? 0;
      stack.set(slot, level + 1);
      if (node) this.spot(visual.target, node, width);
      else visual.target.copy(this.terminalTarget);
      const half = (node && this.nodes.get(node.id)?.half) || { w: TREE.radius, h: TREE.radius };
      if (!node) visual.target.y -= 0.6 + level * TAG;
      else if (side === 'below') visual.target.y -= LIST.height / 2 + 0.42 + level * TAG;
      else {
        // Print stops shrinking before a box does: on a small stage the tag needs more than its share.
        visual.target.y += half.h + (node.keys ? Math.max(0.42, 11 / this.unit) : 0.42) + level * TAG;
        if (boxed && !ANCHORS.has(pointer.name) && node.keys && node.keys.length > 1) {
          visual.target.x -= half.w - BOX.pad / 2 - BOX.cell / 2;
        }
      }
      visual.tag.element.classList.toggle('ap-hidden', !node && !this.terminal);
      if (!visual.placed) {
        visual.position.copy(visual.target);
        visual.placed = true;
      }
    }
    for (const [name, visual] of this.pointers) {
      if (!names.has(name)) {
        removeLabel(visual.tag);
        this.pointers.delete(name);
      }
    }
  }

  /** Write a ribbon from `a` to `b` bulging towards control point `c`; returns the end direction in `d`. */
  private drawEdge(edge: EdgeVisual, a: THREE.Vector2, c: THREE.Vector2, b: THREE.Vector2): void {
    const positions = edge.mesh.geometry.getAttribute('position') as THREE.BufferAttribute;
    const half = edge.thickness / 2;
    for (let k = 0; k <= SEGMENTS; k++) {
      const t = k / SEGMENTS;
      const u = 1 - t;
      const x = u * u * a.x + 2 * u * t * c.x + t * t * b.x;
      const y = u * u * a.y + 2 * u * t * c.y + t * t * b.y;
      let tx = 2 * u * (c.x - a.x) + 2 * t * (b.x - c.x);
      let ty = 2 * u * (c.y - a.y) + 2 * t * (b.y - c.y);
      const length = Math.hypot(tx, ty) || 1;
      tx /= length;
      ty /= length;
      positions.setXYZ(k * 2, x - ty * half, y + tx * half, 0);
      positions.setXYZ(k * 2 + 1, x + ty * half, y - tx * half, 0);
    }
    positions.needsUpdate = true;
  }

  private routeEdge(edge: EdgeVisual): void {
    const from = this.nodes.get(edge.from);
    const to = this.nodes.get(edge.to);
    if (!from || (!to && edge.to !== TO_NULL)) return;
    const { a, b, c, d } = scratch;
    const p = from.group.position;
    const q = to ? to.group.position : this.terminalAt;
    const head = edge.arrow ? ARROW * 0.75 : 0;

    if (!to) {
      a.set(p.x + LIST.width / 2 + 0.06, p.y);
      b.set(Math.max(a.x + 0.1, q.x - 0.62), p.y);
      c.copy(a).add(b).multiplyScalar(0.5);
    } else if (this.isList && lane(edge.field) > 0) {
      // An express lane: every link of one level arches to the same height, higher levels higher.
      const level = lane(edge.field);
      const top = LIST.height / 2 + 0.06;
      a.set(p.x + 0.34 - 0.12 * level, p.y + top);
      b.set(q.x - 0.34 + 0.12 * level, q.y + top + 0.06);
      c.set((a.x + b.x) / 2, Math.max(a.y, b.y) + 0.35 + 1.05 * level);
    } else if (this.isList && !edge.floating && Math.abs(edge.span) === 1) {
      // Neighbours: a straight arrow. `next` runs just above the centre line and `prev` just below.
      const side = Math.sign(edge.span);
      const lift = edge.field === 'prev' ? -0.2 : edge.field === 'next' ? 0.2 : 0;
      a.set(p.x + side * (LIST.width / 2 + 0.06), p.y + lift);
      b.set(q.x - side * (LIST.width / 2 + 0.1), q.y + lift);
      c.copy(a).add(b).multiplyScalar(0.5);
    } else if (this.isList && !edge.floating) {
      // Further apart: an arc over the row going right, under it going left.
      const side = edge.span >= 0 ? 1 : -1;
      const edgeY = side * (LIST.height / 2 + 0.06);
      a.set(p.x + side * 0.3, p.y + edgeY);
      b.set(q.x - side * 0.3, q.y + edgeY + side * 0.06);
      const rise = 1.0 + 0.32 * Math.min(6, Math.abs(edge.span));
      c.set((a.x + b.x) / 2, (a.y + b.y) / 2 + side * rise * (edge.span === 0 ? 2 : 1));
      if (edge.span === 0) {
        a.x = p.x - 0.35;
        b.x = p.x + 0.35;
      }
    } else if (edge.drop !== null) {
      // From a box of keys: out of the gap between two keys, down to the top of the child.
      a.set(p.x + edge.drop, p.y - from.half.h);
      b.set(q.x, q.y + to.half.h + 0.04);
      c.copy(a).add(b).multiplyScalar(0.5);
    } else {
      // Anything else: straight between the two shapes, stopping at their outlines.
      d.set(q.x - p.x, q.y - p.y);
      const length = d.length() || 1;
      d.multiplyScalar(1 / length);
      const reach = this.isList
        ? Math.min(LIST.width / 2 / Math.max(0.001, Math.abs(d.x)), LIST.height / 2 / Math.max(0.001, Math.abs(d.y)))
        : TREE.radius;
      const trim = Math.min(reach + 0.05, length / 2);
      a.set(p.x + d.x * trim, p.y + d.y * trim);
      b.set(q.x - d.x * trim, q.y - d.y * trim);
      c.copy(a).add(b).multiplyScalar(0.5);
    }

    // The arrowhead takes the last stretch, so the ribbon stops short of the target.
    d.set(b.x - c.x, b.y - c.y);
    if (d.lengthSq() < 1e-8) d.set(b.x - a.x, b.y - a.y);
    d.normalize();
    if (edge.arrow) {
      edge.arrow.position.set(b.x - d.x * head * 0.45, b.y - d.y * head * 0.45, -0.04);
      edge.arrow.rotation.z = Math.atan2(d.y, d.x);
      edge.arrow.scale.setScalar(Math.min(1, edge.thickness / 0.07) * (0.85 + edge.thickness * 2));
      edge.arrow.material.color.copy(edge.mesh.material.color);
      b.set(b.x - d.x * head, b.y - d.y * head);
    }
    this.drawEdge(edge, a, c, b);
    if (edge.key) {
      const [x, y] = [(a.x + b.x) / 2, (a.y + b.y) / 2];
      if (!this.isList && from.cells >= 0 && to) {
        // Links between boxes fan out: the name stands on the outer side, under the upper box and above the lower one's note.
        const left = d.x < -0.01;
        const under = Math.min(0.5, (from.half.h + 0.22) / Math.max(0.01, p.y - q.y));
        // The flatter the link, the further out its lower half passes under the name.
        const clear = 0.1 + 0.2 * Math.min(4, Math.abs(q.x - p.x) / Math.max(0.01, p.y - q.y));
        edge.key.position.set(p.x + (q.x - p.x) * under + (left ? -clear : clear), p.y + (q.y - p.y) * under, 0);
        edge.key.element.classList.toggle('ap-end', left);
        edge.key.element.classList.toggle('ap-start', !left);
      } else edge.key.position.set(x - d.y * 0.34, y + d.x * 0.34 + 0.05, 0);
    }
  }

  update(dt: number, rate: number): void {
    const lambda = 9 * rate;
    const glide = 7 * rate;
    for (const node of [...this.nodes.values()]) {
      const position = node.group.position;
      position.x = damp(position.x, node.target.x, glide, dt);
      position.y = damp(position.y, node.target.y, glide, dt);
      node.scale = damp(node.scale, node.targetScale, lambda, dt);
      node.pop = damp(node.pop, 0, 5 * Math.min(rate, 4), dt);
      node.group.scale.setScalar(Math.max(0.001, node.scale + node.pop * 0.18));
      dampColor(node.stroke.material.color, node.strokeColor, lambda, dt);
      dampColor(node.fill.material.color, node.fillColor, lambda, dt);
      node.text.element.style.opacity = node.scale < 0.5 ? '0' : '';
      node.note.element.style.opacity = node.scale < 0.5 ? '0' : '';
      if (node.leaving && node.scale < 0.03) this.removeNode(node);
    }
    for (const edge of this.edges.values()) {
      dampColor(edge.mesh.material.color, edge.color, lambda, dt);
      edge.thickness = damp(edge.thickness, edge.targetThickness, lambda, dt);
      this.routeEdge(edge);
    }
    if (this.terminal) {
      this.terminalAt.x = damp(this.terminalAt.x, this.terminalTarget.x, glide, dt);
      this.terminalAt.y = damp(this.terminalAt.y, this.terminalTarget.y, glide, dt);
      this.terminal.position.copy(this.terminalAt);
    }
    for (const pointer of this.pointers.values()) {
      pointer.position.x = damp(pointer.position.x, pointer.target.x, glide, dt);
      pointer.position.y = damp(pointer.position.y, pointer.target.y, glide, dt);
      pointer.tag.position.copy(pointer.position);
    }
  }

  dispose(): void {
    for (const node of [...this.nodes.values()]) this.removeNode(node);
    for (const key of [...this.edges.keys()]) this.removeEdge(key);
    for (const pointer of this.pointers.values()) removeLabel(pointer.tag);
    this.pointers.clear();
    if (this.terminal) removeLabel(this.terminal);
    this.outer.dispose();
    this.inner.dispose();
    for (const box of this.boxes.values()) {
      box.outer.dispose();
      box.inner.dispose();
    }
    this.triangle.dispose();
  }
}
