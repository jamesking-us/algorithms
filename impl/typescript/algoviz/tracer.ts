// The TypeScript tracer library.
//
// A `Tracer` writes trace events (spec/trace-v1.md) to a sink. Algorithms never build events
// by hand: they use the traced structures created by `t.array`, `t.graph`, `t.queue` and the
// rest, which behave like ordinary containers and record what is done to them.
//
// `Tracer.none()` records nothing, so the same algorithm code runs untraced in tests.

/** Where a tracer writes: one call per line of JSON, newline included. */
export interface Sink {
  write(text: string): void;
  /**
   * The line of the topic's source the event being written came from. A sink gives it where the
   * library cannot find it by itself, as in a browser; without it the library looks.
   */
  line?(): number;
}

/** A graph in the standard input shape. */
export interface GraphSpec {
  directed?: boolean;
  nodes: { label: string | number; x?: number | null; y?: number | null }[];
  edges: number[][];
}

/** A grid in the standard input shape: a map (`cells`) or a table (`values`), or just labels. */
export interface GridSpec {
  cells?: string[];
  values?: (number | null)[][] | null;
  row_labels?: string[] | null;
  col_labels?: string[] | null;
}

/** A plane in the standard input shape. */
export interface PlaneSpec {
  x_min: number;
  x_max: number;
  y_min: number;
  y_max: number;
  x_label?: string | null;
  y_label?: string | null;
}

/** Options for `t.plot`: a logarithmic or fixed vertical axis, series drawn as step functions. */
export interface PlotOptions {
  logY?: boolean;
  yRange?: [number, number];
  steps?: string[];
}

/** An edge as `edges()` gives it. */
export interface Edge {
  u: number;
  v: number;
  weight: number;
}

type Fields = Record<string, unknown>;

export class Tracer {
  private readonly out: Sink | null;
  private paused = false;
  private readonly kinds = new Map<string, string>();

  constructor(out: Sink | null) {
    this.out = out;
  }

  /** A tracer that records nothing. */
  static none(): Tracer {
    return new Tracer(null);
  }

  get enabled(): boolean {
    return this.out !== null;
  }

  // -- general events ---------------------------------------------------------------

  /** Show a caption. */
  note(text: string): void {
    this.emit('note', { text });
  }

  /** Call a mark state by another name in the legend and captions, e.g. "done" -> "Alive". */
  legend(state: string, name: string): void {
    this.emit('legend', { state, name });
  }

  /** Show a named variable. `null` removes it. */
  set(name: string, value: unknown): void {
    this.emit('var', { name, value });
  }

  /** Push a frame on the displayed call stack: `t.enter("sort", { lo, hi })`. */
  enter(name: string, args: Fields = {}): void {
    this.emit('call', { name, args });
  }

  /** Pop the top frame of the displayed call stack. */
  exit(): void {
    this.emit('return', {});
  }

  // -- structures -------------------------------------------------------------------

  /** An array. `layout` "heap" also draws it as the binary tree a heap stores in it. */
  array(id: string, values: readonly number[], layout: string = 'bars'): TracedArray {
    return new TracedArray(this, id, values, layout, null);
  }

  /** An array whose elements carry short names, drawn under the bars in place of the index. */
  labelledArray(id: string, values: readonly number[], labels: readonly string[]): TracedArray {
    if (labels.length !== values.length) {
      throw new Error('an array needs exactly one label per element');
    }
    return new TracedArray(this, id, values, 'bars', labels);
  }

  /** A graph from the standard input shape. `layout` "layers", "layers-down", "layers-left" or
   * "layers-up" draws a directed graph in layers. */
  graph(id: string, spec: GraphSpec, layout: string | null = null): TracedGraph {
    return new TracedGraph(this, id, spec, layout);
  }

  /** A graph with no nodes yet, to be grown with `addNode` and `addEdge`. */
  emptyGraph(id: string, directed: boolean, layout: string | null = null): TracedGraph {
    return new TracedGraph(this, id, { directed, nodes: [], edges: [] }, layout);
  }

  /** A grid from the standard input shape: a map (`cells`) or a table (`values`). */
  grid(id: string, spec: GridSpec): TracedGrid {
    return new TracedGrid(this, id, spec);
  }

  /** An empty table with one row and one column per label. */
  table(id: string, rowLabels: readonly string[], colLabels: readonly string[]): TracedGrid {
    return new TracedGrid(this, id, { row_labels: [...rowLabels], col_labels: [...colLabels] });
  }

  /** A pool of linked nodes drawn as a "list" or as a "tree". */
  nodes(id: string, layout: string): TracedNodes {
    return new TracedNodes(this, id, layout);
  }

  /** A hash table of `count` empty buckets, headed by `labels` if given rather than 0, 1, 2, ... */
  buckets(id: string, count: number, labels: readonly string[] | null = null): TracedBuckets {
    return new TracedBuckets(this, id, count, labels);
  }

  /** Points in two dimensions. `spec` gives x_min, x_max, y_min and y_max. */
  plane(id: string, spec: PlaneSpec): TracedPlane {
    return new TracedPlane(this, id, spec);
  }

  /** Pegs with `discs` discs of sizes 1 to `discs` stacked on the first, largest at the bottom. */
  pegs(id: string, names: readonly string[], discs: number): TracedPegs {
    return new TracedPegs(this, id, names, discs);
  }

  /** A string, drawn as a row of character tiles. */
  text(id: string, text: string): TracedText {
    return new TracedText(this, id, text);
  }

  /** A line chart with the named series. `options` can make the vertical axis logarithmic
   * (`logY`) or fixed (`yRange: [lo, hi]`), and draw the series named in `steps` as steps. */
  plot(
    id: string,
    series: readonly string[],
    xLabel: string | null = null,
    yLabel: string | null = null,
    options: PlotOptions = {},
  ): TracedPlot {
    return new TracedPlot(this, id, series, xLabel, yLabel, options);
  }

