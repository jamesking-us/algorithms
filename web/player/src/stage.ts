// The WebGL stage: one renderer, camera and post-processing chain shared by every scene.

import * as THREE from 'three';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';
import { CSS2DObject, CSS2DRenderer } from 'three/addons/renderers/CSS2DRenderer.js';

import { declutter, wayOf, type Piece, type Shift } from './declutter';
import { arrange, balance, MARGIN, VIEW_GAP } from './layout';
import type { State, Structure } from './model';
import type { Theme } from './theme';
import type { TraceEvent } from './trace';

/** One structure drawn on the stage. */
export interface SceneView {
  readonly group: THREE.Group;
  /** World-space width and height the view needs. */
  size(): { width: number; height: number };
  /**
   * Pixels per world unit at which the view's text is comfortable to read. On a stage shared
   * with other views it is drawn at least this large when there is room.
   */
  readable?(): number;
  /**
   * How readily the view gives up its readable density when the stage is too small for every
   * view to have it: 1 for a picture, less for a table or a string, whose small print goes first.
   */
  yields?(): number;
  /**
   * Told, each frame, the pixels per world unit the view is drawn at, for a view that keeps its
   * text apart by a distance in pixels. It should do nothing when the number has not changed.
   */
  setDensity?(unit: number): void;
  /**
   * Told the pixels per world unit the view will be drawn at and how many times its own width there
   * is room for, returns how many times wider it draws itself, for a view whose text needs that.
   */
  stretch?(unit: number, most: number): number;
  /** How many times wider `stretch` would make it at that density if there were room, asked while the views are arranged. */
  wants?(unit: number): number;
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
/** How far above the stage the camera looks down from. A view that must not look skewed can lean back by as much. */
export const ELEVATION = THREE.MathUtils.degToRad(9);
/** Readable density for a view that does not give its own: about what bars and graphs need. */
const DEFAULT_READABLE = 28;

/** How much taller than wide a stage may get on a narrow screen. The rule is in player.css. */
const TALL = 1.3;
/** Seconds between two looks at which labels lie on one another, while things are moving. */
const REARRANGE = 0.1;
/** The renderer's own words for where a label is: its centring in per cent, then its place in pixels. */
const PLACED = /^translate\((-?[\d.e-]+)%, (-?[\d.e-]+)%\) translate\((-?[\d.e-]+)px, (-?[\d.e-]+)px\)/;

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
  /** Each view's scale and readable density, as the last layout chose them. */
  private scales: number[] = [];
  private needs: number[] = [];
  private yields: number[] = [];
  /** The --u last written on each label, so that a label is restyled only when its size changes. */
  private readonly written = new WeakMap<HTMLElement, string>();
  private distance = 30;
  private parallax = new THREE.Vector2();
  private parallaxTarget = new THREE.Vector2();
  private theme: Theme;
  /** The labels' sizes, kept until their text or their type size changes: asking the page for one is slow. */
  private readonly measured = new WeakMap<HTMLElement, { key: string; w: number; h: number }>();
  /** How far each label was moved off its neighbours, and where every label was when that was worked out. */
  private readonly shifts = new WeakMap<HTMLElement, Shift>();
  private arranged = '';
  private sinceArranged = Infinity;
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

  /**
   * Replace the views on stage. They are laid out in the order given. `readable` and `yields` give
   * each view's readable density and how readily it gives it up, for views that do not say themselves.
   */
  setViews(views: SceneView[], readable: (number | undefined)[] = [], yields: (number | undefined)[] = []): void {
    for (const view of this.views) {
      this.scene.remove(view.group);
      view.dispose();
    }
    this.views = views;
    this.needs = views.map((view, k) => view.readable?.() ?? readable[k] ?? DEFAULT_READABLE);
    this.yields = views.map((view, k) => view.yields?.() ?? yields[k] ?? 1);
    for (const view of views) {
      view.setTheme(this.theme);
      this.scene.add(view.group);
    }
    this.layout();
  }

