// Dependency resolution: choose one version of every package that is needed so that each range
// written by a chosen version is met. Backtracking does it: take the next package something needs, try its
// versions newest first, and go back when none fits. Conflict learning makes it bearable: at a dead end,
// write down which earlier choices caused it. Those choices can never appear together in a solution, so
// the search jumps straight back to one of them and never walks into the same dead end again.
import type { TracedGrid, Tracer } from '#algoviz';

type Need = [number, number, number]; // package, lowest, highest

interface PackageSpec {
  name: string;
  versions: { version: number; needs: [string, number, number][] }[];
}

/** What can be installed: packages, their versions (newest first), and for each version the
 * packages it needs, each with the lowest and highest version it accepts. */
class Registry {
  names: string[];
  versions: number[][] = [];
  needs: Need[][][] = []; // needs[p][i]: (package, lowest, highest)

  constructor(packages: PackageSpec[]) {
    this.names = packages.map((pkg) => pkg.name);
    for (const pkg of packages) {
      const versions: number[] = [];
      const needs: Need[][] = [];
      for (const release of pkg.versions) {
        const wants: Need[] = release.needs.map((need) => [this.names.indexOf(need[0]), need[1], need[2]]);
        let at = 0; // keep the versions in falling order: an insertion sort
        while (at < versions.length && versions[at] > release.version) {
          at += 1;
        }
        versions.splice(at, 0, release.version);
        needs.splice(at, 0, wants);
      }
      this.versions.push(versions);
      this.needs.push(needs);
    }
  }

  newest(): number {
    return Math.max(...this.versions.map((versions) => versions[0]));
  }
}

class Resolver {
  registry: Registry;
  learn: boolean;
  table: TracedGrid;
  learned: TracedGrid | null;
  t: Tracer;
  chosen: number[]; // for each package the place of its chosen version, or -1
  order: number[] = []; // the packages in the order they were chosen
  conflicts: [number, number][][] = []; // learned: choices that cannot all be made together
  used: number[] = []; // how often each learned conflict has ruled a version out
  attempts = 0;

  constructor(registry: Registry, learn: boolean, table: TracedGrid, learned: TracedGrid | null, t: Tracer) {
    this.registry = registry;
    this.learn = learn;
    this.table = table;
    this.learned = learned;
    this.t = t;
    this.chosen = new Array<number>(registry.names.length).fill(-1);
  }

  /** The column of the table that shows version number i of a package. */
  column(pkg: number, i: number): number {
    return this.registry.newest() - this.registry.versions[pkg][i];
  }

  version(pkg: number): number {
    return this.registry.versions[pkg][this.chosen[pkg]];
  }

  /** The first package that a chosen version needs and that has no version chosen yet, and the
   * package that needs it; (-1, -1) when every need is met. The first package of all is the root. */
  nextNeeded(): [number, number] {
    if (this.order.length === 0) {
      return [0, -1];
    }
    for (const q of this.order) {
      for (const [pkg] of this.registry.needs[q][this.chosen[q]]) {
        if (this.chosen[pkg] < 0) {
          return [pkg, q];
        }
      }
    }
    return [-1, -1];
  }

  /** A chosen package whose range version i of package p breaks, or that breaks a range of
   * that version; -1 if it fits with every choice made so far. */
  clash(p: number, i: number): number {
    const v = this.registry.versions[p][i];
    for (const q of this.order) {
      for (const [pkg, lowest, highest] of this.registry.needs[q][this.chosen[q]]) {
        if (pkg === p && !(lowest <= v && v <= highest)) {
          return q;
        }
      }
      for (const [pkg, lowest, highest] of this.registry.needs[p][i]) {
        if (pkg === q && !(lowest <= this.version(q) && this.version(q) <= highest)) {
          return q;
        }
      }
    }
    return -1;
  }

  /** A learned conflict that choosing version i of package p would complete, or -1. */
  ruledOut(p: number, i: number): number {
    for (let k = 0; k < this.conflicts.length; k++) {
      if (this.conflicts[k].every(([q, w]) => (q === p && w === i) || (q !== p && this.chosen[q] === w))) {
        return k;
      }
    }
    return -1;
  }

