// Hierarchical task network planning in a small travel domain. The planner is given a task, not a
// goal: travel(home, office). A compound task is decomposed by the first of its methods whose
// precondition holds into subtasks, and those in turn, until only primitive actions remain; each action
// is applied to the state when its preconditions hold. If a later task cannot be done, the planner
// backtracks to the latest choice and tries that task's next method. For contrast, a breadth-first
// search over the same primitive actions, with no methods to guide it, looks for any sequence that
// reaches the destination.
import type { TracedGrid, TracedNode, TracedNodes, TracedStack, Tracer } from '#algoviz';

// The columns of the state table.
const AT = 0;
const CASH = 1;
const TICKET = 2;
const METHODS = ['by taxi', 'on foot', 'by train']; // tried in this order

/** A task or action: its kind and the places it is about. */
type Task = [string, ...number[]];
/** Where the traveller is, cash, whether a ticket is held. */
type State = [number, number, boolean];

class Domain {
  readonly places: string[];
  readonly stations: number[];
  readonly distance: number[][];
  readonly walkLimit: number;
  readonly taxiBase: number;
  readonly ticketPrice: number;

  constructor(places: string[], stations: string[], distance: number[][], walkLimit: number, taxiBase: number, ticketPrice: number) {
    this.places = places;
    this.stations = stations.map((s) => places.indexOf(s));
    this.distance = distance;
    this.walkLimit = walkLimit;
    this.taxiBase = taxiBase;
    this.ticketPrice = ticketPrice;
  }

  fare(a: number, b: number): number {
    return this.taxiBase + this.distance[a][b];
  }

  nearestStation(place: number): number {
    let best = this.stations[0];
    for (const s of this.stations) {
      if (this.distance[place][s] < this.distance[place][best]) {
        best = s;
      }
    }
    return best;
  }

  /** The state after a primitive action, or null if a precondition is false. A state is
   * (where the traveller is, cash, whether a ticket is held). */
  apply(action: Task, state: State): State | null {
    const [at, cash, ticket] = state;
    const kind = action[0];
    if (kind === 'walk') {
      const a = action[1];
      const b = action[2];
      if (at !== a || this.distance[a][b] > this.walkLimit) {
        return null;
      }
      return [b, cash, ticket];
    }
    if (kind === 'taxi') {
      const a = action[1];
      const b = action[2];
      if (at !== a || cash < this.fare(a, b)) {
        return null;
      }
      return [b, cash - this.fare(a, b), ticket];
    }
    if (kind === 'buy') {
      const s = action[1];
      if (at !== s || ticket || cash < this.ticketPrice) {
        return null;
      }
      return [at, cash - this.ticketPrice, true];
    }
    const a = action[1]; // train
    const b = action[2];
    if (at !== a || !ticket || !this.stations.includes(a) || !this.stations.includes(b)) {
      return null;
    }
    return [b, cash, false];
  }

  name(task: Task): string {
    if (task[0] === 'buy') {
      return `buy(${this.places[task[1]]})`;
    }
    return `${task[0]}(${this.places[task[1]]},${this.places[task[2]]})`;
  }

  /** The subtasks method m gives travel(x, y), or null if its precondition is false. */
  method(m: number, task: Task, state: State): Task[] | null {
    const x = task[1];
    const y = task[2];
    const cash = state[1];
    if (m === 0) {
      // by taxi, if the fare can be paid
      return cash >= this.fare(x, y) ? [['taxi', x, y]] : null;
    }
    if (m === 1) {
      // on foot, if it is close enough
      return this.distance[x][y] <= this.walkLimit ? [['walk', x, y]] : null;
    }
    const sx = this.nearestStation(x); // by train, between different stations
    const sy = this.nearestStation(y);
    if (sx === sy) {
      return null;
    }
    const subtasks: Task[] = [];
    if (x !== sx) {
      subtasks.push(['travel', x, sx]);
    }
    subtasks.push(['buy', sx], ['train', sx, sy]);
    if (sy !== y) {
      subtasks.push(['travel', sy, y]);
    }
    return subtasks;
  }
}

/** A task in the decomposition tree: its node on screen and the entries built below it. */
class Entry {
  readonly node: TracedNode;
  children: Entry[] = [];

  constructor(node: TracedNode) {
    this.node = node;
  }
}

class Planner {
  readonly domain: Domain;
  readonly t: Tracer;
  readonly tree: TracedNodes;
  readonly stateTable: TracedGrid;
  readonly plan: TracedStack<string>;
  shown: State | null = null;
  decompositions = 0;
  root: Entry | null = null;

  constructor(domain: Domain, t: Tracer) {
    this.domain = domain;
    this.t = t;
    this.tree = t.nodes('decomposition', 'tree');
    this.stateTable = t.table('state', ['now'], ['at', 'cash', 'ticket']);
    this.plan = t.symbolStack('plan');
  }

  /** Make the state table show `state`, changing only the cells that differ. */
  show(state: State): void {
    const [at, cash, ticket] = state;
    if (this.shown === null || this.shown[0] !== at) {
      this.stateTable.setText(0, AT, this.domain.places[at]);
    }
    if (this.shown === null || this.shown[1] !== cash) {
      this.stateTable.set(0, CASH, cash);
    }
    if (this.shown === null || this.shown[2] !== ticket) {
      this.stateTable.setText(0, TICKET, ticket ? 'yes' : 'no');
    }
    this.shown = state;
  }

  count(): void {
    this.decompositions += 1;
    this.t.set('tasks expanded', this.decompositions);
  }

