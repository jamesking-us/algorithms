// An R-tree: rectangles grouped into nodes of bounded size, each node holding the bounding box of its group, so that a search visits only nodes whose box meets the query.
import type { PlaneSpec, TracedNode, TracedNodes, TracedPlane, Tracer } from '#algoviz';

type Rect = [number, number, number, number]; // x_lo, y_lo, x_hi, y_hi

function area(r: Rect): number {
  return (r[2] - r[0]) * (r[3] - r[1]);
}

function union(a: Rect, b: Rect): Rect {
  return [Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.max(a[2], b[2]), Math.max(a[3], b[3])];
}

/** How much the box's area grows if it has to cover r as well. */
function enlargement(box: Rect, r: Rect): number {
  return area(union(box, r)) - area(box);
}

/** Whether two rectangles share a point; touching edges count. */
function overlaps(a: Rect, b: Rect): boolean {
  return a[0] <= b[2] && b[0] <= a[2] && a[1] <= b[3] && b[1] <= a[3];
}

function corners(r: Rect): [number, number][] {
  return [[r[0], r[1]], [r[2], r[1]], [r[2], r[3]], [r[0], r[3]]];
}

/** A node of the R-tree: up to `capacity` entries, rectangles in a leaf and nodes above. */
class Node {
  readonly number: number;
  readonly name: string;
  readonly leaf: boolean;
  readonly box: TracedNode; // how the node is drawn in the tree
  entries: number[] = []; // rectangle numbers in a leaf, node numbers above
  parent: Node | null = null;
  mbr: Rect = [0, 0, 0, 0]; // the bounding box of the entries

  constructor(number: number, leaf: boolean, box: TracedNode) {
    this.number = number;
    this.name = `N${number + 1}`;
    this.leaf = leaf;
    this.box = box;
  }
}

/**
 * Guttman's R-tree with the quadratic split.
 *
 * A node holds at most `capacity` entries and, unless it is the root, at least
 * `capacity // 2`. A new rectangle goes down to the leaf whose box grows least to take it.
 * A node that overflows is split in two, and the split may climb to the root, which is how
 * the tree grows taller: from the top, so that every leaf stays at the same depth.
 */
export class RTree {
  private readonly t: Tracer;
  private readonly plane: TracedPlane;
  private readonly capacity: number;
  private readonly minimum: number;
  private readonly tree: TracedNodes;
  private readonly rects: Rect[] = [];
  private readonly items: TracedNode[] = []; // each rectangle's box in the tree
  private readonly points: number[] = []; // each rectangle's label in the plane
  private readonly nodes: Node[] = [];
  private root: Node;
  private marked: TracedNode[] = []; // boxes the last operation marked
  private found: number[] = []; // rectangles the last search found
  private skipped: Node[] = []; // nodes the last search skipped

  constructor(t: Tracer, plane: TracedPlane, capacity: number) {
    this.t = t;
    this.plane = plane;
    this.capacity = capacity;
    this.minimum = Math.floor(capacity / 2);
    this.tree = t.nodes('tree', 'tree');
    this.root = this.newNode(true);
    this.tree.pointer('root', this.root.box);
    t.legend('frontier', 'Node box');
  }

  private newNode(leaf: boolean): Node {
    const number = this.nodes.length;
    const node = new Node(number, leaf, this.tree.create(number, `N${number + 1}`));
    this.nodes.push(node);
    return node;
  }

  private entryRect(node: Node, entry: number): Rect {
    return node.leaf ? this.rects[entry] : this.nodes[entry].mbr;
  }

  private entryBox(node: Node, entry: number): TracedNode {
    return node.leaf ? this.items[entry] : this.nodes[entry].box;
  }

  private entryName(node: Node, entry: number): string {
    return node.leaf ? `R${entry + 1}` : this.nodes[entry].name;
  }

  // -- insertion -------------------------------------------------------------------