  /** A picture of a layered neural network. `layers` gives the number of neurons in each layer. */
  net(id: string, layers: readonly number[], inputs: readonly string[] | null = null, outputs: readonly string[] | null = null): TracedNet {
    return new TracedNet(this, id, layers, inputs, outputs);
  }

  /** A queue of integers; `of` names the graph or grid whose nodes or cells they are. */
  queue(id: string, of: string | null = null): TracedQueue<number> {
    return new TracedQueue<number>(this, id, of);
  }

  /** A stack of integers. */
  stack(id: string, of: string | null = null): TracedStack<number> {
    return new TracedStack<number>(this, id, of);
  }

  /** A priority queue of integers. */
  priorityQueue(id: string, of: string | null = null): TracedPriorityQueue<number> {
    return new TracedPriorityQueue<number>(this, id, of);
  }

  /** A growing list of integers, for output such as a visiting order. */
  list(id: string, of: string | null = null): TracedList<number> {
    return new TracedList<number>(this, id, of);
  }

  /** A stack of short strings, such as operators or brackets. */
  symbolStack(id: string): TracedStack<string> {
    return new TracedStack<string>(this, id, null);
  }

  /** A queue of short strings, such as process names or words. */
  symbolQueue(id: string): TracedQueue<string> {
    return new TracedQueue<string>(this, id, null);
  }

  /** A growing list of short strings. */
  symbolList(id: string): TracedList<string> {
    return new TracedList<string>(this, id, null);
  }

  /** A priority queue of short strings. Ties go to the string that comes first by character code. */
  symbolPriorityQueue(id: string): TracedPriorityQueue<string> {
    return new TracedPriorityQueue<string>(this, id, null);
  }

  // -- plumbing ---------------------------------------------------------------------

  header(topic: string, input: string): void {
    this.out?.write(toJson({ trace: 1, topic, input, lang: 'typescript' }) + '\n');
  }

  /** Stop recording until `resume`. The algorithm runs on; its steps are just not shown. */
  pause(): void {
    this.paused = true;
  }

  resume(): void {
    this.paused = false;
  }

  /** Record an event. Structures call this; topics should not need to. */
  emit(op: string, fields: Fields): void {
    if (this.out === null) {
      return;
    }
    if (op.endsWith('.new') && typeof fields.id === 'string') {
      // The player draws one view per id: a second kind of structure under the same id
      // would replace the first on screen.
      const kind = op.slice(0, -'.new'.length);
      const known = this.kinds.get(fields.id);
      if (known === undefined) {
        this.kinds.set(fields.id, kind);
      } else if (known !== kind) {
        throw new Error(`id '${fields.id}' is already used by a ${known}`);
      }
    }
    if (this.paused) {
      return;
    }
    this.out.write(toJson({ op, ...fields, line: this.out.line ? this.out.line() : callerLine() }) + '\n');
  }
}

// -- JSON and line numbers ------------------------------------------------------------

/** Write a traceable value as JSON. Numbers must be finite; a bigint is written in full. */
export function toJson(value: unknown): string {
  if (value === null || value === undefined) {
    return 'null';
  }
  switch (typeof value) {
    case 'boolean':
      return value ? 'true' : 'false';
    case 'number':
      if (!Number.isFinite(value)) {
        throw new Error(`cannot trace the number ${value}: numbers in a trace must be finite`);
      }
      return JSON.stringify(value);
    case 'bigint':
      return value.toString();
    case 'string':
      return JSON.stringify(value);
    case 'object': {
      if (Array.isArray(value)) {
        return '[' + value.map(toJson).join(',') + ']';
      }
      const parts: string[] = [];
      for (const [key, item] of Object.entries(value)) {
        parts.push(JSON.stringify(key) + ':' + toJson(item));
      }
      return '{' + parts.join(',') + '}';
    }
    default:
      throw new Error(`cannot trace a value of type ${typeof value}`);
  }
}

const LIBRARY_URL = import.meta.url.replace(/[^/]*$/, '');

/** Line number of the nearest caller outside this library. */
function callerLine(): number {
  const saved = Error.prepareStackTrace;
  Error.prepareStackTrace = (_error, sites) => sites;
  const holder: { stack?: NodeJS.CallSite[] } = {};
  Error.captureStackTrace(holder, callerLine);
  const sites = holder.stack ?? [];
  Error.prepareStackTrace = saved;
  for (const site of sites) {
    const file = site.getFileName();
    if (file && !file.startsWith(LIBRARY_URL)) {
      return site.getLineNumber() ?? 0;
    }
  }
  return 0;
}

// -- array ----------------------------------------------------------------------------

/** A fixed-length array of integers. */
export class TracedArray {
  private readonly t: Tracer;
  private readonly id: string;
  private readonly a: number[];

  constructor(t: Tracer, id: string, values: readonly number[], layout: string, labels: readonly string[] | null) {
    this.t = t;
    this.id = id;
    this.a = [...values];
    if (labels !== null) {
      t.emit('array.new', { id, values: [...values], labels: labels.map(String) });
    } else if (layout === 'bars') {
      t.emit('array.new', { id, values: [...values] });
    } else {
      t.emit('array.new', { id, values: [...values], layout });
    }
  }

  size(): number {
    return this.a.length;
  }

  get length(): number {
    return this.a.length;
  }

  /** Stop at an index the array does not have, which JavaScript itself would let pass. */
  private check(...indices: number[]): void {
    for (const i of indices) {
      if (!(i in this.a)) {
        throw new RangeError(`index ${i} is outside the array '${this.id}', which has ${this.a.length} elements`);
      }
    }
  }

  get(i: number): number {
    this.check(i);
    this.t.emit('array.get', { id: this.id, i });
    return this.a[i];
  }

