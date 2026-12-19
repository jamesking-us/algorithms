// An array that holds a binary heap, drawn twice: as the usual row of bars, and above it
// as the complete binary tree the row stands for. Element i sits over elements 2i+1 and
// 2i+2, and each value has one ball in the tree that follows it from slot to slot.

import * as THREE from 'three';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import type { ArrayState, State, Structure } from '../model';
import { formatNumber } from '../plane';
import { damp, dampColor, type SceneView } from '../stage';
import type { Theme } from '../theme';
import type { TraceEvent } from '../trace';
import { ArrayView } from './array';
import { label, removeLabel, setText } from './labels';

const LEVEL = 1.75; // distance between levels of the tree
const RADIUS = 0.5;
const ROW_TALLEST = 2.6; // the bars are kept short to leave the height to the tree
const MARGIN = 0.7;

interface Ball {
  mesh: THREE.Mesh<THREE.SphereGeometry, THREE.MeshStandardMaterial>;
  value: CSS2DObject;
  x: number;
  y: number;
  shown: number;
  glow: number;
  target: { x: number; y: number; shown: number; glow: number; color: THREE.Color };
  seen: boolean;
}

interface Link {
  mesh: THREE.Mesh<THREE.BoxGeometry, THREE.MeshBasicMaterial>;
  shown: number;
  heat: number;
  target: { shown: number; heat: number; color: THREE.Color };
}

/** Where slot `i` of a complete binary tree sits: its level, and `x` from -0.5 to 0.5 across the tree. */
export function heapSlot(i: number): { x: number; level: number } {
  const level = Math.floor(Math.log2(i + 1));
  const across = i + 1 - 2 ** level;
  return { x: (across + 0.5) / 2 ** level - 0.5, level };
}

export class HeapView implements SceneView {
  readonly group = new THREE.Group();
  private readonly row: ArrayView;
  private readonly tree = new THREE.Group();
  private readonly sphere = new THREE.SphereGeometry(RADIUS, 32, 20);
  private readonly box = new THREE.BoxGeometry(1, 1, 1);
  private readonly balls = new Map<number, Ball>();
  private readonly links: Link[] = [];
  private readonly indices: CSS2DObject[] = [];
  private readonly slots: THREE.Vector2[] = [];
  private readonly width: number;
  private readonly treeHeight: number;
  private theme!: Theme;
  private last: { a: ArrayState; focus: TraceEvent | null; state: State } | null = null;

  constructor(final: ArrayState, options: { titled?: boolean } = {}) {
    this.row = new ArrayView(final, { tallest: ROW_TALLEST, titled: options.titled });
    const n = Math.max(1, final.items.length);
    const levels = Math.floor(Math.log2(n)) + 1;
    const rowSize = this.row.size();
    this.width = Math.max(rowSize.width - 1.5 - 2 * this.row.shift, 2 ** (levels - 1) * (2 * RADIUS + 0.25));
    this.treeHeight = (levels - 1) * LEVEL + 2 * RADIUS + 2 * MARGIN;
    const total = this.treeHeight + rowSize.height;
    this.row.group.position.y = -total / 2 + rowSize.height / 2;
    this.tree.position.y = total / 2 - this.treeHeight / 2;
    this.tree.position.x = this.row.shift;
    this.group.add(this.row.group, this.tree);

    const top = ((levels - 1) * LEVEL) / 2;
    for (let i = 0; i < n; i++) {
      const slot = heapSlot(i);
      this.slots.push(new THREE.Vector2(slot.x * this.width, top - slot.level * LEVEL));
    }
    for (let i = 0; i < n; i++) {
      const at = this.slots[i];
      const index = label('ap-index', String(i));
      index.position.set(at.x - RADIUS - 0.22, at.y + RADIUS * 0.75, 0);
      this.tree.add(index);
      this.indices.push(index);
      if (i === 0) continue;
      // The link from slot i up to its parent. Links belong to slots, not to values.
      const parent = this.slots[(i - 1) >> 1];
      const mesh = new THREE.Mesh(this.box, new THREE.MeshBasicMaterial({ transparent: true, opacity: 0 }));
      const length = Math.max(0.01, parent.distanceTo(at) - 2 * RADIUS - 0.12);
      mesh.scale.set(length, 0.07, 0.02);
      mesh.position.set((parent.x + at.x) / 2, (parent.y + at.y) / 2, -0.1);
      mesh.rotation.z = Math.atan2(at.y - parent.y, at.x - parent.x);
      this.tree.add(mesh);
      this.links[i] = { mesh, shown: 0, heat: 0, target: { shown: 0, heat: 0, color: new THREE.Color() } };
    }
  }

  readable(): number {
    return 28;
  }

