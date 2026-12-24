// A hash table: a row of numbered buckets with the entries of each one stacked beneath it.

import * as THREE from 'three';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import type { BucketEntry, BucketsState, Structure } from '../model';
import { formatNumber } from '../plane';
import { damp, dampColor, type SceneView } from '../stage';
import type { Theme } from '../theme';
import type { TraceEvent } from '../trace';
import { label, removeLabel, setText } from './labels';
import { roundedRect } from './nodes';

const PITCH = 1.62;
const HEAD = { width: 1.34, height: 0.82 };
const ENTRY = { width: 1.34, height: 0.86, step: 1.04 };
const BORDER = 0.07;
/** Size of the text in a box, in world units: at its largest, for a table with room to spare, and as it always may be. */
const TEXT = { most: 0.56, least: 0.4 };
/** Width of a character, in ems, a little generous, and the room left at the ends of a box. */
const CHAR = 0.62;
const PAD = 0.3;
/** A table no wider than this many boxes of the usual width has its frame filled out to it. */
const FRAME = 6;

/** How wide the boxes are for words of up to `longest` characters in `count` columns, and how large the text in them is. */
export function bucketBox(longest: number, count: number): { width: number; text: number } {
  const wide = (text: number) => Math.max(HEAD.width, longest * CHAR * text + PAD);
  const room = FRAME * PITCH;
  for (let text = TEXT.most; text > TEXT.least; text -= 0.02) if (count * (wide(text) + PITCH - HEAD.width) <= room) return { width: wide(text), text };
  // Too many columns to widen freely: a word a little too long is worth a little width, not more.
  const tight = longest * 0.52 * TEXT.least + 0.1;
  return { width: Math.min(Math.max(HEAD.width, tight), HEAD.width * 1.5), text: TEXT.least };
}

function entryText(key: string, value: number | null | undefined): string {
  return value === null || value === undefined ? key : `${key}: ${formatNumber(value)}`;
}

/** Everything a trace writes in the boxes of a hash table, for the width they need. */
export function bucketWords(events: readonly TraceEvent[], id: string): string[] {
  const words = new Set<string>();
  for (const event of events) {
    if (event.id !== id) continue;
    if (event.op === 'buckets.new' && Array.isArray(event.labels)) for (const name of event.labels) words.add(String(name));
    if (event.op === 'buckets.put') words.add(entryText(event.label ?? String(event.key), event.value));
  }
  return [...words];
}

interface Tile {
  group: THREE.Group;
  stroke: THREE.Mesh<THREE.BufferGeometry, THREE.MeshBasicMaterial>;
  fill: THREE.Mesh<THREE.BufferGeometry, THREE.MeshBasicMaterial>;
  text: CSS2DObject;
  target: THREE.Vector3;
  strokeColor: THREE.Color;
  fillColor: THREE.Color;
  scale: number;
  targetScale: number;
  pop: number;
  leaving: boolean;
}

export class BucketsView implements SceneView {
  readonly group = new THREE.Group();
  private readonly extent: { count: number; depth: number };
  private readonly headOuter: THREE.BufferGeometry;
  private readonly headInner: THREE.BufferGeometry;
  private readonly entryOuter: THREE.BufferGeometry;
  private readonly entryInner: THREE.BufferGeometry;
  private readonly quad = new THREE.PlaneGeometry(1, 1);
  private readonly heads: Tile[] = [];
  private readonly chains: { mesh: THREE.Mesh<THREE.PlaneGeometry, THREE.MeshBasicMaterial>; length: number; target: number }[] = [];
  private readonly entries = new Map<number, Tile>();
  private theme!: Theme;
  private last: { s: BucketsState; focus: TraceEvent | null } | null = null;

  /** Room above the headers for the table's name, when it shares the stage with another table. */
  private readonly titleRoom: number;
  private readonly box: { width: number; text: number };
  private readonly pitch: number;

  /** `final` is the table at the end of the trace; its largest extent fixes the frame. */
  constructor(final: BucketsState, options: { titled?: boolean; words?: string[] } = {}) {
    this.extent = { ...final.extent };
    this.box = bucketBox(Math.max(1, ...(options.words ?? []).map((word) => [...word].length)), this.extent.count);
    this.pitch = this.box.width + PITCH - HEAD.width;
    const shape = (height: number, radius: number) => [
      roundedRect(this.box.width, height, radius), roundedRect(this.box.width - 2 * BORDER, height - 2 * BORDER, radius - 0.05),
    ];
    [this.headOuter, this.headInner] = shape(HEAD.height, 0.12);
    [this.entryOuter, this.entryInner] = shape(ENTRY.height, 0.26);
    this.titleRoom = options.titled ? 0.7 : 0;
    if (options.titled) {
      const title = label('ap-title', final.id);
      title.position.set(0, this.size().height / 2 - 0.45, 0);
      this.group.add(title);
    }
  }