  /** Mark an entry and everything below it as abandoned. */
  reject(entry: Entry): void {
    entry.node.mark('rejected');
    for (const child of entry.children) {
      this.reject(child);
    }
  }

  /** Remove what an earlier, abandoned attempt built below a task that is tried again. */
  discard(entry: Entry): void {
    for (const child of entry.children) {
      this.discard(child);
      this.tree.free(child.node);
    }
    entry.children = [];
  }

  add(parent: Entry, field: string, value: number, label: string): Entry {
    const child = new Entry(this.tree.create(value, label));
    parent.node.setChild(field, child.node);
    parent.children.push(child);
    return child;
  }

  /** Plan the tasks on the agenda in order, from `state`. Return the actions, or null. */
  seek(state: State, agenda: [Task, Entry][]): Task[] | null {
    if (agenda.length === 0) {
      return [];
    }
    const [task, entry] = agenda[0];
    const rest = agenda.slice(1);
    const node = entry.node;
    this.show(state);
    this.count();
    if (task[0] !== 'travel') {
      node.mark('active');
      const after = this.domain.apply(task, state);
      if (after === null) {
        node.mark('rejected');
        this.t.note(`${this.domain.name(task)} cannot be done: a precondition is false`);
        return null;
      }
      this.plan.push(this.domain.name(task));
      node.mark('done');
      const plan = this.seek(after, rest);
      if (plan === null) {
        this.plan.pop();
        this.show(state);
        return null;
      }
      return [task, ...plan];
    }
    this.discard(entry);
    node.mark('active');
    for (let m = 0; m < METHODS.length; m++) {
      const subtasks = this.domain.method(m, task, state);
      const method = this.add(entry, `m${m + 1}`, m + 1, METHODS[m]);
      if (subtasks === null) {
        method.node.mark('rejected');
        continue;
      }
      method.node.mark('frontier');
      const children: [Task, Entry][] = [];
      subtasks.forEach((subtask, k) => {
        children.push([subtask, this.add(method, `s${k + 1}`, k + 1, this.domain.name(subtask))]);
      });
      const plan = this.seek(state, [...children, ...rest]);
      if (plan !== null) {
        method.node.mark('done');
        node.mark('done');
        return plan;
      }
      this.reject(method);
      this.show(state);
      this.t.note(`${this.domain.name(task)} ${METHODS[m]} leads to a dead end: back up and try the next method`);
    }
    node.mark('rejected');
    if (entry !== this.root) {
      this.t.note(`No method of ${this.domain.name(task)} works from here: it fails, and so does the choice above it`);
    }
    return null;
  }
}

function stateKey(state: State): string {
  return `${state[0]},${state[1]},${state[2]}`;
}

/** Breadth-first search over the primitive actions alone. Return the number of states expanded
 * and the length of the shortest plan (-1 if there is none). */
function flatSearch(domain: Domain, start: State, goal: number): [number, number] {
  const n = domain.places.length;
  const actions: Task[] = [];
  for (let a = 0; a < n; a++) {
    for (let b = 0; b < n; b++) {
      if (a !== b) {
        actions.push(['walk', a, b]);
        actions.push(['taxi', a, b]);
      }
    }
  }
  for (const s of domain.stations) {
    actions.push(['buy', s]);
    for (const s2 of domain.stations) {
      if (s !== s2) {
        actions.push(['train', s, s2]);
      }
    }
  }
  const depth = new Map<string, number>([[stateKey(start), 0]]);
  const frontier: State[] = [start];
  let head = 0;
  let expanded = 0;
  while (head < frontier.length) {
    const state = frontier[head++];
    expanded += 1;
    if (state[0] === goal) {
      return [expanded, depth.get(stateKey(state))!];
    }
    for (const action of actions) {
      const after = domain.apply(action, state);
      if (after !== null && !depth.has(stateKey(after))) {
        depth.set(stateKey(after), depth.get(stateKey(state))! + 1);
        frontier.push(after);
      }
    }
  }
  return [expanded, -1];
}

/** Plan travel(start, goal) with the methods, then compare with a flat search. */
function htnPlan(domain: Domain, start: number, goal: number, cash: number, t: Tracer): Task[] | null {
  const planner = new Planner(domain, t);
  const task: Task = ['travel', start, goal];
  const root = new Entry(planner.tree.create(0, domain.name(task)));
  planner.root = root;
  const state: State = [start, cash, false];
  const plan = planner.seek(state, [[task, root]]);
  if (plan === null) {
    t.note(`Every method has been tried: there is no way to do ${domain.name(task)} with ${cash} in cash`);
  } else {
    t.note(`A plan of ${plan.length} actions, found by expanding ${planner.decompositions} tasks`);
  }
  const [expanded, length] = flatSearch(domain, state, goal);
  t.set('flat search expanded', expanded);
  if (length < 0) {
    t.note(`A breadth-first search over the primitive actions expands all ${expanded} reachable states and also finds no plan`);
  } else {
    t.note(
      `A breadth-first search over the primitive actions, with no methods, expands ${expanded} states to ` +
        `find a plan of ${length} actions`,
    );
  }
  return plan;
}

interface Input {
  places: string[];
  stations: string[];
  distance: number[][];
  walk_limit: number;
  taxi_base: number;
  ticket_price: number;
  start: string;
  goal: string;
  cash: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Expanding');
  t.legend('frontier', 'Method chosen');
  t.legend('done', 'Done');
  t.legend('rejected', 'Failed');
  const places = input.places;
  const domain = new Domain(places, input.stations, input.distance, input.walk_limit, input.taxi_base, input.ticket_price);
  htnPlan(domain, places.indexOf(input.start), places.indexOf(input.goal), input.cash, t);
}