  insert(r: Rect): void {
    this.clearMarks();
    const i = this.rects.length;
    this.rects.push(r);
    this.plane.path(`R${i + 1}`, corners(r), true);
    this.points.push(this.plane.add((r[0] + r[2]) / 2, (r[1] + r[3]) / 2, `R${i + 1}`));
    this.items.push(this.tree.create(i, `R${i + 1}`));
    const leaf = this.chooseLeaf(r);
    leaf.entries.push(i);
    this.show(leaf);
    const sibling = leaf.entries.length > this.capacity ? this.split(leaf) : null;
    this.adjust(leaf, sibling);
  }

  /** From the root down, take the child whose box grows least; on a tie the smaller box, then the first. */
  private chooseLeaf(r: Rect): Node {
    let node = this.root;
    this.mark(node.box, 'active');
    while (!node.leaf) {
      let best = -1;
      let bestGrowth = 0;
      let bestArea = 0;
      const growths: string[] = [];
      for (const child of node.entries) {
        const mbr = this.nodes[child].mbr;
        const growth = enlargement(mbr, r);
        growths.push(`${this.nodes[child].name} +${growth}`);
        if (best < 0 || growth < bestGrowth || (growth === bestGrowth && area(mbr) < bestArea)) {
          best = child;
          bestGrowth = growth;
          bestArea = area(mbr);
        }
      }
      this.t.note(`Choose a child of ${node.name} by growth in area: ${growths.join(', ')}`);
      node = this.nodes[best];
      this.mark(node.box, 'active');
    }
    return node;
  }

  /** Quadratic split: the two entries that would waste the most space together start two groups. */
  private split(node: Node): Node {
    const entries = node.entries;
    let seedA = -1;
    let seedB = -1;
    let worst = 0;
    for (let a = 0; a < entries.length; a++) {
      for (let b = a + 1; b < entries.length; b++) {
        const ra = this.entryRect(node, entries[a]);
        const rb = this.entryRect(node, entries[b]);
        const waste = area(union(ra, rb)) - area(ra) - area(rb);
        if (seedA < 0 || waste > worst) {
          seedA = a;
          seedB = b;
          worst = waste;
        }
      }
    }
    this.t.note(`${node.name} has ${entries.length} entries, one too many: split it. `
      + `${this.entryName(node, entries[seedA])} and ${this.entryName(node, entries[seedB])} `
      + `would waste the most area in one box (${worst}): they start the two groups`);
    const groupA = [entries[seedA]];
    const groupB = [entries[seedB]];
    let boxA = this.entryRect(node, entries[seedA]);
    let boxB = this.entryRect(node, entries[seedB]);
    const rest = entries.filter((_, k) => k !== seedA && k !== seedB);
    while (rest.length > 0) {
      // A group that needs every remaining entry to reach the minimum takes them all.
      if (groupA.length + rest.length === this.minimum) {
        groupA.push(...rest);
        for (const e of rest) {
          boxA = union(boxA, this.entryRect(node, e));
        }
        break;
      }
      if (groupB.length + rest.length === this.minimum) {
        groupB.push(...rest);
        for (const e of rest) {
          boxB = union(boxB, this.entryRect(node, e));
        }
        break;
      }
      // Next, the entry that cares most which group it joins.
      let pick = 0;
      let bestGap = -1;
      rest.forEach((e, k) => {
        const gap = Math.abs(enlargement(boxA, this.entryRect(node, e)) - enlargement(boxB, this.entryRect(node, e)));
        if (gap > bestGap) {
          pick = k;
          bestGap = gap;
        }
      });
      const e = rest.splice(pick, 1)[0];
      const r = this.entryRect(node, e);
      const growA = enlargement(boxA, r);
      const growB = enlargement(boxB, r);
      let toA: boolean;
      if (growA !== growB) {
        toA = growA < growB; // the group whose box grows less
      } else if (area(boxA) !== area(boxB)) {
        toA = area(boxA) < area(boxB); // then the smaller box
      } else {
        toA = groupA.length <= groupB.length; // then the smaller group
      }
      if (toA) {
        groupA.push(e);
        boxA = union(boxA, r);
      } else {
        groupB.push(e);
        boxB = union(boxB, r);
      }
    }
    const sibling = this.newNode(node.leaf);
    node.entries = groupA;
    sibling.entries = groupB;
    this.show(node);
    this.show(sibling);
    return sibling;
  }

