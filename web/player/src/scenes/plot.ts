// A line chart that grows as the algorithm runs.

import * as THREE from 'three';
import { Line2 } from 'three/addons/lines/Line2.js';
import { LineGeometry } from 'three/addons/lines/LineGeometry.js';
import { LineMaterial } from 'three/addons/lines/LineMaterial.js';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import type { PlotState, Structure } from '../model';
import { formatNumber } from '../plane';
import { damp, type SceneView } from '../stage';
import type { Theme } from '../theme';
import { label, removeLabel } from './labels';

const WIDTH = 7;
const HEIGHT = 4.2;
const LINE = 0.07;

interface SeriesVisual {
  line: Line2;
  head: THREE.Mesh<THREE.SphereGeometry, THREE.MeshBasicMaterial>;
  name: CSS2DObject;
  count: number;
  /** Where the newest point is, and where the marker is on its way there. */
  target: THREE.Vector3;
}

export class PlotView implements SceneView {
  readonly group = new THREE.Group();
  private readonly box: { xMin: number; xMax: number; yMin: number; yMax: number };
  private readonly axes: THREE.LineSegments<THREE.BufferGeometry, THREE.LineBasicMaterial>;
  private readonly sphere = new THREE.SphereGeometry(0.11, 16, 12);
  private readonly series: SeriesVisual[] = [];
  private readonly labels: CSS2DObject[] = [];
  private theme!: Theme;
  private last: PlotState | null = null;
  /** Room beside the chart on each side, enough for the longest series name at the right. */
  private readonly margin: number;

  /** `final` is the chart at the end of the trace; its extent fixes the scales. */
  constructor(final: PlotState) {
    const extent = final.extent ?? { xMin: 0, xMax: 1, yMin: 0, yMax: 1 };
    this.box = {
      xMin: extent.xMin,
      xMax: extent.xMax > extent.xMin ? extent.xMax : extent.xMin + 1,
      ...verticalScale(extent.yMin, extent.yMax),
    };

    const left = -WIDTH / 2;
    const bottom = -HEIGHT / 2;
    const corners = [left, bottom + HEIGHT, 0, left, bottom, 0, left, bottom, 0, left + WIDTH, bottom, 0];
    const geometry = new THREE.BufferGeometry();
    geometry.setAttribute('position', new THREE.BufferAttribute(new Float32Array(corners), 3));
    this.axes = new THREE.LineSegments(geometry, new THREE.LineBasicMaterial());
    this.group.add(this.axes);

    const text = (content: string, x: number, y: number, className: string, alignRight = false) => {
      const object = label(className, content);
      object.position.set(x, y, 0);
      // The numbers beside the vertical axis end at the same place, so a long one cannot run into it.
      if (alignRight) object.center.set(1, 0.5);
      this.group.add(object);
      this.labels.push(object);
    };
    text(formatNumber(this.box.yMin), left - 0.2, bottom, 'ap-tick', true);
    text(formatNumber(this.box.yMax), left - 0.2, bottom + HEIGHT, 'ap-tick', true);
    text(formatNumber(this.box.xMin), left, bottom - 0.35, 'ap-tick');
    text(formatNumber(this.box.xMax), left + WIDTH, bottom - 0.35, 'ap-tick');
    if (final.xLabel) text(final.xLabel, 0, bottom - 0.4, 'ap-axis');
    if (final.yLabel) text(final.yLabel, left, bottom + HEIGHT + 0.6, 'ap-axis');

    // A name starts 0.25 to the right of its line's end; each character of the code font is about 0.22 wide.
    const longest = Math.max(0, ...final.series.map((s) => s.name.length));
    this.margin = Math.max(1.3, 0.45 + 0.22 * longest);
    final.series.forEach((s) => {
      const line = new Line2(new LineGeometry(), new LineMaterial({ worldUnits: true, linewidth: LINE }));
      line.visible = false;
      const head = new THREE.Mesh(this.sphere, new THREE.MeshBasicMaterial());
      head.visible = false;
      const name = label('ap-series', s.name);
      name.visible = false;
      this.group.add(line, head, name);
      this.series.push({ line, head, name, count: -1, target: new THREE.Vector3() });
    });
  }