  set(i: number, value: number): void {
    this.check(i);
    this.a[i] = value;
    this.t.emit('array.set', { id: this.id, i, value });
  }

  /** Is a[i] < a[j]? */
  less(i: number, j: number): boolean {
    this.check(i, j);
    this.t.emit('array.compare', { id: this.id, i, j });
    return this.a[i] < this.a[j];
  }

  swap(i: number, j: number): void {
    this.check(i, j);
    const held = this.a[i];
    this.a[i] = this.a[j];
    this.a[j] = held;
    this.t.emit('array.swap', { id: this.id, i, j });
  }

  mark(i: number, state: string): void {
    this.t.emit('array.mark', { id: this.id, i, state });
  }

  /** Highlight the inclusive range lo..hi. lo > hi removes it. */
  range(name: string, lo: number, hi: number): void {
    this.t.emit('array.range', { id: this.id, name, lo, hi });
  }

  /** Show a named index pointer. -1 removes it. */
  pointer(name: string, i: number): void {
    this.t.emit('array.pointer', { id: this.id, name, i });
  }

  /** Say how much of the array is in use: slots from `size` on are empty, and slots from
   * `capacity` on do not exist. */
  extent(size: number, capacity: number): void {
    this.t.emit('array.extent', { id: this.id, size, capacity });
  }

  /** Element `i`, untraced. */
  peek(i: number): number {
    return this.a[i];
  }

  /** The current contents, untraced. */
  toArray(): number[] {
    return [...this.a];
  }
}

// -- graph ----------------------------------------------------------------------------

/** A graph with nodes numbered from 0, built from the standard graph input shape. */
export class TracedGraph {
  private readonly t: Tracer;
  private readonly id: string;
  readonly directed: boolean;
  private readonly labels: string[];
  private readonly adj: number[][];
  private readonly weights = new Map<string, number>();
  private readonly edgeList: Edge[] = [];

  constructor(t: Tracer, id: string, spec: GraphSpec, layout: string | null) {
    this.t = t;
    this.id = id;
    this.directed = Boolean(spec.directed ?? false);
    this.labels = spec.nodes.map((node) => String(node.label));
    this.adj = spec.nodes.map(() => []);
    for (const edge of spec.edges) {
      const u = edge[0];
      const v = edge[1];
      const w = edge.length > 2 ? edge[2] : 1;
      this.edgeList.push({ u, v, weight: w });
      this.adj[u].push(v);
      this.weights.set(key(u, v), w);
      if (!this.directed) {
        this.adj[v].push(u);
        this.weights.set(key(v, u), w);
      }
    }
    const fields: Fields = {
      id,
      directed: this.directed,
      nodes: spec.nodes.map((node) => ({ label: node.label, x: node.x ?? null, y: node.y ?? null })),
      edges: this.edgeList.map((e) => [e.u, e.v, e.weight]),
    };
    if (layout !== null) {
      fields.layout = layout;
    }
    t.emit('graph.new', fields);
  }

  size(): number {
    return this.labels.length;
  }

  label(node: number): string {
    return this.labels[node];
  }

  /** Each neighbour of u in input order, recording the edge inspection as it is produced. */
  *neighbors(u: number): Generator<number, void, undefined> {
    for (const v of this.adj[u]) {
      this.t.emit('graph.inspect', { id: this.id, u, v });
      yield v;
    }
  }

  /** Record that edge u-v is being examined, for algorithms that walk the edge list. */
  inspect(u: number, v: number): void {
    this.t.emit('graph.inspect', { id: this.id, u, v });
  }

  weight(u: number, v: number): number {
    const w = this.weights.get(key(u, v));
    if (w === undefined) {
      throw new Error(`there is no edge ${u}-${v}`);
    }
    return w;
  }

  /** All edges, in input order, untraced. */
  edges(): Edge[] {
    return this.edgeList.map((e) => ({ ...e }));
  }

  markNode(node: number, state: string): void {
    this.t.emit('graph.node', { id: this.id, node, state });
  }

  markEdge(u: number, v: number, state: string): void {
    this.t.emit('graph.edge', { id: this.id, u, v, state });
  }

  /** Show a number beside a node. `null` clears it. */
  setValue(node: number, value: number | null): void {
    this.t.emit('graph.value', { id: this.id, node, value });
  }

  /** Change the weight of edge u-v (both ways if undirected), as weight() and edges() see it. */
  setWeight(u: number, v: number, weight: number): void {
    this.weights.set(key(u, v), weight);
    if (!this.directed) {
      this.weights.set(key(v, u), weight);
    }
    const k = this.find(u, v);
    if (k >= 0) {
      this.edgeList[k].weight = weight;
    }
    this.t.emit('graph.weight', { id: this.id, u, v, weight });
  }

  /** Show text such as "3/5" on edge u-v in place of its weight. `null` clears it. */
  labelEdge(u: number, v: number, text: string | null): void {
    this.t.emit('graph.label', { id: this.id, u, v, text });
  }

  /** Add a node and return its number. `x` and `y` (0..1) are optional layout hints. */
  addNode(label: string, x: number | null = null, y: number | null = null): number {
    this.labels.push(String(label));
    this.adj.push([]);
    const node = this.labels.length - 1;
    this.t.emit('graph.add_node', { id: this.id, node, label: String(label), x, y });
    return node;
  }

  /** Add edge u-v. It comes after every existing edge in `edges()` and in the neighbour lists. */
  addEdge(u: number, v: number, weight: number = 1): void {
    this.edgeList.push({ u, v, weight });
    this.adj[u].push(v);
    this.weights.set(key(u, v), weight);
    if (!this.directed) {
      this.adj[v].push(u);
      this.weights.set(key(v, u), weight);
    }
    this.t.emit('graph.add_edge', { id: this.id, u, v, weight });
  }

