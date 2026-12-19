// The Tower of Hanoi: pegs on a base, and discs that lift off one peg, travel across and
// drop onto another.

import * as THREE from 'three';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import type { Structure } from '../model';
import type { PegsState } from '../pegs';
import { type SceneView } from '../stage';
import type { Theme } from '../theme';
import type { TraceEvent } from '../trace';
import { label, removeLabel } from './labels';

const LARGEST = 2.0; // radius of the largest disc
const SMALLEST = 0.62;
const PEG_RADIUS = 0.13;
const BASE = 0.3;
const FLIGHT = 0.5; // seconds a move takes at 1x

interface Disc {
  mesh: THREE.Mesh<THREE.CylinderGeometry, THREE.MeshStandardMaterial>;
  text: CSS2DObject;
  radius: number;
  /** Where the flight began, where it ends, and how far along it is (0 to 1). */
  from: THREE.Vector2;
  to: THREE.Vector2;
  progress: number;
  placed: boolean;
  glow: number;
}

const ease = (t: number): number => t * t * (3 - 2 * t);

export class PegsView implements SceneView {
  readonly group = new THREE.Group();
  private readonly discs = new Map<number, Disc>();
  private readonly pegs: THREE.Mesh<THREE.CylinderGeometry, THREE.MeshStandardMaterial>[] = [];
  private readonly names: CSS2DObject[] = [];
  private readonly base: THREE.Mesh<THREE.BoxGeometry, THREE.MeshStandardMaterial>;
  private readonly cylinder = new THREE.CylinderGeometry(1, 1, 1, 48);
  private readonly box = new THREE.BoxGeometry(1, 1, 1);
  private readonly count: number;
  private readonly n: number;
  private readonly thickness: number;
  private readonly spacing: number;
  private readonly pegHeight: number;
  private theme!: Theme;
  private last: { s: PegsState; focus: TraceEvent | null } | null = null;

  constructor(final: PegsState) {
    this.count = final.names.length;
    this.n = Math.max(1, final.discs);
    this.thickness = Math.min(0.62, 4.4 / this.n);
    this.spacing = 2 * LARGEST + 0.7;
    this.pegHeight = this.n * this.thickness + 0.9;

    this.base = new THREE.Mesh(this.box, new THREE.MeshStandardMaterial({ roughness: 0.6 }));
    this.base.scale.set(this.count * this.spacing + 0.4, BASE, 2 * LARGEST + 0.8);
    this.base.position.set(0, this.floor - BASE / 2, 0);
    this.group.add(this.base);
    final.names.forEach((name, k) => {
      const peg = new THREE.Mesh(this.cylinder, new THREE.MeshStandardMaterial({ roughness: 0.4 }));
      peg.scale.set(PEG_RADIUS, this.pegHeight, PEG_RADIUS);
      peg.position.set(this.pegX(k), this.floor + this.pegHeight / 2, 0);
      const text = label('ap-peg', name);
      text.position.set(this.pegX(k), this.floor - BASE - 0.55, LARGEST);
      this.group.add(peg, text);
      this.pegs.push(peg);
      this.names.push(text);
    });
  }

  readable(): number {
    return 22;
  }

  size(): { width: number; height: number } {
    return { width: this.count * this.spacing + 1.2, height: this.pegHeight + this.cruise + BASE + 1.6 };
  }

  /** How far above the pegs a disc travels. */
  private get cruise(): number {
    return this.thickness + 0.5;
  }

  private get floor(): number {
    return -(this.pegHeight + this.cruise + BASE + 1.6) / 2 + BASE + 1.1;
  }

  private pegX(k: number): number {
    return (k - (this.count - 1) / 2) * this.spacing;
  }

  private radius(size: number): number {
    return this.n === 1 ? LARGEST : SMALLEST + ((size - 1) / (this.n - 1)) * (LARGEST - SMALLEST);
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    this.base.material.color.set(theme.idleLow);
    for (const peg of this.pegs) peg.material.color.set(theme.idleHigh);
    for (const [size, disc] of this.discs) disc.mesh.material.color.set(this.color(size));
    if (this.last) this.sync(this.last.s, this.last.focus);
  }

  private color(size: number): string {
    return this.theme.groups[(size - 1) % this.theme.groups.length];
  }

  sync(structure: Structure, focus: TraceEvent | null): void {
    const s = structure as PegsState;
    this.last = { s, focus };
    const moved = focus && focus.id === s.id && focus.op === 'pegs.move' ? s.pegs[focus.to]?.[s.pegs[focus.to].length - 1] : undefined;
    s.pegs.forEach((peg, k) => {
      peg.forEach((size, level) => {
        let disc = this.discs.get(size);
        if (!disc) {
          disc = this.createDisc(size);
          this.discs.set(size, disc);
        }
        const x = this.pegX(k);
        const y = this.floor + (level + 0.5) * this.thickness;
        if (!disc.placed) {
          disc.from.set(x, y);
          disc.to.set(x, y);
          disc.progress = 1;
          disc.placed = true;
        } else if (disc.to.x !== x || disc.to.y !== y) {
          // Start a new flight from wherever the disc is now.
          disc.from.copy(this.position(disc));
          disc.to.set(x, y);
          disc.progress = 0;
        }
        disc.glow = size === moved ? 0.55 : 0.08;
      });
    });
  }

  private createDisc(size: number): Disc {
    const radius = this.radius(size);
    const mesh = new THREE.Mesh(this.cylinder, new THREE.MeshStandardMaterial({ roughness: 0.35, metalness: 0.05 }));
    mesh.scale.set(radius, this.thickness * 0.9, radius);
    mesh.material.color.set(this.color(size));
    const text = label('ap-disc', String(size));
    this.group.add(mesh, text);
    return { mesh, text, radius, from: new THREE.Vector2(), to: new THREE.Vector2(), progress: 1, placed: false, glow: 0 };
  }

  /** Where a disc is on its flight: straight up off its peg, across above the pegs, straight down. */
  private position(disc: Disc, out = new THREE.Vector2()): THREE.Vector2 {
    const { from, to, progress } = disc;
    if (progress >= 1 || from.x === to.x) return out.set(to.x, from.y + (to.y - from.y) * ease(Math.min(1, progress)));
    const top = this.floor + this.pegHeight + this.cruise - this.thickness / 2;
    const [up, across, down] = [top - from.y, Math.abs(to.x - from.x), top - to.y];
    const travelled = ease(progress) * (up + across + down);
    if (travelled < up) return out.set(from.x, from.y + travelled);
    if (travelled < up + across) return out.set(from.x + Math.sign(to.x - from.x) * (travelled - up), top);
    return out.set(to.x, top - (travelled - up - across));
  }

  update(dt: number, rate: number): void {
    const at = new THREE.Vector2();
    for (const disc of this.discs.values()) {
      disc.progress = Number.isFinite(rate) ? Math.min(1, disc.progress + (dt * rate) / FLIGHT) : 1;
      this.position(disc, at);
      disc.mesh.position.set(at.x, at.y, 0);
      disc.mesh.material.emissive.copy(disc.mesh.material.color);
      disc.mesh.material.emissiveIntensity = disc.glow;
      disc.text.position.set(at.x, at.y, disc.radius);
    }
  }

  dispose(): void {
    for (const disc of this.discs.values()) {
      disc.mesh.material.dispose();
      removeLabel(disc.text);
    }
    for (const peg of this.pegs) peg.material.dispose();
    for (const name of this.names) removeLabel(name);
    this.base.material.dispose();
    this.cylinder.dispose();
    this.box.dispose();
  }
}