  size(): { width: number; height: number } {
    return { width: WIDTH + 2 * this.margin, height: HEIGHT + 1.9 };
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    this.axes.material.color.set(theme.idleLow);
    this.series.forEach((visual, k) => {
      const color = theme.groups[k % theme.groups.length];
      visual.line.material.color.set(color);
      visual.head.material.color.set(color);
      visual.name.element.style.color = color;
    });
  }

  private at(x: number, y: number, out: THREE.Vector3): THREE.Vector3 {
    const b = this.box;
    return out.set(
      ((x - b.xMin) / (b.xMax - b.xMin) - 0.5) * WIDTH,
      ((y - b.yMin) / (b.yMax - b.yMin) - 0.5) * HEIGHT,
      0.02,
    );
  }

  sync(structure: Structure): void {
    const s = structure as PlotState;
    this.last = s;
    const point = new THREE.Vector3();
    s.series.forEach((series, k) => {
      const visual = this.series[k];
      if (!visual || visual.count === series.points.length) return;
      const grew = series.points.length === visual.count + 1;
      visual.count = series.points.length;
      visual.line.visible = series.points.length >= 2;
      visual.head.visible = series.points.length >= 1;
      // A single series needs no name beside it: the axis label already says what it is.
      visual.name.visible = series.points.length >= 1 && s.series.length > 1;
      if (series.points.length >= 2) {
        const positions: number[] = [];
        for (const [x, y] of series.points) {
          this.at(x, y, point);
          positions.push(point.x, point.y, point.z);
        }
        visual.line.geometry.dispose();
        visual.line.geometry = new LineGeometry();
        visual.line.geometry.setPositions(positions);
      }
      if (series.points.length >= 1) {
        const [x, y] = series.points[series.points.length - 1];
        this.at(x, y, visual.target);
        if (!grew) visual.head.position.copy(visual.target);
      }
    });
    // Keep the names of series that end close together from sitting on top of each other.
    const shown = this.series.filter((visual) => visual.count >= 1).sort((a, b) => b.target.y - a.target.y);
    let ceiling = Infinity;
    for (const visual of shown) {
      const y = Math.min(visual.target.y, ceiling - 0.42);
      visual.name.position.set(visual.target.x + 0.25, y, 0);
      ceiling = y;
    }
  }

  update(dt: number, rate: number): void {
    if (!this.last) return;
    for (const visual of this.series) {
      visual.head.position.x = damp(visual.head.position.x, visual.target.x, 10 * rate, dt);
      visual.head.position.y = damp(visual.head.position.y, visual.target.y, 10 * rate, dt);
      visual.head.position.z = 0.04;
    }
  }

  dispose(): void {
    for (const visual of this.series) {
      visual.line.geometry.dispose();
      visual.line.material.dispose();
      visual.head.material.dispose();
      removeLabel(visual.name);
    }
    for (const object of this.labels) removeLabel(object);
    this.axes.geometry.dispose();
    this.axes.material.dispose();
    this.sphere.dispose();
  }
}

/**
 * The ends of a chart's vertical scale for values from `low` to `high`. It starts at zero when the
 * numbers allow, so heights compare honestly; but values bunched far from zero (convergents near
 * 3.14, say) would draw as a flat line, so then the scale spans just them, out to round numbers.
 */
export function verticalScale(low: number, high: number): { yMin: number; yMax: number } {
  const span = high - low;
  if (low > 0 && span > 0 && span < 0.25 * high) {
    const step = 10 ** Math.floor(Math.log10(span));
    const round = (value: number): number => parseFloat(value.toPrecision(12));
    return { yMin: round(Math.floor(low / step) * step), yMax: round(Math.ceil(high / step) * step) };
  }
  return {
    yMin: low >= 0 ? 0 : low,
    yMax: high > Math.min(0, low) ? high : low + 1,
  };
}
