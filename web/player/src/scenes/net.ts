// A layered neural network: neurons in columns, a line for every weight, and pulses that
// run along the lines when signals go forward or errors come back.

import * as THREE from 'three';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import type { NetState, Structure } from '../model';
import { damp, dampColor, type SceneView } from '../stage';
import type { Theme } from '../theme';
import type { TraceEvent } from '../trace';
import { label, removeLabel, setText } from './labels';

const COLUMN = 5.8;
const ROW = 2.5;
const RADIUS = 0.68;
const POSITIVE = '#56B4E9';
const NEGATIVE = '#E69F00';
/** Pixels between neurons in a column below which the biases are left out. */
const CROWDED = 30;
/** The colour key under the network, one clause per line when it is wider than the network. */
const KEY = ['blue: positive weight', 'orange: negative weight', 'thicker: stronger'];
/** World units from the layer titles down to the colour key when there is room. */
const KEY_GAP = 0.6;
/** The `.ap-tick` font size in pixels, as player.css sets it, and a rough width of its letters. */
const tickPixels = (unit: number): number => Math.min(15, Math.max(8, unit * 0.3));
const TICK_CHAR = 0.52;
const TICK_LINE = 1.25;

interface Neuron {
  layer: number;
  index: number;
  at: THREE.Vector3;
  ball: THREE.Mesh<THREE.SphereGeometry, THREE.MeshStandardMaterial>;
  rim: THREE.Mesh<THREE.TorusGeometry, THREE.MeshBasicMaterial>;
  value: CSS2DObject;
  bias: CSS2DObject | null;
  error: CSS2DObject;
  color: THREE.Color;
  rimColor: THREE.Color;
  rimScale: number;
  targetRimScale: number;
  pop: number;
}

interface Wire {
  layer: number;
  to: number;
  from: number;
  line: THREE.Mesh<THREE.PlaneGeometry, THREE.MeshBasicMaterial>;
  pulse: THREE.Mesh<THREE.SphereGeometry, THREE.MeshBasicMaterial>;
  length: number;
  color: THREE.Color;
  width: number;
  targetWidth: number;
  opacity: number;
  targetOpacity: number;
  flash: number;
  /** Progress of the pulse along the wire, or -1 when there is none. */
  progress: number;
  backward: boolean;
}

function signed(value: number): string {
  const text = Math.abs(value) >= 10 ? value.toFixed(1) : value.toFixed(2);
  return text.replace('-', '−');
}

export class NetView implements SceneView {
  readonly group = new THREE.Group();
  private readonly layers: number[];
  private readonly extent: { weight: number; error: number };
  private readonly sphere = new THREE.SphereGeometry(RADIUS, 32, 20);
  private readonly ring = new THREE.TorusGeometry(RADIUS + 0.08, 0.045, 8, 48);
  private readonly dot = new THREE.SphereGeometry(0.13, 12, 8);
  private readonly quad = new THREE.PlaneGeometry(1, 1);
  private readonly neurons: Neuron[][] = [];
  private readonly wires: Wire[] = [];
  private readonly captions: CSS2DObject[] = [];
  private theme!: Theme;
  private last: { s: NetState; focus: TraceEvent | null } | null = null;
  private crowded = false;
  private unit = 0;
  private key!: CSS2DObject;
  private bottom = 0;

