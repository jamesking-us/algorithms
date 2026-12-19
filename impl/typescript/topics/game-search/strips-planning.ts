// STRIPS planning in the blocks world. A state is the set of facts that are true, such as
// on(A,B) or clear(C). An action applies when its preconditions are all true, and then deletes
// some facts and adds others. A breadth-first search forward from the start state finds a shortest
// sequence of actions after which every goal fact is true.
import type { TracedGrid, TracedNode, TracedNodes, Tracer } from '#algoviz';

// Rows of the facts table.
const GOAL = 0;
const STATE = 1;
const TRUE = '✓';

class Action {
  readonly name: string;
  readonly pre: number[];
  readonly add: number[];
  readonly delete: number[];
  readonly preMask: number;
  readonly addMask: number;
  readonly deleteMask: number;

  constructor(name: string, pre: number[], add: number[], del: number[]) {
    this.name = name;
    this.pre = pre;
    this.add = add;
    this.delete = del;
    this.preMask = mask(pre);
    this.addMask = mask(add);
    this.deleteMask = mask(del);
  }
}

/** A set of facts as the bits of an integer. */
function mask(facts: number[]): number {
  let bits = 0;
  for (const f of facts) {
    bits |= 1 << f;
  }
  return bits;
}

/** The facts and actions of the blocks world for the given blocks, and a hand that holds one block. */
class BlocksWorld {
  readonly blocks: string[];
  readonly facts: string[] = [];
  readonly actions: Action[] = [];

  constructor(blocks: string[]) {
    this.blocks = blocks;
    for (const x of blocks) {
      for (const y of blocks) {
        if (x !== y) {
          this.facts.push(`on(${x},${y})`);
        }
      }
    }
    for (const kind of ['ontable', 'clear', 'holding']) {
      for (const x of blocks) {
        this.facts.push(`${kind}(${x})`);
      }
    }
    this.facts.push('handempty');
    const f = (name: string): number => this.fact(name);
    for (const x of blocks) {
      this.actions.push(
        new Action(
          `pickup(${x})`,
          [f(`clear(${x})`), f(`ontable(${x})`), f('handempty')],
          [f(`holding(${x})`)],
          [f(`ontable(${x})`), f(`clear(${x})`), f('handempty')],
        ),
      );
    }
    for (const x of blocks) {
      this.actions.push(
        new Action(
          `putdown(${x})`,
          [f(`holding(${x})`)],
          [f(`ontable(${x})`), f(`clear(${x})`), f('handempty')],
          [f(`holding(${x})`)],
        ),
      );
    }
    for (const x of blocks) {
      for (const y of blocks) {
        if (x !== y) {
          this.actions.push(
            new Action(
              `stack(${x},${y})`,
              [f(`holding(${x})`), f(`clear(${y})`)],
              [f(`on(${x},${y})`), f(`clear(${x})`), f('handempty')],
              [f(`holding(${x})`), f(`clear(${y})`)],
            ),
          );
        }
      }
    }
    for (const x of blocks) {
      for (const y of blocks) {
        if (x !== y) {
          this.actions.push(
            new Action(
              `unstack(${x},${y})`,
              [f(`on(${x},${y})`), f(`clear(${x})`), f('handempty')],
              [f(`holding(${x})`), f(`clear(${y})`)],
              [f(`on(${x},${y})`), f(`clear(${x})`), f('handempty')],
            ),
          );
        }
      }
    }
  }

  fact(name: string): number {
    return this.facts.indexOf(name);
  }

  /** The state of towers listed bottom to top, with the hand empty. */
  fromTowers(towers: string[][]): number {
    const facts = [this.fact('handempty')];
    for (const tower of towers) {
      facts.push(this.fact(`ontable(${tower[0]})`));
      for (let i = 0; i + 1 < tower.length; i++) {
        facts.push(this.fact(`on(${tower[i + 1]},${tower[i]})`));
      }
      facts.push(this.fact(`clear(${tower[tower.length - 1]})`));
    }
    return mask(facts);
  }

