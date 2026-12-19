// Log template mining with a Drain-style parse tree. Each log line is split into tokens and routed
// down a tree of fixed depth: first by its number of tokens, then by its first few tokens (a token
// holding a digit is routed as the wildcard <*>, since it is probably a variable). The leaf it reaches
// holds a short list of templates of that length. The line joins the most similar template if the share
// of positions where the two agree reaches a threshold, and every position where they differ becomes
// <*>; otherwise the line starts a new template. Wildcards in a template count as neither agreeing nor
// differing, as in the original algorithm.
import type { TracedGraph, TracedGrid, Tracer } from '#algoviz';

const WILDCARD = '<*>';
const LINE = 0; // the rows of the comparison table
const TEMPLATE = 1;

function hasDigit(token: string): boolean {
  return [...token].some((ch) => ch >= '0' && ch <= '9');
}

function words(line: string): string[] {
  return line.split(/\s+/).filter((w) => w !== '');
}

/** How many positions agree, and how many of the template's tokens are wildcards. */
function similarity(template: string[], tokens: string[]): [number, number] {
  let same = 0;
  let wildcards = 0;
  for (let k = 0; k < Math.min(template.length, tokens.length); k++) {
    const a = template[k];
    if (a === WILDCARD) {
      wildcards += 1;
    } else if (a === tokens[k]) {
      same += 1;
    }
  }
  return [same, wildcards];
}

class Miner {
  depth: number; // how many leading tokens route a line
  threshold: number; // in percent
  t: Tracer;
  tree: TracedGraph;
  root: number;
  children: Map<number, Map<string, number>>; // tree node -> key -> child
  groups = new Map<number, number[]>(); // leaf node -> the templates in it
  templates: string[][] = [];
  counts: number[] = [];
  templateNode: number[] = []; // the tree node drawn for each template
  compare: TracedGrid;
  shown: string[][];
  marks: string[][];
  lit: number[] = []; // the tree nodes marked for the current line
  splitNoted = false;
  shownTemplate: string | null = null; // the template the variables show

  constructor(depth: number, threshold: number, width: number, t: Tracer) {
    this.depth = depth;
    this.threshold = threshold;
    this.t = t;
    this.tree = t.emptyGraph('parse tree', true, 'layers-down');
    this.root = this.tree.addNode('root');
    this.children = new Map([[this.root, new Map<string, number>()]]);
    this.compare = t.table('compare', ['line', 'template'], [...Array(width).keys()].map((k) => String(k + 1)));
    this.shown = [new Array<string>(width).fill(''), new Array<string>(width).fill('')];
    this.marks = [new Array<string>(width).fill('idle'), new Array<string>(width).fill('idle')];
  }

  /** Put tokens in one row of the comparison table, changing only cells that differ. */
  showRow(row: number, tokens: string[]): void {
    for (let k = 0; k < this.shown[row].length; k++) {
      const text = k < tokens.length ? tokens[k] : '';
      if (text !== this.shown[row][k]) {
        if (text === '') {
          this.compare.clear(row, k);
        } else {
          this.compare.setText(row, k, text);
        }
        this.shown[row][k] = text;
      }
      if (text === '') {
        this.markCell(row, k, 'idle');
      }
    }
  }

  /** Show template `number` (-1 for none) in the variables, if it changes. */
  showTemplate(number: number): void {
    const text = number < 0 ? null : `T${number + 1}: ${this.templates[number].join(' ')}`;
    if (text !== this.shownTemplate) {
      this.t.set('template', text);
      this.shownTemplate = text;
    }
  }

  markCell(row: number, k: number, state: string): void {
    if (this.marks[row][k] !== state) {
      this.compare.mark(row, k, state);
      this.marks[row][k] = state;
    }
  }

  light(node: number): void {
    this.tree.markNode(node, 'active');
    this.lit.push(node);
  }

  /** The child of a tree node under `key`, made if it is new. */
  child(node: number, key: string): number {
    const below = this.children.get(node)!;
    let made = below.get(key);
    if (made === undefined) {
      made = this.tree.addNode(key);
      this.tree.addEdge(node, made);
      below.set(key, made);
      this.children.set(made, new Map<string, number>());
    }
    return made;
  }

