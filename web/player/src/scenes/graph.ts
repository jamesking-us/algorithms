// A graph drawn as nodes and edges on a plane.

import * as THREE from 'three';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import { GRAPH_HEIGHT, GRAPH_WIDTH, layeredLayout } from '../layers';
import { findEdge, type GraphState, type Structure } from '../model';
import { formatNumber } from '../plane';
import { damp, dampColor, type SceneView } from '../stage';
import type { Theme } from '../theme';
import type { TraceEvent } from '../trace';
import { label, removeLabel, setText } from './labels';

const RADIUS = 0.62;
/** The radius of the ring drawn for an edge from a node to itself. */
const LOOP = 0.4;

interface NodeVisual {
  position: THREE.Vector3;
  disc: THREE.Mesh<THREE.CircleGeometry, THREE.MeshBasicMaterial>;
  ring: THREE.Mesh<THREE.RingGeometry, THREE.MeshBasicMaterial>;
  name: CSS2DObject;
  badge: CSS2DObject;
  fill: THREE.Color;
  stroke: THREE.Color;
  pop: number;
  scale: number;
  targetScale: number;
  /** Whether the node exists at the step shown: a graph that grows has nodes still to come. */
  present: boolean;
}

interface EdgeVisual {
  line: THREE.Mesh<THREE.BufferGeometry, THREE.MeshBasicMaterial>;
  /** Whether the edge goes from a node back to itself, drawn as a fixed ring beside the node. */
  loop: boolean;
  arrow: THREE.Mesh<THREE.CircleGeometry, THREE.MeshBasicMaterial> | null;
  weight: CSS2DObject;
  from: THREE.Vector3;
  to: THREE.Vector3;
  color: THREE.Color;
  thickness: number;
  targetThickness: number;
  /** How much of the edge is drawn: it grows from its start when added and shrinks back when removed. */
  presence: number;
  targetPresence: number;
}

/**
 * Positions for graphs whose input gives none: a few rounds of spring layout from a circle.
 * `pinned` nodes keep the positions given for them and only push the others away.
 */
function layout(g: GraphState, pinned: (THREE.Vector2 | null)[] = []): THREE.Vector2[] {
  const n = g.nodes.length;
  const points = g.nodes.map((_, k) => {
    if (pinned[k]) return pinned[k]!.clone();
    const angle = (2 * Math.PI * k) / Math.max(1, n) - Math.PI / 2;
    return new THREE.Vector2(0.5 + 0.38 * Math.cos(angle), 0.5 + 0.38 * Math.sin(angle));
  });
  const ideal = 0.9 / Math.sqrt(Math.max(1, n));
  const push = new THREE.Vector2();
  for (let round = 0; round < 200; round++) {
    const heat = 0.05 * (1 - round / 200);
    const moves = points.map(() => new THREE.Vector2());
    for (let a = 0; a < n; a++) {
      for (let b = a + 1; b < n; b++) {
        push.subVectors(points[a], points[b]);
        const d = Math.max(0.01, push.length());
        push.multiplyScalar((ideal * ideal) / (d * d));
        moves[a].add(push);
        moves[b].sub(push);
      }
    }
    for (const e of g.edges) {
      push.subVectors(points[e.u], points[e.v]);
      const d = Math.max(0.01, push.length());
      push.multiplyScalar(d / ideal);
      moves[e.u].sub(push);
      moves[e.v].add(push);
    }
    points.forEach((p, k) => {
      if (pinned[k]) return;
      const m = moves[k];
      const length = Math.max(0.0001, m.length());
      p.addScaledVector(m, Math.min(length, heat) / length);
      p.x = THREE.MathUtils.clamp(p.x, 0.04, 0.96);
      p.y = THREE.MathUtils.clamp(p.y, 0.06, 0.94);
    });
  }
  return points;
}