  /**
   * Put the views in one column or in several side by side, give each a scale so that the text
   * in every one of them can be read where the stage allows it (see ./layout.ts), and move the
   * camera back until everything fits. Sizes come from each structure's whole extent, so the
   * layout is decided once for a trace and changes only when the stage is resized.
   */
  layout(): void {
    // This depends on the width alone, so the change of height it makes does not change it back.
    this.host.classList.toggle('ap-tall', this.wantsHeight());
    const sizes = this.views.map((view) => view.size());
    const half = Math.tan(THREE.MathUtils.degToRad(FOV / 2));
    const aspect = this.camera.aspect;
    // The strip under the key is left clear: the views fit in what is below it and are centred there.
    const covered = Math.min(0.3, Math.max(0, this.headroom()) / Math.max(1, this.host.clientHeight));
    const room = { width: Math.max(1, this.host.clientWidth), height: Math.max(1, this.host.clientHeight) * (1 - covered) };
    const plan = balance(sizes, this.needs, room, this.yields, (k, unit) => this.views[k].wants?.(unit) ?? 1);
    this.scales = plan.scales;
    const scaled = sizes.map((size, k) => ({ width: size.width * plan.scales[k], height: size.height * plan.scales[k] }));
    let best = arrange(scaled, plan.columns, VIEW_GAP);
    // Width left over at the sides goes to the views that can spread their text over it.
    const pixels = Math.min(room.width / best.width, room.height / best.height) / MARGIN;
    const spare = Math.max(0, room.width / pixels / MARGIN - best.width) / plan.columns.length;
    let spread = false;
    for (const column of plan.columns) {
      const width = Math.max(...column.map((k) => scaled[k].width)) + spare;
      for (const k of column) {
        const factor = this.views[k].stretch?.(pixels * plan.scales[k], width / scaled[k].width) ?? 1;
        if (factor > 1) [scaled[k].width, spread] = [scaled[k].width * factor, true];
      }
    }
    if (spread) best = arrange(scaled, plan.columns, VIEW_GAP);
    const distance = Math.max(best.height / 2 / half / (1 - covered), best.width / 2 / (half * aspect));
    this.distance = Math.max(1, distance) * MARGIN;
    const drop = this.distance * half * covered;
    this.views.forEach((view, k) => {
      view.group.position.set(best.positions[k].x, best.positions[k].y - drop, 0);
      view.group.scale.setScalar(plan.scales[k]);
    });

    // The backdrop sits far behind everything and always fills the view.
    const far = this.distance * 3 + 50;
    this.backdrop.position.set(0, 0, -far);
    this.backdrop.scale.set(2 * far * half * aspect * 1.2, 2 * far * half * 1.2, 1);
    this.backdrop.material.uniforms.uAspect.value = aspect;
    this.camera.far = far * 2;
    this.camera.updateProjectionMatrix();
  }

  /**
   * Whether a stage as wide as this one would show everything clearly larger if it were taller than
   * it is wide: a phone held upright has height to give, and a wide drawing would not use it.
   */
  private wantsHeight(): boolean {
    // Only a narrow screen's stage has the rule that acts on the answer.
    if (this.views.length === 0 || this.host.clientWidth > 620) return false;
    const sizes = this.views.map((view) => view.size());
    const width = Math.max(1, this.host.clientWidth);
    const density = (height: number) => balance(sizes, this.needs, { width, height }, this.yields).density;
    return density(width * TALL) > density(width) * 1.08;
  }

  /** Pixels per world unit at the plane the structures sit on. */
  get pixelsPerUnit(): number {
    const half = Math.tan(THREE.MathUtils.degToRad(FOV / 2));
    return this.host.clientHeight / (2 * this.distance * half);
  }