  /** Remove edge u-v (the first one, if there are several). */
  removeEdge(u: number, v: number): void {
    const k = this.find(u, v);
    if (k < 0) {
      throw new Error(`there is no edge ${u}-${v}`);
    }
    const { u: a, v: b } = this.edgeList[k];
    this.edgeList.splice(k, 1);
    this.adj[a].splice(this.adj[a].indexOf(b), 1);
    if (!this.directed) {
      this.adj[b].splice(this.adj[b].indexOf(a), 1);
    }
    if (this.find(u, v) < 0) {
      this.weights.delete(key(u, v));
      if (!this.directed) {
        this.weights.delete(key(v, u));
      }
    }
    this.t.emit('graph.remove_edge', { id: this.id, u, v });
  }

  /** The index of the first edge u-v (either way round if undirected), or -1. */
  private find(u: number, v: number): number {
    return this.edgeList.findIndex((e) => (e.u === u && e.v === v) || (!this.directed && e.u === v && e.v === u));
  }
}

function key(u: number, v: number): string {
  return `${u},${v}`;
}

// -- grid -----------------------------------------------------------------------------

/** A rectangle of cells, used as a map with walls or as a table. Cells hold numbers. */
export class TracedGrid {
  private readonly t: Tracer;
  private readonly id: string;
  private rowCount: number;
  private readonly colCount: number;
  private readonly labelledRows: boolean;
  private readonly walls: boolean[][];
  private readonly v: number[][];

  constructor(t: Tracer, id: string, spec: GridSpec) {
    this.t = t;
    this.id = id;
    const rowLabels = spec.row_labels ?? null;
    const colLabels = spec.col_labels ?? null;
    const values = spec.values ?? null;
    const cells = spec.cells ?? null;
    if (cells !== null) {
      this.rowCount = cells.length;
      this.colCount = cells[0].length;
    } else if (values !== null) {
      this.rowCount = values.length;
      this.colCount = values[0].length;
    } else {
      this.rowCount = rowLabels!.length;
      this.colCount = colLabels!.length;
    }
    this.labelledRows = rowLabels !== null;
    this.walls = [];
    this.v = [];
    const wallList: number[][] = [];
    for (let r = 0; r < this.rowCount; r++) {
      const wallRow: boolean[] = [];
      const valueRow: number[] = [];
      for (let c = 0; c < this.colCount; c++) {
        const wall = cells !== null && cells[r][c] === '#';
        wallRow.push(wall);
        valueRow.push(values !== null ? (values[r][c] ?? 0) : 0);
        if (wall) {
          wallList.push([r, c]);
        }
      }
      this.walls.push(wallRow);
      this.v.push(valueRow);
    }
    t.emit('grid.new', {
      id,
      rows: this.rowCount,
      cols: this.colCount,
      walls: wallList,
      values,
      row_labels: rowLabels,
      col_labels: colLabels,
    });
  }

  rows(): number {
    return this.rowCount;
  }

  cols(): number {
    return this.colCount;
  }

  /** Add an empty row at the bottom and return its index. A table made with row labels needs a
   * label for it; a table without them takes none. A table can start with no rows. */
  addRow(label: string | null = null): number {
    if ((label !== null) !== this.labelledRows) {
      throw new Error('a new row needs a label exactly when the table has row labels');
    }
    this.walls.push(new Array<boolean>(this.colCount).fill(false));
    this.v.push(new Array<number>(this.colCount).fill(0));
    this.rowCount++;
    this.t.emit('grid.add_row', { id: this.id, label });
    return this.rowCount - 1;
  }

  /** The number of cells. */
  size(): number {
    return this.rowCount * this.colCount;
  }

  /** The single number that names cell (r, c). */
  cell(r: number, c: number): number {
    return r * this.colCount + c;
  }

  row(cell: number): number {
    return Math.floor(cell / this.colCount);
  }

  col(cell: number): number {
    return cell % this.colCount;
  }

  isWall(r: number, c: number): boolean {
    return this.walls[r][c];
  }

  /** The open cells above, right of, below and left of `cell`, recording each as it is produced. */
  *neighbors(cell: number): Generator<number, void, undefined> {
    const r = this.row(cell);
    const c = this.col(cell);
    const around = [
      [r - 1, c],
      [r, c + 1],
      [r + 1, c],
      [r, c - 1],
    ];
    for (const [nr, nc] of around) {
      if (nr >= 0 && nr < this.rowCount && nc >= 0 && nc < this.colCount && !this.walls[nr][nc]) {
        this.t.emit('grid.inspect', { id: this.id, r: nr, c: nc });
        yield this.cell(nr, nc);
      }
    }
  }

  get(r: number, c: number): number {
    this.t.emit('grid.get', { id: this.id, r, c });
    return this.v[r][c];
  }

  /** The cell's value, untraced. */
  value(r: number, c: number): number {
    return this.v[r][c];
  }

  set(r: number, c: number, value: number): void {
    this.v[r][c] = value;
    this.t.emit('grid.set', { id: this.id, r, c, value });
  }

  /** Show the cell empty again. Its value reads as 0. */
  clear(r: number, c: number): void {
    this.v[r][c] = 0;
    this.t.emit('grid.set', { id: this.id, r, c, value: null });
  }

  /** Show a short text in a cell, such as "∞", "T" or an arrow. Its value reads as 0. */
  setText(r: number, c: number, text: string): void {
    this.v[r][c] = 0;
    this.t.emit('grid.text', { id: this.id, r, c, text });
  }

  /** Read a cell that holds a real number. (Every number is real in TypeScript: this is `get`,
   * named as in the other languages.) */
  getReal(r: number, c: number): number {
    return this.get(r, c);
  }

  /** The cell's real value, untraced. */
  realValue(r: number, c: number): number {
    return this.v[r][c];
  }