  size(): { width: number; height: number } {
    const rowSize = this.row.size();
    return {
      width: Math.max(rowSize.width, this.width + 2 * RADIUS + 1.6 + 2 * this.row.shift),
      height: this.treeHeight + rowSize.height,
    };
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    this.row.setTheme(theme);
    if (this.last) this.sync(this.last.a, this.last.focus, this.last.state);
  }

  sync(structure: Structure, focus: TraceEvent | null, state: State): void {
    const a = structure as ArrayState;
    this.last = { a, focus, state };
    this.row.sync(a, focus, state);
    const mine = focus && focus.id === a.id ? focus : null;
    const pair = mine && (mine.op === 'array.compare' || mine.op === 'array.swap') ? [mine.i as number, mine.j as number] : null;

    for (const ball of this.balls.values()) ball.seen = false;
    a.items.forEach((item, i) => {
      const at = this.slots[i];
      if (!at) return;
      let ball = this.balls.get(item.key);
      if (!ball) {
        ball = this.createBall(at);
        this.balls.set(item.key, ball);
      }
      ball.seen = true;
      const look = this.row.look(item.key);
      const target = ball.target;
      target.x = at.x;
      target.y = at.y;
      target.shown = i < a.heap ? 1 : 0;
      if (look) {
        target.color.copy(look.color);
        target.glow = look.glow;
      }
      setText(ball.value, formatNumber(item.value));
    });
    for (const [key, ball] of this.balls) {
      if (!ball.seen) {
        this.tree.remove(ball.mesh);
        removeLabel(ball.value);
        ball.mesh.material.dispose();
        this.balls.delete(key);
      }
    }

    this.links.forEach((link, i) => {
      const parent = (i - 1) >> 1;
      const hot = pair !== null && pair.includes(i) && pair.includes(parent);
      link.target.shown = i < a.heap ? 1 : 0;
      link.target.heat = hot ? 1 : 0;
      link.target.color.set(
        hot ? (mine!.op === 'array.swap' ? this.theme.focus.swap : this.theme.focus.compare) : this.theme.idleHigh,
      );
    });
    this.indices.forEach((index, i) => index.element.classList.toggle('ap-hidden', i >= a.heap));
  }

  private createBall(at: THREE.Vector2): Ball {
    const mesh = new THREE.Mesh(
      this.sphere,
      new THREE.MeshStandardMaterial({ roughness: 0.3, metalness: 0.05, transparent: true }),
    );
    const value = label('ap-neuron');
    this.tree.add(mesh, value);
    return {
      mesh, value, x: at.x, y: at.y, shown: 0, glow: 0, seen: true,
      target: { x: at.x, y: at.y, shown: 0, glow: 0, color: new THREE.Color() },
    };
  }

  update(dt: number, rate: number): void {
    this.row.update(dt, rate);
    const lambda = 9 * rate;
    for (const ball of this.balls.values()) {
      const target = ball.target;
      const travel = Math.hypot(target.x - ball.x, target.y - ball.y);
      // Two values trading places pass in front of and behind each other.
      const side = target.y > ball.y || (target.y === ball.y && target.x > ball.x) ? 1 : -1;
      ball.x = damp(ball.x, target.x, lambda, dt);
      ball.y = damp(ball.y, target.y, lambda, dt);
      ball.shown = damp(ball.shown, target.shown, lambda, dt);
      ball.glow = damp(ball.glow, target.glow, lambda, dt);
      dampColor(ball.mesh.material.color, target.color, lambda * 1.5, dt);
      const z = side * Math.min(0.9, travel * 0.45);
      const scale = 0.4 + 0.6 * ball.shown;
      ball.mesh.position.set(ball.x, ball.y, z);
      ball.mesh.scale.setScalar(scale);
      ball.mesh.visible = ball.shown > 0.02;
      ball.mesh.material.opacity = ball.shown;
      ball.mesh.material.emissive.copy(ball.mesh.material.color);
      ball.mesh.material.emissiveIntensity = ball.glow * 0.8;
      ball.value.position.set(ball.x, ball.y, z + RADIUS);
      ball.value.element.style.opacity = String(ball.shown);
    }
    for (const link of this.links) {
      if (!link) continue;
      link.shown = damp(link.shown, link.target.shown, lambda, dt);
      link.heat = damp(link.heat, link.target.heat, lambda * 1.4, dt);
      dampColor(link.mesh.material.color, link.target.color, lambda * 1.5, dt);
      link.mesh.material.opacity = link.shown * (0.55 + 0.45 * link.heat);
      link.mesh.scale.y = 0.07 + 0.07 * link.heat;
      link.mesh.visible = link.shown > 0.02;
    }
  }

  dispose(): void {
    this.row.dispose();
    for (const ball of this.balls.values()) {
      removeLabel(ball.value);
      ball.mesh.material.dispose();
    }
    for (const link of this.links) link?.mesh.material.dispose();
    for (const index of this.indices) removeLabel(index);
    this.sphere.dispose();
    this.box.dispose();
  }
}