  /** Small print is lost first, so this view keeps more of its size than the pictures when room is short. */
  yields(): number {
    return 0.6;
  }

  readable(): number {
    return 32;
  }

  size(): { width: number; height: number } {
    return {
      width: Math.max(FRAME * PITCH, this.extent.count * this.pitch) + 0.8,
      height: HEAD.height + Math.max(2, this.extent.depth) * ENTRY.step + 2.2 + this.titleRoom,
    };
  }

  private get top(): number {
    return this.size().height / 2 - 1.1 - HEAD.height / 2;
  }

  private tile(outer: THREE.BufferGeometry, inner: THREE.BufferGeometry, className: string, at: THREE.Vector3): Tile {
    const group = new THREE.Group();
    const stroke = new THREE.Mesh(outer, new THREE.MeshBasicMaterial({ color: this.theme.idleHigh }));
    const fill = new THREE.Mesh(inner, new THREE.MeshBasicMaterial({ color: this.theme.nodeFill }));
    fill.position.z = 0.01;
    const text = label(className);
    text.element.style.setProperty('--text', String(this.box.text));
    group.add(stroke, fill, text);
    group.position.copy(at);
    group.scale.setScalar(0.001);
    this.group.add(group);
    return {
      group, stroke, fill, text, target: at.clone(),
      strokeColor: new THREE.Color(this.theme.idleHigh), fillColor: new THREE.Color(this.theme.nodeFill),
      scale: 0, targetScale: 1, pop: 0, leaving: false,
    };
  }

  private discard(tile: Tile): void {
    removeLabel(tile.text);
    tile.stroke.material.dispose();
    tile.fill.material.dispose();
    tile.group.removeFromParent();
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    if (this.last) this.sync(this.last.s, this.last.focus);
  }

  private static text(entry: BucketEntry): string {
    return entryText(entry.label ?? String(entry.key), entry.value);
  }