  /** Write a real number into a cell. */
  setReal(r: number, c: number, value: number): void {
    this.set(r, c, value);
  }

  mark(r: number, c: number, state: string): void {
    this.t.emit('grid.mark', { id: this.id, r, c, state });
  }

  setCell(cell: number, value: number): void {
    this.set(this.row(cell), this.col(cell), value);
  }

  markCell(cell: number, state: string): void {
    this.mark(this.row(cell), this.col(cell), state);
  }
}

// -- linked nodes ---------------------------------------------------------------------

/** One node of a linked structure. Create nodes with `TracedNodes.create`. */
export class TracedNode {
  private readonly pool: TracedNodes;
  /** The node's number, in order of creation. */
  readonly id: number;
  private v: number;
  private readonly links = new Map<string, TracedNode | null>();
  private keyList: number[] = [];
  private childList: TracedNode[] = [];

  constructor(pool: TracedNodes, id: number, value: number, keys: readonly number[] = []) {
    this.pool = pool;
    this.id = id;
    this.v = value;
    this.keyList = [...keys];
  }

  /** The node's value. Reading it is recorded; so is writing it. */
  get value(): number {
    this.pool.emit('nodes.read', { node: this.id });
    return this.v;
  }

  set value(value: number) {
    this.v = value;
    this.pool.emit('nodes.value', { node: this.id, value });
  }

  /** The node's value, untraced. */
  peek(): number {
    return this.v;
  }

  /** The node that link `field` points to, or null. Following a link is not recorded. */
  child(field: string): TracedNode | null {
    return this.links.get(field) ?? null;
  }

  setChild(field: string, node: TracedNode | null): void {
    this.links.set(field, node);
    this.pool.emit('nodes.link', { node: this.id, field, to: node === null ? null : node.id });
  }

  get next(): TracedNode | null {
    return this.child('next');
  }

  set next(node: TracedNode | null) {
    this.setChild('next', node);
  }

  get prev(): TracedNode | null {
    return this.child('prev');
  }

  set prev(node: TracedNode | null) {
    this.setChild('prev', node);
  }

  get left(): TracedNode | null {
    return this.child('left');
  }

  set left(node: TracedNode | null) {
    this.setChild('left', node);
  }

  get right(): TracedNode | null {
    return this.child('right');
  }

  set right(node: TracedNode | null) {
    this.setChild('right', node);
  }

  get parent(): TracedNode | null {
    return this.child('parent');
  }

  set parent(node: TracedNode | null) {
    this.setChild('parent', node);
  }

  mark(state: string): void {
    this.pool.emit('nodes.mark', { node: this.id, state });
  }

  /** Show a few characters beside the node: a height, a bound, a count. "" removes them. */
  note(text: string): void {
    this.pool.emit('nodes.note', { node: this.id, text });
  }

  // A node that holds several keys in order, and a child between each two of them: a B-tree node.

  keyCount(): number {
    return this.keyList.length;
  }

  /** Read key `i` of a node created with `createKeys`. */
  key(i: number): number {
    this.pool.emit('nodes.read', { node: this.id, i });
    return this.keyList[i];
  }

  /** Key `i`, untraced. */
  peekKey(i: number): number {
    return this.keyList[i];
  }

  /** A copy of the node's keys, untraced. */
  keys(): number[] {
    return [...this.keyList];
  }

  /** Replace the node's keys. */
  setKeys(keys: readonly number[]): void {
    this.keyList = [...keys];
    this.pool.emit('nodes.keys', { node: this.id, keys: [...keys] });
  }

  childCount(): number {
    return this.childList.length;
  }

  /** Child `i` in order. Following a link is not recorded. */
  childAt(i: number): TracedNode {
    return this.childList[i];
  }

  /** A copy of the node's ordered children, untraced. */
  children(): TracedNode[] {
    return [...this.childList];
  }

  /** Replace the node's ordered children. An empty list makes it a leaf. */
  setChildren(children: readonly TracedNode[]): void {
    this.childList = [...children];
    this.pool.emit('nodes.children', { node: this.id, children: children.map((child) => child.id) });
  }

  /** Paint the node "red" or "black", as a red-black tree does. "" removes the paint. */
  colour(colour: string): void {
    this.pool.emit('nodes.colour', { node: this.id, colour });
  }
}

/** A pool of separately allocated nodes joined by links: a linked list or a tree. */
export class TracedNodes {
  private readonly t: Tracer;
  private readonly id: string;
  private count = 0;

  constructor(t: Tracer, id: string, layout: string) {
    this.t = t;
    this.id = id;
    t.emit('nodes.new', { id, layout });
  }

  /** Record an event about this pool. */
  emit(op: string, fields: Fields): void {
    this.t.emit(op, { id: this.id, ...fields });
  }

  /** Allocate a node. `label` is shown instead of the value if given. */
  create(value: number, label: string | null = null): TracedNode {
    const node = new TracedNode(this, this.count++, value);
    this.emit('nodes.add', { node: node.id, value, label });
    return node;
  }

  /** Allocate a node that holds several keys in order, as a B-tree node does. */
  createKeys(keys: readonly number[]): TracedNode {
    const node = new TracedNode(this, this.count++, 0, keys);
    this.emit('nodes.add', { node: node.id, keys: [...keys] });
    return node;
  }

  /** Release a node that nothing links to any more. */
  free(node: TracedNode): void {
    this.emit('nodes.free', { node: node.id });
  }

  /** Show a named reference to a node. null shows it pointing at nothing. */
  pointer(name: string, node: TracedNode | null): void {
    this.emit('nodes.pointer', { name, node: node === null ? null : node.id });
  }

  /** Stop showing a named reference. */
  drop(name: string): void {
    this.emit('nodes.drop', { name });
  }
}

// -- pegs -----------------------------------------------------------------------------