  /** A state as its towers, bottom to top, and the block in the hand in brackets: "AC (B)". */
  describe(state: number): string {
    const towers: string[] = [];
    for (const x of this.blocks) {
      if (((state >> this.fact(`ontable(${x})`)) & 1) !== 0) {
        let tower = x;
        let top = x;
        while (true) {
          const above = this.blocks.filter((y) => y !== top && ((state >> this.fact(`on(${y},${top})`)) & 1) !== 0);
          if (above.length === 0) {
            break;
          }
          top = above[0];
          tower += top;
        }
        towers.push(tower);
      }
    }
    for (const x of this.blocks) {
      if (((state >> this.fact(`holding(${x})`)) & 1) !== 0) {
        towers.push(`(${x})`);
      }
    }
    return towers.join(' ');
  }
}

class Planner {
  readonly world: BlocksWorld;
  readonly t: Tracer;
  readonly table: TracedGrid;
  readonly tree: TracedNodes;
  shown = 0; // the state the table's state row shows

  constructor(world: BlocksWorld, t: Tracer) {
    this.world = world;
    this.t = t;
    this.table = t.table('facts', ['goal', 'state'], world.facts);
    this.tree = t.nodes('search', 'tree');
  }

  /** Make the state row show `state`, changing only the facts that differ. */
  show(state: number): void {
    for (let f = 0; f < this.world.facts.length; f++) {
      const now = (state >> f) & 1;
      const before = (this.shown >> f) & 1;
      if (now !== 0 && before === 0) {
        this.table.setText(STATE, f, TRUE);
      } else if (before !== 0 && now === 0) {
        this.table.clear(STATE, f);
      }
    }
    this.shown = state;
  }

  /** Breadth-first search from `start` to a state containing every fact of `goal`. */
  search(start: number, goal: number): Action[] | null {
    for (let f = 0; f < this.world.facts.length; f++) {
      if (((goal >> f) & 1) !== 0) {
        this.table.setText(GOAL, f, TRUE);
      }
    }
    const root = this.tree.create(0, this.world.describe(start));
    this.tree.pointer('start', root);
    const views = new Map<number, TracedNode>([[start, root]]);
    const cameFrom = new Map<number, [number, Action]>();
    const frontier = [start];
    let head = 0;
    root.mark('frontier');
    let expanded = 0;
    while (head < frontier.length) {
      const state = frontier[head++];
      const view = views.get(state)!;
      view.mark('active');
      this.show(state);
      expanded += 1;
      this.t.set('expanded', expanded);
      if ((state & goal) === goal) {
        return this.plan(start, state, cameFrom, views);
      }
      for (const action of this.world.actions) {
        if ((state & action.preMask) !== action.preMask) {
          continue; // a precondition is false
        }
        const after = (state & ~action.deleteMask) | action.addMask;
        if (views.has(after)) {
          continue; // reached already, by a plan no longer than this one
        }
        const child = this.tree.create(views.size, this.world.describe(after));
        view.setChild(action.name, child);
        child.mark('frontier');
        views.set(after, child);
        cameFrom.set(after, [state, action]);
        frontier.push(after);
      }
      view.mark('visited');
    }
    this.t.note('Every reachable state has been expanded and none satisfies the goal: there is no plan');
    return null;
  }

  /** Follow the search tree back from the goal state, then carry the plan out from the start. */
  plan(start: number, end: number, cameFrom: Map<number, [number, Action]>, views: Map<number, TracedNode>): Action[] {
    const actions: Action[] = [];
    let state = end;
    while (state !== start) {
      views.get(state)!.mark('path');
      const [previous, action] = cameFrom.get(state)!;
      state = previous;
      actions.push(action);
    }
    views.get(start)!.mark('path');
    actions.reverse();
    this.t.note(`${this.world.describe(end)} satisfies the goal: a plan of ${actions.length} actions. Now carry it out`);
    this.show(start);
    state = start;
    for (const action of actions) {
      this.t.set('action', action.name);
      for (const f of action.pre) {
        this.table.get(STATE, f); // every precondition holds
      }
      for (const f of action.delete) {
        this.table.clear(STATE, f);
      }
      for (const f of action.add) {
        this.table.setText(STATE, f, TRUE);
      }
      state = (state & ~action.deleteMask) | action.addMask;
    }
    this.shown = state;
    this.t.set('action', null);
    return actions;
  }
}

interface Input {
  blocks: string[];
  start: string[][];
  goal: string[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'In the queue');
  t.legend('visited', 'Expanded');
  t.legend('active', 'Expanding');
  t.legend('path', 'Plan');
  const world = new BlocksWorld(input.blocks);
  const goal = mask(input.goal.map((name) => world.fact(name)));
  new Planner(world, t).search(world.fromTowers(input.start), goal);
}