export class GraphView implements SceneView {
  readonly group = new THREE.Group();
  private readonly discGeometry = new THREE.CircleGeometry(RADIUS, 48);
  private readonly ringGeometry = new THREE.RingGeometry(RADIUS * 0.9, RADIUS * 1.06, 64);
  private readonly quad = new THREE.PlaneGeometry(1, 1);
  private readonly triangle = new THREE.CircleGeometry(0.26, 3);
  private readonly loopRing = new THREE.RingGeometry(LOOP - 0.045, LOOP + 0.045, 40);
  private readonly nodes: NodeVisual[] = [];
  private readonly edges: EdgeVisual[] = [];
  private readonly pulse: THREE.Mesh<THREE.CircleGeometry, THREE.MeshBasicMaterial>;
  private pulseEdge = -1;
  private pulseReversed = false;
  private pulseProgress = 1;
  private theme!: Theme;
  private last: { g: GraphState; focus: TraceEvent | null } | null = null;

  /** Room above the graph for its name, when the stage shows other graphs. */
  private readonly top: number;
  /** The world units positions 0..1 are drawn across. */
  private readonly width: number = GRAPH_WIDTH;
  private readonly height: number = GRAPH_HEIGHT;

  /** `final` is the graph at the end of the trace; its shape fixes the layout. `titled` names it above. */
  constructor(final: GraphState, options: { titled?: boolean } = {}) {
    const given = final.nodes.every((node) => node.x !== null && node.y !== null);
    // A graph that grows is laid out once, as it ends up, so nothing moves while nodes arrive;
    // nodes the trace places keep their places.
    const hints = final.nodes.map((node) => (node.x !== null && node.y !== null ? new THREE.Vector2(node.x, node.y) : null));
    let points: THREE.Vector2[];
    if (given) points = hints.map((point) => point!);
    else if (final.layout) {
      // A graph with many layers, or wide ones, is given a larger box, so its nodes never crowd.
      const layered = layeredLayout(final.nodes.length, final.edges.map((edge) => [edge.u, edge.v]), final.layout, hints);
      points = layered.points.map((point) => new THREE.Vector2(point.x, point.y));
      this.width = layered.width;
      this.height = layered.height;
    } else points = layout(final, final.grown ? hints : []);
    const WIDTH = this.width;
    const HEIGHT = this.height;
    this.top = options.titled ? 0.9 : 0;
    if (options.titled) {
      const title = label('ap-title', final.id);
      title.position.set(0, this.size().height / 2 - 0.55, 0);
      this.group.add(title);
    }

    final.nodes.forEach((node, k) => {
      const position = new THREE.Vector3((points[k].x - 0.5) * WIDTH, (0.5 - points[k].y) * HEIGHT - this.top / 2, 0);
      const disc = new THREE.Mesh(this.discGeometry, new THREE.MeshBasicMaterial());
      const ring = new THREE.Mesh(this.ringGeometry, new THREE.MeshBasicMaterial());
      disc.position.copy(position);
      ring.position.copy(position).setZ(0.01);
      const name = label('ap-node', node.label);
      name.position.copy(position);
      const badge = label('ap-badge');
      // The badge grows up and to the right from a place on the node's rim. Centred on the rim, as
      // it would be on a large drawing, it would cover the node's name on a small one, where the
      // text is at its smallest size and the node is hardly bigger than its name.
      badge.center.set(0, 1);
      badge.position.set(position.x + RADIUS * 0.5, position.y + RADIUS * 0.5, 0);
      this.group.add(disc, ring, name, badge);
      this.nodes.push({
        position, disc, ring, name, badge,
        fill: new THREE.Color(), stroke: new THREE.Color(), pop: 0, scale: 1, targetScale: 1, present: true,
      });
    });

    // A self-loop leans away from the middle of the graph, where there is most room.
    const middle = new THREE.Vector3();
    for (const node of this.nodes) middle.add(node.position);
    middle.divideScalar(Math.max(1, this.nodes.length));

    final.edges.forEach((edge) => {
      if (edge.u === edge.v) {
        this.edges.push(this.selfLoop(this.nodes[edge.u].position, middle, final.directed, edge.weight));
        return;
      }
      const a = this.nodes[edge.u].position;
      const b = this.nodes[edge.v].position;
      const direction = new THREE.Vector3().subVectors(b, a).normalize();
      const normal = new THREE.Vector3(-direction.y, direction.x, 0);
      // A directed edge with a twin in the other direction is shifted aside so both show.
      const twin = final.directed && final.edges.some((other) => other.u === edge.v && other.v === edge.u);
      const shift = normal.clone().multiplyScalar(twin ? 0.2 : 0);
      const from = a.clone().addScaledVector(direction, RADIUS * 1.08).add(shift);
      const to = b.clone().addScaledVector(direction, -RADIUS * (final.directed ? 1.5 : 1.08)).add(shift);

      const line = new THREE.Mesh(this.quad, new THREE.MeshBasicMaterial());
      line.position.copy(from).add(to).multiplyScalar(0.5).setZ(-0.05);
      line.rotation.z = Math.atan2(direction.y, direction.x);
      let arrow: EdgeVisual['arrow'] = null;
      if (final.directed) {
        arrow = new THREE.Mesh(this.triangle, new THREE.MeshBasicMaterial());
        arrow.position.copy(to).addScaledVector(direction, 0.12).setZ(-0.04);
        arrow.rotation.z = line.rotation.z;
        this.group.add(arrow);
      }
      // Every edge gets a label; sync() hides it while there is neither a weight nor text to show.
      const weight = label('ap-weight', formatNumber(edge.weight));
      weight.position.copy(line.position).addScaledVector(normal, 0.42).setZ(0);
      this.group.add(weight);
      this.group.add(line);
      this.edges.push({
        line, loop: false, arrow, weight, from, to,
        color: new THREE.Color(), thickness: 0.07, targetThickness: 0.07, presence: 1, targetPresence: 1,
      });
    });

    this.pulse = new THREE.Mesh(new THREE.CircleGeometry(0.17, 24), new THREE.MeshBasicMaterial());
    this.pulse.visible = false;
    this.group.add(this.pulse);
  }