/** Pegs holding discs of different sizes, as in the Tower of Hanoi. */
export class TracedPegs {
  private readonly t: Tracer;
  private readonly id: string;
  private readonly p: number[][];

  constructor(t: Tracer, id: string, names: readonly string[], discs: number) {
    this.t = t;
    this.id = id;
    this.p = names.map(() => []);
    for (let size = discs; size > 0; size--) {
      this.p[0].push(size);
    }
    t.emit('pegs.new', { id, pegs: [...names], discs });
  }

  /** The number of pegs. */
  count(): number {
    return this.p.length;
  }

  /** The number of discs on a peg. */
  height(peg: number): number {
    return this.p[peg].length;
  }

  /** The size of the top disc on a peg, or 0 if the peg is empty. */
  top(peg: number): number {
    const discs = this.p[peg];
    return discs.length > 0 ? discs[discs.length - 1] : 0;
  }

  /** Move the top disc of one peg to the top of another. A disc may not go on a smaller one. */
  move(source: number, target: number): void {
    const disc = this.top(source);
    if (disc === 0) {
      throw new Error('there is no disc to move');
    }
    const onto = this.top(target);
    if (onto !== 0 && onto < disc) {
      throw new Error('a disc may not go on a smaller one');
    }
    this.p[source].pop();
    this.p[target].push(disc);
    this.t.emit('pegs.move', { id: this.id, from: source, to: target });
  }
}

// -- text -----------------------------------------------------------------------------

/** A string of printable ASCII characters, drawn as a row of tiles. */
export class TracedText {
  private readonly t: Tracer;
  private readonly id: string;
  private s: string;

  constructor(t: Tracer, id: string, text: string) {
    this.t = t;
    this.id = id;
    this.s = text;
    t.emit('text.new', { id, text });
  }

  size(): number {
    return this.s.length;
  }

  get length(): number {
    return this.s.length;
  }

  /** Stop at a position the text does not have, which JavaScript itself would let pass. */
  private check(i: number): void {
    if (!(i in Object(this.s))) {
      throw new RangeError(`position ${i} is outside the text '${this.id}', which has ${this.s.length} characters`);
    }
  }

  /** Character `i`, recorded as a read. */
  get(i: number): string {
    this.check(i);
    this.t.emit('text.get', { id: this.id, i });
    return this.s[i];
  }

  /** Character `i`, untraced. */
  peek(i: number): string {
    return this.s[i];
  }

  /** The whole string, untraced. */
  toString(): string {
    return this.s;
  }

  /** Is character `i` the same as character `j` of `other`? `other` may be this text. */
  equal(i: number, other: TracedText, j: number): boolean {
    this.check(i);
    other.check(j);
    this.t.emit('text.compare', { id: this.id, i, other: other.id, j });
    return this.s[i] === other.s[j];
  }

  /** Draw this text under `under`, with its first character below position `offset`. */
  align(under: TracedText, offset: number): void {
    this.t.emit('text.align', { id: this.id, under: under.id, offset });
  }

  /** Add characters at the end. */
  append(text: string): void {
    this.s += text;
    this.t.emit('text.append', { id: this.id, text });
  }

  /** Remove `count` characters starting at `i` and put `text` in their place. */
  splice(i: number, count: number, text: string): void {
    this.s = this.s.slice(0, i) + text + this.s.slice(i + count);
    this.t.emit('text.splice', { id: this.id, i, count, text });
  }

  /** Replace character `i`. */
  set(i: number, char: string): void {
    this.splice(i, 1, char);
  }

  /** Insert characters before position `i`. */
  insert(i: number, text: string): void {
    this.splice(i, 0, text);
  }

  /** Remove `count` characters starting at `i`. */
  remove(i: number, count: number = 1): void {
    this.splice(i, count, '');
  }

  /** Remove every character. */
  clear(): void {
    this.splice(0, this.s.length, '');
  }

  mark(i: number, state: string): void {
    this.t.emit('text.mark', { id: this.id, i, state });
  }

  /** Highlight the inclusive range lo..hi. lo > hi removes it. */
  range(name: string, lo: number, hi: number): void {
    this.t.emit('text.range', { id: this.id, name, lo, hi });
  }

  /** Show a named index pointer. -1 removes it. */
  pointer(name: string, i: number): void {
    this.t.emit('text.pointer', { id: this.id, name, i });
  }
}

// -- buckets --------------------------------------------------------------------------

interface Entry {
  key: number;
  value: number | null;
  label: string | null;
}

/** The storage of a hash table: numbered buckets, each a list of (key, value) entries. */
export class TracedBuckets {
  private readonly t: Tracer;
  private readonly id: string;
  private b: Entry[][];

  constructor(t: Tracer, id: string, count: number, labels: readonly string[] | null) {
    this.t = t;
    this.id = id;
    this.b = Array.from({ length: count }, () => []);
    if (labels === null) {
      t.emit('buckets.new', { id, count });
    } else {
      t.emit('buckets.new', { id, count, labels: [...labels] });
    }
  }

  /** The number of buckets. */
  count(): number {
    return this.b.length;
  }

  /** The number of entries in a bucket. */
  size(bucket: number): number {
    return this.b[bucket].length;
  }

  /** Record that the bucket is being examined. */
  probe(bucket: number): void {
    this.t.emit('buckets.probe', { id: this.id, bucket });
  }

  /** The key of entry `i` in the bucket, recorded as a read. */
  key(bucket: number, i: number): number {
    this.t.emit('buckets.read', { id: this.id, bucket, i });
    return this.b[bucket][i].key;
  }

  /** The key of entry `i` in the bucket, untraced. */
  peekKey(bucket: number, i: number): number {
    return this.b[bucket][i].key;
  }

  /** The value of entry `i` in the bucket, untraced. */
  value(bucket: number, i: number): number | null {
    return this.b[bucket][i].value;
  }