  /** Walk from the root to the leaf for these tokens, making nodes as needed. */
  route(tokens: string[]): number {
    const key = `len ${tokens.length}`;
    if (!this.children.get(this.root)!.has(key) && this.templates.length > 0) {
      this.t.note(`The first line with ${tokens.length} tokens: it can only join a template of the same length`);
    }
    let node = this.child(this.root, key);
    this.light(node);
    for (const token of tokens.slice(0, this.depth)) {
      node = this.child(node, hasDigit(token) ? WILDCARD : token);
      this.light(node);
    }
    if (!this.groups.has(node)) {
      this.groups.set(node, []);
    }
    return node;
  }

  /** Parse one line and return the number of the template it joins. */
  add(line: string): number {
    for (const node of this.lit) {
      this.tree.markNode(node, 'idle');
    }
    this.lit = [];
    const tokens = words(line);
    this.showRow(LINE, tokens);
    for (let k = 0; k < tokens.length; k++) {
      this.markCell(LINE, k, k < this.depth ? 'active' : 'idle');
    }
    const leaf = this.route(tokens);
    const group = this.groups.get(leaf)!;
    if (group.length === 0) {
      this.showRow(TEMPLATE, []);
      this.showTemplate(-1);
      this.t.set('similarity', 'no template in this leaf yet');
    }
    let best = -1;
    let bestSame = -1;
    let bestWildcards = -1;
    for (const number of group) {
      const template = this.templates[number];
      this.showRow(TEMPLATE, template);
      this.showTemplate(number);
      for (let k = 0; k < template.length; k++) {
        if (template[k] === WILDCARD) {
          this.markCell(TEMPLATE, k, 'frontier');
        } else {
          this.markCell(TEMPLATE, k, template[k] === tokens[k] ? 'done' : 'rejected');
        }
      }
      const [same, wildcards] = similarity(template, tokens);
      this.t.set('similarity', `T${number + 1}: ${same}/${tokens.length} = ${Math.floor((same * 100) / tokens.length)}%`);
      if (same > bestSame || (same === bestSame && wildcards > bestWildcards)) {
        best = number;
        bestSame = same;
        bestWildcards = wildcards;
      }
    }
    if (best >= 0 && bestSame * 100 >= this.threshold * tokens.length) {
      this.counts[best] += 1;
      const template = this.templates[best];
      let changed = false;
      for (let k = 0; k < template.length; k++) {
        if (template[k] !== WILDCARD && template[k] !== tokens[k]) {
          template[k] = WILDCARD;
          changed = true;
        }
      }
      if (changed) {
        this.showRow(TEMPLATE, template);
        for (let k = 0; k < template.length; k++) {
          if (template[k] === WILDCARD) {
            this.markCell(TEMPLATE, k, 'frontier');
          }
        }
        this.t.note(`T${best + 1} absorbs the line: the positions that differ become ${WILDCARD}`);
      }
    } else {
      if (best >= 0 && !this.splitNoted) {
        this.splitNoted = true;
        this.t.note(`No template in this leaf reaches ${this.threshold}%: the line starts a new one`);
      }
      best = this.templates.length;
      this.templates.push([...tokens]);
      this.counts.push(1);
      group.push(best);
      const node = this.tree.addNode(`T${best + 1}`);
      this.tree.addEdge(leaf, node);
      this.templateNode.push(node);
    }
    this.showTemplate(best);
    this.tree.setValue(this.templateNode[best], this.counts[best]);
    this.light(this.templateNode[best]);
    return best;
  }
}

/** Parse every line; return the template each line joined. */
function mine(lines: string[], depth: number, threshold: number, t: Tracer): number[] {
  const width = Math.max(...lines.map((line) => words(line).length));
  const miner = new Miner(depth, threshold, width, t);
  t.set('threshold', `${threshold}%`);
  const joined: number[] = [];
  for (const [k, line] of lines.entries()) {
    t.set('line', `${k + 1} of ${lines.length}: ${words(line).join(' ')}`);
    joined.push(miner.add(line));
  }
  const listing = t.symbolList('templates');
  for (const [k, template] of miner.templates.entries()) {
    listing.append(`T${k + 1} (${miner.counts[k]}): ${template.join(' ')}`);
  }
  t.note(`${lines.length} lines, ${miner.templates.length} templates at a threshold of ${threshold}%`);
  return joined;
}

export function run(input: { lines: string[]; depth: number; threshold: number }, t: Tracer): void {
  t.legend('active', 'Route');
  t.legend('done', 'Agrees');
  t.legend('rejected', 'Differs');
  t.legend('frontier', 'Wildcard');
  mine(input.lines, input.depth, input.threshold, t);
}