  /** Record that the choices blamed leave package p without a version. */
  learnConflict(blame: boolean[], p: number): void {
    const conflict: [number, number][] = this.order.filter((q) => blame[q]).map((q) => [q, this.chosen[q]]);
    this.conflicts.push(conflict);
    this.used.push(0);
    const text = conflict.map(([q]) => this.registry.names[q] + ' ' + String(this.version(q))).join(' + ');
    if (this.learned !== null) {
      const row = this.learned.addRow((text !== '' ? text : 'whatever is chosen') + ': no ' + this.registry.names[p]);
      this.learned.set(row, 0, 0);
    }
  }

  /** Choose versions until nothing more is needed. Return null on success. On failure return
   * the packages whose present choices are to blame: with those choices there is no solution. */
  solve(): boolean[] | null {
    const [p, wantedBy] = this.nextNeeded();
    if (p < 0) {
      return null;
    }
    const names = this.registry.names;
    const blame = new Array<boolean>(names.length).fill(false);
    if (wantedBy >= 0) {
      blame[wantedBy] = true;
    }
    for (let i = 0; i < this.registry.versions[p].length; i++) {
      const q = this.clash(p, i);
      if (q >= 0) {
        blame[q] = true;
        this.table.mark(p, this.column(p, i), 'target');
        continue;
      }
      const known = this.learn ? this.ruledOut(p, i) : -1;
      if (known >= 0) {
        for (const [r] of this.conflicts[known]) {
          if (r !== p) {
            blame[r] = true;
          }
        }
        this.table.mark(p, this.column(p, i), 'visited');
        this.used[known] += 1;
        if (this.learned !== null) {
          this.learned.set(known, 0, this.used[known]);
        }
        continue;
      }
      this.chosen[p] = i;
      this.order.push(p);
      this.attempts += 1;
      this.t.set('versions tried', this.attempts);
      this.table.mark(p, this.column(p, i), 'done');
      const below = this.solve();
      if (below === null) {
        return null;
      }
      this.order.pop();
      this.chosen[p] = -1;
      this.table.mark(p, this.column(p, i), 'frontier');
      if (this.learn && !below[p]) {
        this.forget(p);
        return below; // the dead end did not depend on p at all: no other version of p can help
      }
      for (let r = 0; r < names.length; r++) {
        if (below[r] && r !== p) {
          blame[r] = true;
        }
      }
    }
    this.forget(p);
    if (this.learn) {
      this.learnConflict(blame, p);
    }
    return blame;
  }

  /** Going back past package p: what was found out about its versions held only for the
   * choices made before it. */
  forget(p: number): void {
    for (let i = 0; i < this.registry.versions[p].length; i++) {
      this.table.mark(p, this.column(p, i), 'idle');
    }
  }
}

export function run(input: { learn: boolean; packages: PackageSpec[] }, t: Tracer): void {
  t.legend('done', 'Chosen');
  t.legend('target', 'Clashes with a choice already made');
  t.legend('frontier', 'Tried: led to a dead end');
  t.legend('visited', 'Skipped: a learned conflict rules it out');
  const registry = new Registry(input.packages);
  const learn = input.learn;
  const newest = registry.newest();
  const table = t.table('versions', registry.names, [...Array(newest).keys()].map((c) => 'v' + String(newest - c)));
  for (let p = 0; p < registry.names.length; p++) {
    for (const v of registry.versions[p]) {
      table.set(p, newest - v, v);
    }
  }
  const learned = learn ? t.table('learned conflicts', [], ['times used']) : null;
  const resolver = new Resolver(registry, learn, table, learned, t);
  t.set('versions tried', 0);
  const failed = resolver.solve();
  const names = registry.names;
  if (failed === null) {
    const picked = resolver.order.map((p) => names[p] + ' ' + String(resolver.version(p))).join(', ');
    t.note(`Solved after trying ${resolver.attempts} versions: ${picked}`);
  } else if (learn) {
    t.note(`There is no solution, found after trying ${resolver.attempts} versions. The learned conflicts, read `
      + 'from the top, are the explanation: each follows from the ranges and the lines above it');
  } else {
    t.note(`There is no solution, found after trying ${resolver.attempts} versions`);
  }
}