  /** Walk back up: each parent's box grows to cover its children, and takes in the sibling of a split. */
  private adjust(node: Node, sibling: Node | null): void {
    while (node !== this.root) {
      const parent = node.parent!;
      if (sibling !== null) {
        parent.entries.push(sibling.number);
      }
      this.show(parent);
      sibling = parent.entries.length > this.capacity ? this.split(parent) : null;
      node = parent;
    }
    if (sibling !== null) {
      // The root split: a new root above the two halves makes the tree one level taller.
      this.t.note('The root split: a new root holds the two halves, and every leaf is one level deeper');
      const root = this.newNode(false);
      root.entries = [node.number, sibling.number];
      this.root = root;
      this.show(root);
      this.tree.pointer('root', root.box);
    }
  }

  /** Recompute a node's box from its entries and redraw it, in the plane and in the tree. */
  private show(node: Node): void {
    let box = this.entryRect(node, node.entries[0]);
    for (const e of node.entries.slice(1)) {
      box = union(box, this.entryRect(node, e));
    }
    node.mbr = box;
    if (!node.leaf) {
      for (const e of node.entries) {
        this.nodes[e].parent = node;
      }
    }
    this.plane.path(node.name, corners(box), true, 'frontier');
    node.box.setChildren(node.entries.map((e) => this.entryBox(node, e)));
  }

  // -- search ----------------------------------------------------------------------

  /** Every rectangle that meets q: only nodes whose box meets q are opened. */
  search(q: Rect): number[] {
    this.clearMarks();
    this.t.note('Search: open only the nodes whose box meets the query');
    this.plane.path('query', corners(q), true, 'target');
    const found: number[] = [];
    this.mark(this.root.box, 'active');
    this.searchIn(this.root, q, found);
    this.found = found;
    this.t.set('found', found.length);
    return found;
  }

  private searchIn(node: Node, q: Rect, found: number[]): void {
    for (const e of node.entries) {
      const r = this.entryRect(node, e);
      if (!overlaps(r, q)) {
        this.mark(this.entryBox(node, e), 'rejected'); // nothing inside this box can meet q
        if (node.leaf) {
          this.plane.mark(this.points[e], 'rejected');
        } else {
          this.skipped.push(this.nodes[e]);
          this.plane.path(this.nodes[e].name, corners(r), true, 'rejected');
        }
      } else if (node.leaf) {
        this.mark(this.items[e], 'path');
        this.plane.mark(this.points[e], 'path');
        this.plane.path(`R${e + 1}`, corners(r), true, 'path');
        found.push(e);
      } else {
        this.mark(this.nodes[e].box, 'active');
        this.searchIn(this.nodes[e], q, found);
      }
    }
  }

  private mark(box: TracedNode, state: string): void {
    box.mark(state);
    this.marked.push(box);
  }

  /** Undo what the last operation marked, in the tree and in the plane. */
  private clearMarks(): void {
    for (const box of this.marked) {
      box.mark('idle');
    }
    this.marked = [];
    if (this.found.length > 0 || this.skipped.length > 0) {
      this.plane.markAll(this.points, 'idle');
    }
    for (const e of this.found) {
      this.plane.path(`R${e + 1}`, corners(this.rects[e]), true);
    }
    for (const node of this.skipped) {
      this.plane.path(node.name, corners(node.mbr), true, 'frontier');
    }
    this.found = [];
    this.skipped = [];
  }
}

interface Input {
  plane: PlaneSpec;
  capacity: number;
  rectangles: Rect[];
  searches: Rect[];
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('plane', input.plane);
  const tree = new RTree(t, plane, input.capacity);
  for (const r of input.rectangles) {
    tree.insert([r[0], r[1], r[2], r[3]]);
  }
  for (const q of input.searches) {
    tree.search([q[0], q[1], q[2], q[3]]);
  }
}