  /** `final` is the network at the end of the trace; its largest weights fix the line widths. */
  constructor(final: NetState) {
    this.layers = [...final.layers];
    this.extent = { weight: final.extent.weight || 1, error: final.extent.error || 1 };
    const count = this.layers.length;
    const bottom = -this.size().height / 2 + 1;

    this.layers.forEach((n, l) => {
      const column: Neuron[] = [];
      for (let j = 0; j < n; j++) {
        const at = new THREE.Vector3((l - (count - 1) / 2) * COLUMN, ((n - 1) / 2 - j) * ROW + 0.5, 0);
        const ball = new THREE.Mesh(this.sphere, new THREE.MeshStandardMaterial({ roughness: 0.4, metalness: 0.05 }));
        ball.position.copy(at);
        const rim = new THREE.Mesh(this.ring, new THREE.MeshBasicMaterial());
        rim.position.copy(at);
        const value = label('ap-neuron');
        value.position.set(at.x, at.y, RADIUS + 0.05);
        const error = label('ap-delta');
        error.position.set(at.x, at.y + RADIUS + 0.28, 0);
        let bias: CSS2DObject | null = null;
        if (l > 0) {
          bias = label('ap-bias');
          bias.position.set(at.x, at.y - RADIUS - 0.28, 0);
          this.group.add(bias);
        }
        this.group.add(ball, rim, value, error);
        column.push({
          layer: l, index: j, at, ball, rim, value, bias, error,
          color: new THREE.Color(), rimColor: new THREE.Color(), rimScale: 1, targetRimScale: 1, pop: 0,
        });

        const name = l === 0 ? final.inputs?.[j] : l === count - 1 ? final.outputs?.[j] : undefined;
        if (name) {
          const tag = label(l === 0 ? 'ap-axis ap-end' : 'ap-axis ap-start', name);
          tag.position.set(at.x + (l === 0 ? -1 : 1) * (RADIUS + 0.35), at.y, 0);
          this.group.add(tag);
          this.captions.push(tag);
        }
      }
      this.neurons.push(column);

      const title = label('ap-tick', l === 0 ? 'inputs' : l === count - 1 ? (n === 1 ? 'output' : 'outputs') : count === 3 ? 'hidden layer' : `hidden ${l}`);
      title.position.set((l - (count - 1) / 2) * COLUMN, bottom, 0);
      this.group.add(title);
      this.captions.push(title);
    });

    for (let l = 1; l < count; l++) {
      for (const to of this.neurons[l]) {
        for (const from of this.neurons[l - 1]) {
          const line = new THREE.Mesh(this.quad, new THREE.MeshBasicMaterial({ transparent: true, depthWrite: false }));
          const delta = to.at.clone().sub(from.at);
          line.position.copy(from.at).addScaledVector(delta, 0.5).setZ(-0.2);
          line.rotation.z = Math.atan2(delta.y, delta.x);
          const pulse = new THREE.Mesh(this.dot, new THREE.MeshBasicMaterial());
          pulse.visible = false;
          this.group.add(line, pulse);
          this.wires.push({
            layer: l, to: to.index, from: from.index, line, pulse, length: delta.length(),
            color: new THREE.Color(), width: 0.03, targetWidth: 0.03, opacity: 0.3, targetOpacity: 0.3,
            flash: 0, progress: -1, backward: false,
          });
        }
      }
    }

    const key = label('ap-tick', KEY.join(' · '));
    key.position.set(0, bottom - KEY_GAP, 0);
    this.group.add(key);
    this.captions.push(key);
    this.key = key;
    this.bottom = bottom;
  }

  /**
   * On a stage shared with other views a tall network can be drawn small. Labels keep a smallest
   * font size, so then the biases under the neurons would run into the next neuron and are left
   * out, and the colour key, wider than the network, takes one line per clause and moves down
   * clear of the layer titles.
   */
  setDensity(unit: number): void {
    if (Math.abs(unit - this.unit) <= this.unit * 0.01) return;
    this.unit = unit;
    const crowded = unit * ROW < CROWDED;
    if (crowded !== this.crowded) {
      this.crowded = crowded;
      for (const column of this.neurons) for (const neuron of column) neuron.bias?.element.classList.toggle('ap-hidden', crowded);
    }
    const font = tickPixels(unit);
    const whole = KEY.join(' · ');
    const stacked = whole.length * TICK_CHAR * font > this.size().width * unit;
    const lines = stacked ? KEY.length : 1;
    this.key.element.textContent = stacked ? KEY.join('\n') : whole;
    this.key.element.style.whiteSpace = stacked ? 'pre' : '';
    this.key.element.style.textAlign = stacked ? 'center' : '';
    // From the layer titles' middle to the key's middle: half a title, a little air, half the key.
    const drop = Math.max(KEY_GAP, (font * TICK_LINE * (1 + lines)) / 2 / unit);
    this.key.position.setY(this.bottom - drop);
    // A network this small has lines too thin to tell apart by colour, and its key would lie on the view below.
    const under = drop + (font * TICK_LINE * lines) / 2 / unit;
    this.key.element.classList.toggle('ap-hidden', stacked && this.bottom - under < -this.size().height / 2 - 0.8);
  }

  size(): { width: number; height: number } {
    return {
      width: (this.layers.length - 1) * COLUMN + 5.4,
      height: Math.max(3, ...this.layers) * ROW + 2.6,
    };
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    if (this.last) this.sync(this.last.s, this.last.focus);
  }