  size(): { width: number; height: number } {
    return { width: this.width + 2.6, height: this.height + 2.6 + this.top };
  }

  /** A ring that leaves node `at` on the side away from `middle` and comes back to it. */
  private selfLoop(at: THREE.Vector3, middle: THREE.Vector3, directed: boolean, weight: number): EdgeVisual {
    const out = new THREE.Vector3().subVectors(at, middle).setZ(0);
    if (out.lengthSq() < 1e-6) out.set(0, 1, 0);
    out.normalize();
    const reach = RADIUS + 0.24;
    const centre = at.clone().addScaledVector(out, reach);
    // The ring passes behind the node's disc, which hides the part of it inside the node.
    const line = new THREE.Mesh<THREE.BufferGeometry, THREE.MeshBasicMaterial>(this.loopRing, new THREE.MeshBasicMaterial());
    line.position.copy(centre).setZ(-0.05);
    this.group.add(line);

    // Where the ring comes back into the node: the angle at the ring's centre between the way
    // back to the node and that point, by the law of cosines.
    const back = Math.atan2(-out.y, -out.x);
    const turn = Math.acos((LOOP * LOOP + reach * reach - RADIUS * RADIUS) / (2 * LOOP * reach));
    const angle = back + turn;
    const enter = centre.clone().add(new THREE.Vector3(Math.cos(angle), Math.sin(angle), 0).multiplyScalar(LOOP));
    let arrow: EdgeVisual['arrow'] = null;
    if (directed) {
      // The tangent there that heads into the node, in the ring's clockwise direction.
      const tangent = new THREE.Vector3(Math.sin(angle), -Math.cos(angle), 0);
      arrow = new THREE.Mesh(this.triangle, new THREE.MeshBasicMaterial());
      arrow.position.copy(enter).addScaledVector(tangent, -0.16).setZ(-0.04);
      arrow.rotation.z = Math.atan2(tangent.y, tangent.x);
      this.group.add(arrow);
    }
    const text = label('ap-weight', formatNumber(weight));
    text.position.copy(centre).addScaledVector(out, LOOP + 0.32).setZ(0);
    this.group.add(text);
    return {
      line, loop: true, arrow, weight: text, from: enter.clone(), to: enter,
      color: new THREE.Color(), thickness: 0.07, targetThickness: 0.07, presence: 1, targetPresence: 1,
    };
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    this.pulse.material.color.set(theme.focus.inspect).multiplyScalar(theme.bloom > 0 ? 1.6 : 1);
    if (this.last) this.sync(this.last.g, this.last.focus);
  }

