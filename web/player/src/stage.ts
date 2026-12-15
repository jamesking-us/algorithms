// The WebGL stage: one renderer, camera and post-processing chain shared by every scene.

import * as THREE from 'three';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';
import { CSS2DRenderer } from 'three/addons/renderers/CSS2DRenderer.js';

import type { State, Structure } from './model';
import type { Theme } from './theme';
import type { TraceEvent } from './trace';

/** One structure drawn on the stage. */
export interface SceneView {
  readonly group: THREE.Group;
  /** World-space width and height the view needs. */
  size(): { width: number; height: number };
  /** Set animation targets from the structure's state. `focus` is the event being shown. */
  sync(structure: Structure, focus: TraceEvent | null, state: State): void;
  /** Move towards the targets. `rate` scales animation speed; Infinity snaps. */
  update(dt: number, rate: number): void;
  setTheme(theme: Theme): void;
  dispose(): void;
}

/** Exponential approach to a target, frame-rate independent. */
export function damp(current: number, target: number, lambda: number, dt: number): number {
  if (!Number.isFinite(lambda)) return target;
  return target + (current - target) * Math.exp(-lambda * dt);
}

export function dampColor(current: THREE.Color, target: THREE.Color, lambda: number, dt: number): void {
  if (!Number.isFinite(lambda)) current.copy(target);
  else current.lerp(target, 1 - Math.exp(-lambda * dt));
}

const FOV = 20;
const ELEVATION = THREE.MathUtils.degToRad(9);
const VIEW_GAP = 1.2;

const BACKDROP_VERTEX = /* glsl */ `
  varying vec2 vUv;
  void main() {
    vUv = uv;
    gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
  }
`;

const BACKDROP_FRAGMENT = /* glsl */ `
  uniform vec3 uCenter;
  uniform vec3 uEdge;
  uniform vec3 uGrid;
  uniform float uAspect;
  varying vec2 vUv;
  void main() {
    vec2 p = (vUv - 0.5) * vec2(uAspect, 1.0);
    float falloff = smoothstep(0.0, 0.95, length(p));
    vec3 color = mix(uCenter, uEdge, falloff);
    vec2 cell = abs(fract(p * 14.0) - 0.5);
    float line = 1.0 - smoothstep(0.0, 0.012, min(cell.x, cell.y));
    color = mix(color, uGrid, line * 0.55 * (1.0 - falloff));
    gl_FragColor = vec4(color, 1.0);
    #include <colorspace_fragment>
  }
`;

interface Arrangement {
  width: number;
  height: number;
  columns: number;
  positions: { x: number; y: number }[];
}

/** Every way of writing n as an ordered sum: [3], [1, 2], [2, 1], [1, 1, 1] for n = 3. */
export function splits(n: number): number[][] {
  if (n <= 0) return [];
  const out: number[][] = [[n]];
  for (let first = 1; first < n; first++) for (const rest of splits(n - first)) out.push([first, ...rest]);
  return out;
}

/** Stack the views in columns holding `split[k]` views each, with every column centred vertically. */
export function arrange(sizes: { width: number; height: number }[], split: number[]): Arrangement {
  const columns: { width: number; height: number; from: number; count: number }[] = [];
  let from = 0;
  for (const count of split) {
    const mine = sizes.slice(from, from + count);
    columns.push({
      width: Math.max(...mine.map((s) => s.width)),
      height: mine.reduce((sum, s) => sum + s.height, 0) + VIEW_GAP * (count - 1),
      from,
      count,
    });
    from += count;
  }
  const width = Math.max(1, columns.reduce((sum, c) => sum + c.width, 0) + VIEW_GAP * Math.max(0, columns.length - 1));
  const height = Math.max(1, ...columns.map((c) => c.height));
  const positions: { x: number; y: number }[] = [];
  let left = -width / 2;
  for (const column of columns) {
    let top = column.height / 2;
    for (let k = column.from; k < column.from + column.count; k++) {
      positions.push({ x: left + column.width / 2, y: top - sizes[k].height / 2 });
      top -= sizes[k].height + VIEW_GAP;
    }
    left += column.width + VIEW_GAP;
  }
  return { width, height, columns: columns.length, positions };
}