  /** Add an entry at the end of the bucket. `label` is shown in place of the key. */
  put(bucket: number, key: number, value: number | null = null, label: string | null = null): void {
    this.b[bucket].push({ key, value, label });
    this.t.emit('buckets.put', { id: this.id, bucket, key, value, label });
  }

  setValue(bucket: number, i: number, value: number): void {
    this.b[bucket][i].value = value;
    this.t.emit('buckets.value', { id: this.id, bucket, i, value });
  }

  remove(bucket: number, i: number): void {
    this.b[bucket].splice(i, 1);
    this.t.emit('buckets.remove', { id: this.id, bucket, i });
  }

  mark(bucket: number, state: string): void {
    this.t.emit('buckets.mark', { id: this.id, bucket, state });
  }

  /** Replace the table with `count` empty buckets. Save the entries first. */
  resize(count: number): void {
    this.b = Array.from({ length: count }, () => []);
    this.t.emit('buckets.resize', { id: this.id, count });
  }
}

// -- plane ----------------------------------------------------------------------------

/** Points in two dimensions, optionally over a scalar field such as a fitness landscape. */
export class TracedPlane {
  private readonly t: Tracer;
  private readonly id: string;
  private readonly bounds: [number, number, number, number];
  private readonly xs: number[] = [];
  private readonly ys: number[] = [];

  constructor(t: Tracer, id: string, spec: PlaneSpec) {
    this.t = t;
    this.id = id;
    this.bounds = [spec.x_min, spec.x_max, spec.y_min, spec.y_max];
    t.emit('plane.new', {
      id,
      x_min: spec.x_min,
      x_max: spec.x_max,
      y_min: spec.y_min,
      y_max: spec.y_max,
      x_label: spec.x_label ?? null,
      y_label: spec.y_label ?? null,
    });
  }

  xMin(): number {
    return this.bounds[0];
  }

  xMax(): number {
    return this.bounds[1];
  }

  yMin(): number {
    return this.bounds[2];
  }

  yMax(): number {
    return this.bounds[3];
  }

  /** Show the function f(x, y) over the plane, sampled on a cols-by-rows lattice. Given `lo` and
   * `hi`, colours (and heights) run over that fixed scale, so they mean the same in every field
   * drawn, instead of being fitted to each field's own smallest and largest values. */
  setField(
    cols: number,
    rows: number,
    f: (x: number, y: number) => number,
    relief: boolean = false,
    lo: number | null = null,
    hi: number | null = null,
  ): void {
    if ((lo === null) !== (hi === null)) {
      throw new Error('a fixed scale needs both lo and hi');
    }
    const [xMin, xMax, yMin, yMax] = this.bounds;
    const values: number[] = [];
    for (let r = 0; r < rows; r++) {
      const y = yMin + ((yMax - yMin) * r) / (rows - 1);
      for (let c = 0; c < cols; c++) {
        const x = xMin + ((xMax - xMin) * c) / (cols - 1);
        values.push(f(x, y));
      }
    }
    if (lo === null) {
      this.t.emit('plane.field', { id: this.id, cols, rows, values, relief });
    } else {
      this.t.emit('plane.field', { id: this.id, cols, rows, values, relief, lo, hi });
    }
  }

  /** Add a point and return its number. `shape` is "dot" or "diamond". */
  add(x: number, y: number, label: string | null = null, shape: string = 'dot'): number {
    this.xs.push(x);
    this.ys.push(y);
    const point = this.xs.length - 1;
    this.t.emit('plane.add', { id: this.id, point, x, y, label, shape });
    return point;
  }

  x(point: number): number {
    return this.xs[point];
  }

  y(point: number): number {
    return this.ys[point];
  }

  move(point: number, x: number, y: number): void {
    this.xs[point] = x;
    this.ys[point] = y;
    this.t.emit('plane.move', { id: this.id, point, x, y });
  }

  remove(point: number): void {
    this.t.emit('plane.remove', { id: this.id, points: [point] });
  }

  /** Remove several points in one step. */
  removeAll(points: readonly number[]): void {
    this.t.emit('plane.remove', { id: this.id, points: [...points] });
  }

  mark(point: number, state: string): void {
    this.t.emit('plane.mark', { id: this.id, points: [point], state });
  }

  /** Give several points the same state in one step. */
  markAll(points: readonly number[], state: string): void {
    this.t.emit('plane.mark', { id: this.id, points: [...points], state });
  }

  group(point: number, group: number | null): void {
    this.t.emit('plane.group', { id: this.id, point, group });
  }

  /** Record that the function being optimised was evaluated at the point. */
  probe(point: number): void {
    this.t.emit('plane.probe', { id: this.id, point });
  }

  /** Record that two points are being compared, measured or combined. */
  pair(a: number, b: number): void {
    this.t.emit('plane.pair', { id: this.id, a, b });
  }

  /** Draw a named line through the positions, replacing any earlier one of that name. With
   * `fill` the region it encloses is shaded in its colour; a filled path is always closed. */
  path(
    name: string,
    points: readonly (readonly [number, number])[],
    closed: boolean = false,
    state: string | null = null,
    fill: boolean = false,
  ): void {
    const positions = points.map(([x, y]) => [x, y]);
    if (fill) {
      this.t.emit('plane.path', { id: this.id, name, points: positions, closed: true, state, fill: true });
    } else {
      this.t.emit('plane.path', { id: this.id, name, points: positions, closed, state });
    }
  }

  /** Add one more position to the end of a named line. */
  extend(name: string, x: number, y: number): void {
    this.t.emit('plane.extend', { id: this.id, name, x, y });
  }
}

// -- plot -----------------------------------------------------------------------------

/** A line chart of numbers the algorithm produces as it runs. */
export class TracedPlot {
  private readonly t: Tracer;
  private readonly id: string;