  sync(structure: Structure, focus: TraceEvent | null): void {
    const g = structure as GraphState;
    const fresh = this.last?.focus !== focus;
    this.last = { g, focus };
    const mine = focus && focus.id === g.id ? focus : null;
    const theme = this.theme;
    const boost = theme.bloom > 0 ? 1.35 : 1;

    // Nodes the graph does not have yet are hidden until they are added.
    this.nodes.forEach((visual, k) => {
      const present = k < g.nodes.length;
      if (present && !visual.present && fresh && Number.isFinite(this.rate)) visual.pop = 1;
      visual.present = present;
      if (!present) visual.targetScale = 0;
      visual.name.element.classList.toggle('ap-absent', !present);
      if (!present) visual.badge.element.classList.add('ap-hidden');
    });
    g.nodes.forEach((node, k) => {
      const visual = this.nodes[k];
      if (!visual) return;
      const color = node.state ? theme.states[node.state] ?? theme.idleHigh : null;
      if (color) {
        visual.stroke.set(color).multiplyScalar(boost);
        visual.fill.set(theme.nodeFill).lerp(new THREE.Color(color), node.state === 'rejected' ? 0.2 : 0.42);
      } else {
        visual.stroke.set(theme.idleHigh);
        visual.fill.set(theme.nodeFill);
      }
      visual.targetScale = node.state === 'active' ? 1.14 : 1;
      if (fresh && mine && (mine.op === 'graph.node' || mine.op === 'graph.value') && mine.node === k) visual.pop = 1;
      setText(visual.badge, node.value === null ? '' : formatNumber(node.value));
      visual.badge.element.classList.toggle('ap-hidden', node.value === null);
      visual.name.element.dataset.state = node.state ?? '';
    });

    const inspected = mine?.op === 'graph.inspect' ? findEdge(g, mine.u, mine.v) : -1;
    const changed = mine?.op === 'graph.weight' || mine?.op === 'graph.label' ? findEdge(g, mine.u, mine.v) : -1;
    this.edges.forEach((visual, k) => {
      const edge = g.edges[k];
      visual.targetPresence = edge && !edge.removed ? 1 : 0;
      if (!edge || edge.removed) visual.weight.element.classList.add('ap-hidden');
    });
    g.edges.forEach((edge, k) => {
      const visual = this.edges[k];
      if (!visual || edge.removed) return;
      const text = edge.text ?? (g.weighted ? formatNumber(edge.weight) : '');
      setText(visual.weight, text);
      visual.weight.element.classList.toggle('ap-hidden', text === '');
      visual.weight.element.dataset.focus = k === changed ? 'true' : '';
      if (k === inspected || k === changed) {
        visual.color.set(theme.focus.inspect).multiplyScalar(boost);
        visual.targetThickness = 0.13;
      } else if (edge.state) {
        visual.color.set(theme.states[edge.state] ?? theme.idleHigh).multiplyScalar(boost);
        visual.targetThickness = edge.state === 'rejected' ? 0.05 : 0.16;
      } else {
        visual.color.set(theme.edge);
        visual.targetThickness = 0.07;
      }
    });

    if (inspected >= 0 && fresh) {
      this.pulseEdge = inspected;
      this.pulseReversed = g.edges[inspected].u !== mine!.u;
      this.pulseProgress = 0;
    } else if (inspected < 0) {
      this.pulseEdge = -1;
    }
  }

