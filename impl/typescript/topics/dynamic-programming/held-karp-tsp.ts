// Held-Karp: the shortest round trip through every city, by dynamic programming over sets of cities.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/** How many cities are in a subset. Bit k of a subset is set when city k is in it. */
function countCities(subset: number): number {
  let count = 0;
  while (subset > 0) {
    count += subset & 1;
    subset >>= 1;
  }
  return count;
}

/** The length of the road from city u to city v. */
function road(g: TracedGraph, u: number, v: number): number {
  return Math.trunc(g.weight(u, v));
}

/**
 * A short name for a set of cities: their labels run together.
 *
 * A set of more than three cities is named by the cities it leaves out, after a minus
 * sign, or is called "all" if it leaves out none: longer names would not fit over a column.
 */
function setLabel(g: TracedGraph, subset: number): string {
  let inside = '';
  let outside = '';
  for (let city = 1; city < g.size(); city++) {
    if ((subset & (1 << city)) !== 0) {
      inside += g.label(city);
    } else {
      outside += g.label(city);
    }
  }
  if (countCities(subset) <= 3) {
    return inside;
  }
  return outside !== '' ? '-' + outside : 'all';
}

/**
 * Return the length of a shortest tour that starts and ends at city 0, and the tour itself.
 *
 * Every pair of cities must be joined by a road, and there must be at least two cities.
 */
export function heldKarp(g: TracedGraph, t: Tracer): [number, number[]] {
  const n = g.size();
  // Every non-empty set of cities that leaves out the start, smallest sets first.
  const subsets: number[] = [];
  const columnOf = new Array<number>(1 << n).fill(0);
  for (let size = 1; size < n; size++) {
    for (let subset = 2; subset < 1 << n; subset += 2) {
      if (countCities(subset) === size) {
        columnOf[subset] = subsets.length;
        subsets.push(subset);
      }
    }
  }

  // The cell for city j and set S holds the length of the shortest path that starts at
  // city 0, visits every city of S and no other, and ends at j, which is in S.
  // City j has row j - 1; the sets are the columns.
  const rowLabels: string[] = [];
  for (let city = 1; city < n; city++) {
    rowLabels.push(g.label(city));
  }
  const colLabels = subsets.map((subset) => setLabel(g, subset));
  const cost = t.table('cost', rowLabels, colLabels);

  let quiet = false; // with six cities or more, the candidates for the larger sets are not shown
  for (const subset of subsets) {
    if (n > 5 && countCities(subset) === 3 && !quiet) {
      quiet = true;
      t.note('Larger sets are filled in the same way. From here on only the result in each cell is shown');
    }
    for (let last = 1; last < n; last++) {
      if ((subset & (1 << last)) === 0) {
        continue;
      }
      const rest = subset ^ (1 << last); // the cities visited before the last one
      if (rest === 0) {
        g.inspect(0, last);
        cost.set(last - 1, columnOf[subset], road(g, 0, last)); // straight from the start
        continue;
      }
      if (quiet) {
        t.pause();
      }
      let shortest = -1;
      for (let before = 1; before < n; before++) {
        if ((rest & (1 << before)) !== 0) {
          const soFar = cost.get(before - 1, columnOf[rest]);
          g.inspect(before, last);
          const candidate = soFar + road(g, before, last);
          if (shortest < 0 || candidate < shortest) {
            shortest = candidate;
          }
        }
      }
      t.resume();
      cost.set(last - 1, columnOf[subset], shortest);
    }
  }

  // Close the tour: from the last city of a path through all of them, go back to the start.
  const everything = subsets[subsets.length - 1];
  let bestLength = -1;
  let bestLast = 0;
  for (let last = 1; last < n; last++) {
    const soFar = cost.get(last - 1, columnOf[everything]);
    g.inspect(last, 0);
    const candidate = soFar + road(g, last, 0);
    if (bestLength < 0 || candidate < bestLength) {
      bestLength = candidate;
      bestLast = last;
    }
  }
  t.set('tour length', bestLength);

  // Walk back through the table. Each cell on the way was built from one cell of the set
  // without its last city: the first one that gives exactly the cell's value.
  const tour = new Array<number>(n + 1).fill(0);
  g.markEdge(bestLast, 0, 'path');
  let subset = everything;
  let last = bestLast;
  for (let position = n - 1; position > 0; position--) {
    tour[position] = last;
    cost.mark(last - 1, columnOf[subset], 'path');
    const rest = subset ^ (1 << last);
    let previous = 0; // the start, unless a city of the rest leads here
    for (let before = 1; before < n; before++) {
      if ((rest & (1 << before)) !== 0) {
        const through = cost.value(before - 1, columnOf[rest]) + road(g, before, last);
        if (through === cost.value(last - 1, columnOf[subset])) {
          previous = before;
          break;
        }
      }
    }
    g.markEdge(previous, last, 'path');
    subset = rest;
    last = previous;
  }

  const order = t.list('tour', 'cities');
  for (const city of tour) {
    order.append(city);
  }
  return [bestLength, tour];
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  heldKarp(t.graph('cities', input.graph), t);
}