export class Stage {
  readonly renderer: THREE.WebGLRenderer;
  readonly scene = new THREE.Scene();
  readonly camera = new THREE.PerspectiveCamera(FOV, 16 / 9, 0.1, 2000);
  private readonly labels = new CSS2DRenderer();
  private readonly composer: EffectComposer;
  private readonly bloom: UnrealBloomPass;
  private readonly backdrop: THREE.Mesh<THREE.PlaneGeometry, THREE.ShaderMaterial>;
  private readonly observer: ResizeObserver;
  private views: SceneView[] = [];
  private distance = 30;
  private parallax = new THREE.Vector2();
  private parallaxTarget = new THREE.Vector2();
  private theme: Theme;
  /** Pixels at the top of the stage that something else is drawn over, such as the key to the colours. */
  headroom: () => number = () => 0;

  constructor(private readonly host: HTMLElement, theme: Theme) {
    this.theme = theme;
    this.renderer = new THREE.WebGLRenderer({ antialias: true, powerPreference: 'high-performance' });
    this.renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
    host.appendChild(this.renderer.domElement);

    this.labels.domElement.className = 'ap-labels';
    // The picture is described in words beside the stage; the drawing itself is one image to a screen reader.
    this.labels.domElement.setAttribute('aria-hidden', 'true');
    this.renderer.domElement.setAttribute('role', 'img');
    this.renderer.domElement.setAttribute('aria-label', 'Animation of the current step. A description in words follows.');
    host.appendChild(this.labels.domElement);

    this.scene.add(this.camera);
    this.scene.add(new THREE.HemisphereLight(0xffffff, 0x8899bb, 1.5));
    const key = new THREE.DirectionalLight(0xffffff, 1.9);
    key.position.set(-6, 14, 12);
    this.scene.add(key);
    const rim = new THREE.DirectionalLight(0x88aaff, 0.6);
    rim.position.set(10, 4, -8);
    this.scene.add(rim);

    this.backdrop = new THREE.Mesh(
      new THREE.PlaneGeometry(1, 1),
      new THREE.ShaderMaterial({
        vertexShader: BACKDROP_VERTEX,
        fragmentShader: BACKDROP_FRAGMENT,
        depthTest: false,
        depthWrite: false,
        uniforms: {
          uCenter: { value: new THREE.Color() },
          uEdge: { value: new THREE.Color() },
          uGrid: { value: new THREE.Color() },
          uAspect: { value: 1 },
        },
      }),
    );
    this.backdrop.renderOrder = -1000;
    this.backdrop.frustumCulled = false;
    this.camera.add(this.backdrop);

    const target = new THREE.WebGLRenderTarget(1, 1, { type: THREE.HalfFloatType, samples: 4 });
    this.composer = new EffectComposer(this.renderer, target);
    this.composer.addPass(new RenderPass(this.scene, this.camera));
    this.bloom = new UnrealBloomPass(new THREE.Vector2(1, 1), 0.5, 0.7, 0.82);
    this.composer.addPass(this.bloom);
    this.composer.addPass(new OutputPass());

    host.addEventListener('pointermove', (event) => {
      const box = host.getBoundingClientRect();
      this.parallaxTarget.set(
        ((event.clientX - box.left) / box.width - 0.5) * 2,
        ((event.clientY - box.top) / box.height - 0.5) * 2,
      );
    });
    host.addEventListener('pointerleave', () => this.parallaxTarget.set(0, 0));

    this.observer = new ResizeObserver(() => this.resize());
    this.observer.observe(host);
    this.setTheme(theme);
    this.resize();
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    const uniforms = this.backdrop.material.uniforms;
    uniforms.uCenter.value.set(theme.background);
    uniforms.uEdge.value.set(theme.backgroundEdge);
    uniforms.uGrid.value.set(theme.grid);
    this.bloom.enabled = theme.bloom > 0;
    this.bloom.strength = theme.bloom;
    for (const view of this.views) view.setTheme(theme);
  }