  sync(structure: Structure, focus: TraceEvent | null): void {
    const s = structure as NetState;
    const fresh = this.last?.focus !== focus;
    this.last = { s, focus };
    const theme = this.theme;
    const mine = focus && focus.id === s.id ? focus : null;
    const positive = new THREE.Color(POSITIVE);
    const negative = new THREE.Color(NEGATIVE);

    for (const column of this.neurons) {
      for (const neuron of column) {
        const activation = s.activations[neuron.layer]?.[neuron.index];
        const error = s.errors[neuron.layer]?.[neuron.index];
        neuron.color.set(theme.nodeFill);
        if (activation !== undefined) {
          neuron.color.lerp(activation >= 0 ? positive : negative, Math.min(1, Math.abs(activation)) * 0.9);
        }
        setText(neuron.value, activation === undefined ? '' : signed(activation));
        neuron.value.element.dataset.strong = activation !== undefined && Math.abs(activation) > 0.55 ? 'true' : 'false';

        if (error !== undefined) {
          neuron.rimColor.set(theme.states.pivot);
          neuron.targetRimScale = 1.08 + 0.22 * Math.min(1, Math.abs(error) / this.extent.error);
          setText(neuron.error, `error ${signed(error)}`);
        } else {
          neuron.rimColor.set(activation === undefined ? theme.idleLow : theme.idleHigh);
          neuron.targetRimScale = 1;
          setText(neuron.error, '');
        }
        const bias = s.biases[neuron.layer]?.[neuron.index];
        if (neuron.bias) setText(neuron.bias, bias === undefined ? '' : `bias ${signed(bias)}`);

        if (mine && fresh && mine.layer === neuron.layer && (mine.op === 'net.activate' || mine.op === 'net.error')) {
          neuron.pop = 1;
        }
      }
    }

    const last = this.layers.length - 1;
    for (const wire of this.wires) {
      const weight = s.weights[wire.layer]?.[wire.to]?.[wire.from];
      if (weight === undefined) {
        wire.color.set(theme.edge);
        wire.targetWidth = 0.025;
        wire.targetOpacity = 0.5;
      } else {
        const strength = Math.min(1, Math.abs(weight) / this.extent.weight);
        wire.color.copy(weight >= 0 ? positive : negative);
        wire.targetWidth = 0.025 + 0.2 * strength;
        wire.targetOpacity = 0.22 + 0.68 * strength;
      }
      if (mine && fresh) {
        if (mine.op === 'net.weights' && mine.layer === wire.layer) {
          wire.flash = 1;
        } else if (mine.op === 'net.activate' && mine.layer === wire.layer) {
          wire.progress = 0;
          wire.backward = false;
          wire.pulse.material.color.set(theme.name === 'stage' ? '#ffffff' : '#1d2b4f');
        } else if (mine.op === 'net.error' && mine.layer === wire.layer - 1 && wire.layer <= last && mine.layer > 0) {
          wire.progress = 0;
          wire.backward = true;
          wire.pulse.material.color.set(theme.states.pivot);
        }
      }
      if (!mine || (mine.op !== 'net.activate' && mine.op !== 'net.error')) wire.progress = -1;
    }
  }

  update(dt: number, rate: number): void {
    const lambda = 10 * rate;
    for (const column of this.neurons) {
      for (const neuron of column) {
        dampColor(neuron.ball.material.color, neuron.color, lambda, dt);
        dampColor(neuron.rim.material.color, neuron.rimColor, lambda, dt);
        neuron.rimScale = damp(neuron.rimScale, neuron.targetRimScale, lambda, dt);
        neuron.pop = damp(neuron.pop, 0, 5 * Math.min(rate, 4), dt);
        neuron.ball.scale.setScalar(1 + neuron.pop * 0.12);
        neuron.rim.scale.setScalar(neuron.rimScale + neuron.pop * 0.12);
        neuron.ball.material.emissive.copy(neuron.ball.material.color);
        neuron.ball.material.emissiveIntensity = 0.25 + neuron.pop * 0.4;
      }
    }

    for (const wire of this.wires) {
      wire.width = damp(wire.width, wire.targetWidth, lambda, dt);
      wire.opacity = damp(wire.opacity, wire.targetOpacity, lambda, dt);
      wire.flash = damp(wire.flash, 0, 4 * Math.min(rate, 4), dt);
      dampColor(wire.line.material.color, wire.color, lambda, dt);
      wire.line.scale.set(wire.length, wire.width + wire.flash * 0.1, 1);
      wire.line.material.opacity = Math.min(1, wire.opacity + wire.flash * 0.5);

      if (wire.progress >= 0 && Number.isFinite(rate)) {
        wire.progress += dt * 2.4 * rate;
        if (wire.progress >= 1) wire.progress = -1;
      } else {
        wire.progress = -1;
      }
      wire.pulse.visible = wire.progress >= 0;
      if (wire.pulse.visible) {
        const from = this.neurons[wire.layer - 1][wire.from].at;
        const to = this.neurons[wire.layer][wire.to].at;
        const t = wire.backward ? 1 - wire.progress : wire.progress;
        wire.pulse.position.lerpVectors(from, to, t).setZ(0.05);
      }
    }
  }

  dispose(): void {
    for (const column of this.neurons) {
      for (const neuron of column) {
        neuron.ball.material.dispose();
        neuron.rim.material.dispose();
        removeLabel(neuron.value);
        removeLabel(neuron.error);
        if (neuron.bias) removeLabel(neuron.bias);
      }
    }
    for (const wire of this.wires) {
      wire.line.material.dispose();
      wire.pulse.material.dispose();
    }
    for (const caption of this.captions) removeLabel(caption);
    this.sphere.dispose();
    this.ring.dispose();
    this.dot.dispose();
    this.quad.dispose();
  }
}