  sync(structure: Structure, focus: TraceEvent | null): void {
    const s = structure as BucketsState;
    const fresh = this.last?.focus !== focus;
    this.last = { s, focus };
    const mine = focus && focus.id === s.id ? focus : null;
    const theme = this.theme;
    const boost = theme.bloom > 0 ? 1.35 : 1;
    const count = s.buckets.length;
    const at = new THREE.Vector3();
    const x = (bucket: number) => (bucket - (count - 1) / 2) * this.pitch;

    // Bucket headers. Ones beyond the current size shrink away but are kept for scrubbing back.
    // Each is named afresh, since a resize goes back to numbers.
    for (let k = this.heads.length; k < count; k++) {
      const head = this.tile(this.headOuter, this.headInner, 'ap-bucket', at.set(x(k), this.top, 0));
      this.heads.push(head);
      const mesh = new THREE.Mesh(this.quad, new THREE.MeshBasicMaterial());
      mesh.position.z = -0.03;
      this.group.add(mesh);
      this.chains.push({ mesh, length: 0, target: 0 });
    }
    this.heads.forEach((head, k) => {
      const bucket = s.buckets[k];
      setText(head.text, s.labels?.[k] ?? String(k));
      head.targetScale = bucket ? 1 : 0;
      head.target.set(x(Math.min(k, count - 1)), this.top, 0);
      this.chains[k].target = bucket ? bucket.entries.length : 0;
      if (!bucket) return;
      const probing = mine?.op === 'buckets.probe' && mine.bucket === k;
      const color = bucket.state ? theme.states[bucket.state] ?? theme.idleHigh : null;
      if (probing) {
        head.strokeColor.set(theme.focus.inspect).multiplyScalar(boost);
        head.fillColor.set(theme.nodeFill).lerp(new THREE.Color(theme.states.active), 0.45);
        if (fresh) head.pop = 1;
      } else if (color) {
        head.strokeColor.set(color).multiplyScalar(boost);
        head.fillColor.set(theme.nodeFill).lerp(new THREE.Color(color), 0.4);
      } else {
        head.strokeColor.set(theme.idleHigh);
        head.fillColor.set(theme.cell);
      }
      head.text.element.dataset.state = bucket.state ?? '';
    });

    // Entries.
    const live = new Set<number>();
    s.buckets.forEach((bucket, k) => {
      bucket.entries.forEach((entry, i) => {
        live.add(entry.uid);
        at.set(x(k), this.top - HEAD.height / 2 - 0.28 - ENTRY.height / 2 - i * ENTRY.step, 0);
        let tile = this.entries.get(entry.uid);
        if (!tile) {
          tile = this.tile(this.entryOuter, this.entryInner, 'ap-entry', at);
          this.entries.set(entry.uid, tile);
        }
        tile.leaving = false;
        tile.targetScale = 1;
        tile.target.copy(at);
        setText(tile.text, BucketsView.text(entry));
        const touched = mine && mine.bucket === k && mine.i === i;
        if (touched && mine.op === 'buckets.read') {
          tile.strokeColor.set(theme.focus.read).multiplyScalar(boost);
          tile.fillColor.set(theme.nodeFill).lerp(new THREE.Color(theme.focus.read), 0.4);
          if (fresh) tile.pop = 1;
        } else if (touched && mine.op === 'buckets.value') {
          tile.strokeColor.set(theme.focus.write).multiplyScalar(boost);
          tile.fillColor.set(theme.nodeFill).lerp(new THREE.Color(theme.focus.write), 0.4);
          if (fresh) tile.pop = 1;
        } else if (mine?.op === 'buckets.put' && mine.bucket === k && i === bucket.entries.length - 1) {
          tile.strokeColor.set(theme.states.done).multiplyScalar(boost);
          tile.fillColor.set(theme.nodeFill).lerp(new THREE.Color(theme.states.done), 0.35);
        } else {
          // An entry at rest wears the first group colour, a quiet blue that no state uses.
          tile.strokeColor.set(theme.groups[0]);
          tile.fillColor.set(theme.nodeFill).lerp(new THREE.Color(theme.groups[0]), 0.16);
        }
      });
    });
    for (const [uid, tile] of this.entries) {
      if (!live.has(uid)) {
        tile.leaving = true;
        tile.targetScale = 0;
      }
    }
    for (const chain of this.chains) chain.mesh.material.color.set(theme.name === 'stage' ? theme.idleHigh : theme.idleLow);
  }

  private move(tile: Tile, dt: number, rate: number): void {
    const lambda = 9 * rate;
    tile.group.position.x = damp(tile.group.position.x, tile.target.x, 7 * rate, dt);
    tile.group.position.y = damp(tile.group.position.y, tile.target.y, 7 * rate, dt);
    tile.scale = damp(tile.scale, tile.targetScale, lambda, dt);
    tile.pop = damp(tile.pop, 0, 5 * Math.min(rate, 4), dt);
    tile.group.scale.setScalar(Math.max(0.001, tile.scale + tile.pop * 0.16));
    dampColor(tile.stroke.material.color, tile.strokeColor, lambda, dt);
    dampColor(tile.fill.material.color, tile.fillColor, lambda, dt);
    tile.text.element.style.opacity = tile.scale < 0.5 ? '0' : '';
  }

  update(dt: number, rate: number): void {
    this.heads.forEach((head, k) => {
      this.move(head, dt, rate);
      // The line a chain hangs from: from the header down to the middle of its last entry.
      const chain = this.chains[k];
      chain.length = damp(chain.length, chain.target, 9 * rate, dt);
      const drop = chain.length > 0.02 ? 0.28 + (chain.length - 0.5) * ENTRY.step : 0;
      chain.mesh.visible = drop > 0.01 && head.scale > 0.5;
      chain.mesh.scale.set(0.07, Math.max(0.001, drop), 1);
      chain.mesh.position.set(head.group.position.x, head.group.position.y - HEAD.height / 2 - drop / 2, -0.03);
    });
    for (const [uid, tile] of this.entries) {
      this.move(tile, dt, rate);
      if (tile.leaving && tile.scale < 0.03) {
        this.discard(tile);
        this.entries.delete(uid);
      }
    }
  }

  dispose(): void {
    for (const head of this.heads) this.discard(head);
    for (const tile of this.entries.values()) this.discard(tile);
    for (const chain of this.chains) chain.mesh.material.dispose();
    this.entries.clear();
    this.headOuter.dispose();
    this.headInner.dispose();
    this.entryOuter.dispose();
    this.entryInner.dispose();
    this.quad.dispose();
  }
}