  constructor(t: Tracer, id: string, series: readonly string[], xLabel: string | null, yLabel: string | null, options: PlotOptions) {
    this.t = t;
    this.id = id;
    const fields: Fields = { id, series: [...series], x_label: xLabel, y_label: yLabel };
    if (options.logY) {
      fields.y_scale = 'log';
    }
    if (options.yRange !== undefined) {
      fields.y_min = options.yRange[0];
      fields.y_max = options.yRange[1];
    }
    const steps = options.steps ?? [];
    if (steps.length > 0) {
      const unknown = steps.find((name) => !series.includes(name));
      if (unknown !== undefined) {
        throw new Error(`no series named '${unknown}'`);
      }
      fields.styles = series.map((name) => (steps.includes(name) ? 'step' : 'line'));
    }
    t.emit('plot.new', fields);
  }

  add(series: string, x: number, y: number): void {
    this.t.emit('plot.add', { id: this.id, series, x, y });
  }

  /** Draw a named horizontal line at height `y`, such as a threshold or a target, replacing any
   * earlier one of that name. `null` removes it. */
  reference(name: string, y: number | null): void {
    this.t.emit('plot.reference', { id: this.id, name, y });
  }
}

// -- network --------------------------------------------------------------------------

/** A picture of a layered, fully connected neural network.
 *
 * The network's numbers live in the algorithm's own arrays; this shows them. Layer 0 is the
 * inputs. `weights[j][i]` is the weight from neuron i of the layer before to neuron j. */
export class TracedNet {
  private readonly t: Tracer;
  private readonly id: string;

  constructor(t: Tracer, id: string, layers: readonly number[], inputs: readonly string[] | null, outputs: readonly string[] | null) {
    this.t = t;
    this.id = id;
    t.emit('net.new', { id, layers: [...layers], inputs, outputs });
  }

  /** Show the weights and biases of the connections into `layer`. */
  setWeights(layer: number, weights: readonly (readonly number[])[], biases: readonly number[]): void {
    this.t.emit('net.weights', { id: this.id, layer, weights: weights.map((row) => [...row]), biases: [...biases] });
  }

  /** Show the outputs of the neurons in `layer`. */
  activate(layer: number, values: readonly number[]): void {
    this.t.emit('net.activate', { id: this.id, layer, values: [...values] });
  }

  /** Show the error signal at the neurons in `layer`. */
  error(layer: number, values: readonly number[]): void {
    this.t.emit('net.error', { id: this.id, layer, values: [...values] });
  }

  /** Stop showing outputs and error signals, ready for the next example. */
  clear(): void {
    this.t.emit('net.clear', { id: this.id });
  }
}

// -- sequences ------------------------------------------------------------------------

/** What every sequence panel has: integers, or short strings for the `symbol` kinds. */
abstract class TracedSeq<T extends number | string> {
  protected readonly t: Tracer;
  protected readonly id: string;
  protected readonly items: T[] = [];

  constructor(t: Tracer, id: string, kind: string, of: string | null) {
    this.t = t;
    this.id = id;
    t.emit('seq.new', { id, kind, of });
  }

  size(): number {
    return this.items.length;
  }

  empty(): boolean {
    return this.items.length === 0;
  }
}

/** A first-in, first-out queue. */
export class TracedQueue<T extends number | string> extends TracedSeq<T> {
  constructor(t: Tracer, id: string, of: string | null) {
    super(t, id, 'queue', of);
  }

  push(value: T): void {
    this.items.push(value);
    this.t.emit('seq.push_back', { id: this.id, value });
  }

  pop(): T {
    const value = this.items.shift()!;
    this.t.emit('seq.pop_front', { id: this.id });
    return value;
  }

  front(): T {
    return this.items[0];
  }
}

/** A last-in, first-out stack. */
export class TracedStack<T extends number | string> extends TracedSeq<T> {
  constructor(t: Tracer, id: string, of: string | null) {
    super(t, id, 'stack', of);
  }

  push(value: T): void {
    this.items.push(value);
    this.t.emit('seq.push_back', { id: this.id, value });
  }

  pop(): T {
    const value = this.items.pop()!;
    this.t.emit('seq.pop_back', { id: this.id });
    return value;
  }

  top(): T {
    return this.items[this.items.length - 1];
  }
}

/** A growing list, for showing output such as a visiting order. */
export class TracedList<T extends number | string> extends TracedSeq<T> {
  constructor(t: Tracer, id: string, of: string | null) {
    super(t, id, 'list', of);
  }

  append(value: T): void {
    this.items.push(value);
    this.t.emit('seq.push_back', { id: this.id, value });
  }

  get(i: number): T {
    return this.items[i];
  }

  /** The contents, untraced. */
  toArray(): T[] {
    return [...this.items];
  }
}

/** A queue that always pops the value with the smallest priority.
 *
 * Ties go to the smaller value (strings by character code), then to the earlier push, in every
 * language. */
export class TracedPriorityQueue<T extends number | string> extends TracedSeq<T> {
  private readonly priorities: number[] = [];

  constructor(t: Tracer, id: string, of: string | null) {
    super(t, id, 'priority', of);
  }

  push(value: T, priority: number): void {
    let i = 0;
    while (
      i < this.items.length &&
      (this.priorities[i] < priority || (this.priorities[i] === priority && this.items[i] <= value))
    ) {
      i++;
    }
    this.items.splice(i, 0, value);
    this.priorities.splice(i, 0, priority);
    this.t.emit('seq.insert', { id: this.id, i, value, priority });
  }

  pop(): T {
    this.priorities.shift();
    const value = this.items.shift()!;
    this.t.emit('seq.pop_front', { id: this.id });
    return value;
  }

  minPriority(): number {
    return this.priorities[0];
  }
}