  /** The animation rate of the last frame: Infinity while the player jumps rather than plays. */
  private rate = Infinity;
  private readonly tip = new THREE.Vector3();
  private readonly heading = new THREE.Vector3();

  update(dt: number, rate: number): void {
    this.rate = rate;
    const lambda = 9 * rate;
    for (const node of this.nodes) {
      dampColor(node.disc.material.color, node.fill, lambda, dt);
      dampColor(node.ring.material.color, node.stroke, lambda, dt);
      node.pop = damp(node.pop, 0, 5 * Math.min(rate, 4), dt);
      node.scale = damp(node.scale, node.targetScale, lambda, dt);
      const scale = node.scale + node.pop * 0.22;
      node.disc.scale.setScalar(scale);
      node.ring.scale.setScalar(scale);
    }
    for (const edge of this.edges) {
      dampColor(edge.line.material.color, edge.color, lambda, dt);
      edge.thickness = damp(edge.thickness, edge.targetThickness, lambda, dt);
      edge.presence = damp(edge.presence, edge.targetPresence, 7 * rate, dt);
      if (Math.abs(edge.presence - edge.targetPresence) < 0.002) edge.presence = edge.targetPresence;
      const shown = edge.presence > 0.002;
      edge.line.visible = shown;
      if (edge.arrow) edge.arrow.visible = shown;
      // A loop's ring keeps its shape; a thicker edge shows as a slightly larger ring.
      if (edge.loop) edge.line.scale.setScalar((1 + (edge.thickness - 0.07) * 0.6) * Math.max(0.001, edge.presence));
      else {
        // An edge being added grows from its start towards its end.
        const length = edge.from.distanceTo(edge.to) * edge.presence;
        this.tip.lerpVectors(edge.from, edge.to, edge.presence);
        edge.line.scale.set(Math.max(0.001, length), edge.thickness, 1);
        edge.line.position.lerpVectors(edge.from, this.tip, 0.5).setZ(-0.05);
        if (edge.arrow) {
          const direction = this.heading.subVectors(edge.to, edge.from).normalize();
          edge.arrow.position.copy(this.tip).addScaledVector(direction, 0.12 * edge.presence).setZ(-0.04);
        }
      }
      if (edge.arrow) {
        edge.arrow.material.color.copy(edge.line.material.color);
        edge.arrow.scale.setScalar((0.8 + edge.thickness * 2.2) * (edge.loop ? 1 : Math.min(1, edge.presence * 1.5)));
      }
    }

    const edge = this.edges[this.pulseEdge];
    this.pulse.visible = !!edge;
    if (edge) {
      this.pulseProgress = Number.isFinite(rate) ? Math.min(1, this.pulseProgress + dt * rate * 2.4) : 1;
      const t = this.pulseProgress * this.pulseProgress * (3 - 2 * this.pulseProgress);
      const [start, end] = this.pulseReversed ? [edge.to, edge.from] : [edge.from, edge.to];
      this.pulse.position.lerpVectors(start, end, t).setZ(0.02);
    }
  }

  dispose(): void {
    for (const node of this.nodes) {
      removeLabel(node.name);
      removeLabel(node.badge);
      node.disc.material.dispose();
      node.ring.material.dispose();
    }
    for (const edge of this.edges) {
      if (edge.weight) removeLabel(edge.weight);
      edge.line.material.dispose();
      edge.arrow?.material.dispose();
    }
    this.pulse.geometry.dispose();
    this.pulse.material.dispose();
    this.discGeometry.dispose();
    this.ringGeometry.dispose();
    this.quad.dispose();
    this.triangle.dispose();
    this.loopRing.dispose();
  }
}