  /**
   * Draw at `ratio` device pixels for each CSS pixel, or at the screen's own with null, and take the
   * host's size as it is now. A film is drawn at the size of its frames, whatever the screen is.
   */
  setPixelRatio(ratio: number | null): void {
    const next = ratio ?? Math.min(window.devicePixelRatio, 2);
    this.renderer.setPixelRatio(next);
    this.composer.setPixelRatio(next);
    this.resize();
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

    const unit = this.pixelsPerUnit;
    this.labels.domElement.style.setProperty('--u', String(unit));
    // Text is sized from --u, so a view drawn at a scale of its own gives its labels their own --u.
    this.views.forEach((view, k) => {
      view.setDensity?.(unit * (this.scales[k] ?? 1));
      const own = String(unit * (this.scales[k] ?? 1));
      view.group.traverse((object) => {
        if (!(object instanceof CSS2DObject)) return;
        const element = object.element;
        if (this.written.get(element) === own) return;
        element.style.setProperty('--u', own);
        this.written.set(element, own);
      });
    });
    this.composer.render(dt);
    this.labels.render(this.scene, this.camera);
    this.sinceArranged += dt;
    if (!Number.isFinite(rate) || this.sinceArranged >= REARRANGE) this.clearLabels();
  }

  /**
   * Move labels that lie on other labels aside (see ./declutter.ts). The renderer places a label
   * with `transform`; the move is added in `translate`, through --dx and --dy, so neither undoes
   * the other. Nothing is worked out again until a label has moved, changed or appeared.
   */
  private clearLabels(): void {
    const elements: HTMLElement[] = [];
    const pieces: Piece[] = [];
    let state = '';
    let movable = false;
    for (const element of this.labels.domElement.children as unknown as Iterable<HTMLElement>) {
      const style = element.style;
      if (style.display === 'none' || style.opacity === '0' || element.classList.contains('ap-absent')) continue;
      const at = PLACED.exec(style.transform);
      if (!at) continue;
      const key = `${element.className.replace(' ap-crowded', '')}|${this.written.get(element) ?? ''}|${element.textContent}`;
      let size = this.measured.get(element);
      if (!size || size.key !== key) {
        size = { key, w: element.offsetWidth, h: element.offsetHeight };
        this.measured.set(element, size);
      }
      const { w, h } = size;
      if (w < 1 || h < 1) continue;
      const list = element.classList;
      // Where its class puts it: beside its place, or centred on it. The rules are in player.css.
      const beside = list.contains('ap-start') || list.contains('ap-series') ? 0.5 : list.contains('ap-end') ? -0.5 : 0;
      const x = Number(at[3]) + (Number(at[1]) / 100 + beside) * w;
      const y = Number(at[4]) + (Number(at[2]) / 100) * h;
      let way = wayOf(list, element.textContent ?? '');
      // The label the step is about goes first and is always shown.
      if (way && element.dataset.focus === 'true') way = { ...way, order: 0, drops: false };
      movable ||= way !== null;
      state += `${Math.round(x)},${Math.round(y)},${w},${h};`;
      elements.push(element);
      pieces.push({ x, y, w, h, way, held: this.shifts.get(element), halo: list.contains('ap-node') ? 1.16 * Number(this.written.get(element) ?? 0) : 0 });
    }
    if (state === this.arranged) return;
    this.arranged = state;
    this.sinceArranged = 0;
    if (!movable) return;
    declutter(pieces, { width: this.host.clientWidth, height: this.host.clientHeight }).forEach((shift, k) => {
      if (!pieces[k].way) return;
      const before = pieces[k].held;
      if (before && before.dx === shift.dx && before.dy === shift.dy && before.hidden === shift.hidden) return;
      const element = elements[k];
      this.shifts.set(element, shift);
      element.style.setProperty('--dx', `${shift.dx.toFixed(1)}px`);
      element.style.setProperty('--dy', `${shift.dy.toFixed(1)}px`);
      element.classList.toggle('ap-crowded', shift.hidden);
    });
  }

  dispose(): void {
    this.observer.disconnect();
    this.setViews([]);
    this.renderer.dispose();
    this.renderer.domElement.remove();
    this.labels.domElement.remove();
  }
}