  /** Replace the views on stage. They are laid out in the order given. */
  setViews(views: SceneView[]): void {
    for (const view of this.views) {
      this.scene.remove(view.group);
      view.dispose();
    }
    this.views = views;
    for (const view of views) {
      view.setTheme(this.theme);
      this.scene.add(view.group);
    }
    this.layout();
  }

  /**
   * Put the views in one column or in several side by side, whichever lets them be drawn
   * larger in the space there is, and move the camera back until everything fits.
   */
  layout(): void {
    const sizes = this.views.map((view) => view.size());
    const half = Math.tan(THREE.MathUtils.degToRad(FOV / 2));
    const aspect = this.camera.aspect;
    // The strip under the key is left clear: the views fit in what is below it and are centred there.
    const covered = Math.min(0.3, Math.max(0, this.headroom()) / Math.max(1, this.host.clientHeight));
    const distanceFor = (box: { width: number; height: number }) =>
      Math.max(box.height / 2 / half / (1 - covered), box.width / 2 / (half * aspect));

    // Try every way of cutting the views, in order, into side-by-side columns.
    let best = arrange(sizes, sizes.length ? [sizes.length] : []);
    let bestDistance = distanceFor(best);
    for (const split of splits(sizes.length)) {
      if (split.length === 1) continue;
      const candidate = arrange(sizes, split);
      // More columns have to be clearly better: one column reads top to bottom, in the order things were made.
      if (distanceFor(candidate) < bestDistance * (best.columns === 1 ? 0.85 : 1)) {
        best = candidate;
        bestDistance = distanceFor(candidate);
      }
    }
    this.distance = Math.max(1, bestDistance) * 1.06;
    const drop = this.distance * half * covered;
    this.views.forEach((view, k) => view.group.position.set(best.positions[k].x, best.positions[k].y - drop, 0));

    // The backdrop sits far behind everything and always fills the view.
    const far = this.distance * 3 + 50;
    this.backdrop.position.set(0, 0, -far);
    this.backdrop.scale.set(2 * far * half * aspect * 1.2, 2 * far * half * 1.2, 1);
    this.backdrop.material.uniforms.uAspect.value = aspect;
    this.camera.far = far * 2;
    this.camera.updateProjectionMatrix();
  }

  /** Pixels per world unit at the plane the structures sit on. */
  get pixelsPerUnit(): number {
    const half = Math.tan(THREE.MathUtils.degToRad(FOV / 2));
    return this.host.clientHeight / (2 * this.distance * half);
  }

  private resize(): void {
    const width = Math.max(1, this.host.clientWidth);
    const height = Math.max(1, this.host.clientHeight);
    this.renderer.setSize(width, height);
    this.composer.setSize(width, height);
    this.labels.setSize(width, height);
    this.camera.aspect = width / height;
    this.layout();
  }

  render(dt: number, rate: number): void {
    for (const view of this.views) view.update(dt, rate);

    this.parallax.x = damp(this.parallax.x, this.parallaxTarget.x, 4, dt);
    this.parallax.y = damp(this.parallax.y, this.parallaxTarget.y, 4, dt);
    const yaw = this.parallax.x * 0.07;
    const pitch = ELEVATION + this.parallax.y * 0.04;
    this.camera.position.set(
      this.distance * Math.sin(yaw) * Math.cos(pitch),
      this.distance * Math.sin(pitch),
      this.distance * Math.cos(yaw) * Math.cos(pitch),
    );
    this.camera.lookAt(0, 0, 0);

    this.labels.domElement.style.setProperty('--u', String(this.pixelsPerUnit));
    this.composer.render(dt);
    this.labels.render(this.scene, this.camera);
  }

  dispose(): void {
    this.observer.disconnect();
    this.setViews([]);
    this.renderer.dispose();
    this.renderer.domElement.remove();
    this.labels.domElement.remove();
  }
}
