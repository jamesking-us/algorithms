// Egg dropping: the fewest drops that always find the highest floor an egg survives, with a few eggs to break.
import type { Tracer } from '#algoviz';

/** Words for the floors from low to high that are still to be tested. */
function span(low: number, high: number): string {
  if (low > high) {
    return 'nothing is left to test';
  }
  if (low === high) {
    return `floor ${low} is left to test`;
  }
  return `floors ${low} to ${high} are left to test`;
}

/** Return the fewest drops that are always enough, however the eggs land, with this many eggs and floors. */
export function eggDrop(eggs: number, floors: number, t: Tracer): number {
  const rowLabels = ['1 egg'];
  for (let e = 2; e <= eggs; e++) {
    rowLabels.push(`${e} eggs`);
  }
  const colLabels: string[] = [];
  for (let f = 0; f <= floors; f++) {
    colLabels.push(String(f));
  }
  const drops = t.table('drops', rowLabels, colLabels);
  // drops[e - 1][f]: the fewest drops that are always enough with e eggs and f floors to test
  const first: number[][] = []; // the floor that strategy drops from first
  for (let e = 0; e < eggs; e++) {
    first.push(new Array<number>(floors + 1).fill(0));
  }
  for (let e = 1; e <= eggs; e++) {
    drops.set(e - 1, 0, 0); // no floors to test: no drops
  }
  for (let f = 1; f <= floors; f++) {
    drops.set(0, f, f); // one egg: try every floor from the bottom up
    first[0][f] = 1;
  }

  for (let e = 2; e <= eggs; e++) {
    for (let f = 1; f <= floors; f++) {
      let best = -1;
      for (let x = 1; x <= f; x++) { // drop from floor x of the f
        const breaks = drops.get(e - 2, x - 1); // it breaks: the x - 1 floors below remain, with one egg fewer
        const survives = drops.get(e - 1, f - x); // it survives: the f - x floors above remain
        const worst = 1 + Math.max(breaks, survives);
        if (best === -1 || worst < best) {
          best = worst;
          first[e - 1][f] = x;
        }
      }
      drops.set(e - 1, f, best);
    }
  }
  const fewest = drops.value(eggs - 1, floors);
  t.set('fewest drops', fewest);

  // Follow the strategy down its worst case: each drop goes the way that leaves more drops to make.
  let eggsLeft = eggs;
  let floorsLeft = floors;
  let safe = 0; // floors safe + 1 to safe + floorsLeft are still in question
  while (floorsLeft > 0) {
    const x = first[eggsLeft - 1][floorsLeft];
    drops.mark(eggsLeft - 1, floorsLeft, 'path');
    const floor = safe + x;
    if (eggsLeft > 1 && drops.value(eggsLeft - 2, x - 1) > drops.value(eggsLeft - 1, floorsLeft - x)) {
      const below = span(safe + 1, floor - 1);
      t.note(`Drop from floor ${floor}. Worst case: it breaks, and ${below} with one egg fewer`);
      eggsLeft--;
      floorsLeft = x - 1;
    } else {
      t.note(`Drop from floor ${floor}. Worst case: it survives, and ${span(floor + 1, safe + floorsLeft)}`);
      safe = floor;
      floorsLeft -= x;
    }
  }
  drops.mark(eggsLeft - 1, floorsLeft, 'path');
  return fewest;
}

export function run(input: { eggs: number; floors: number }, t: Tracer): void {
  eggDrop(input.eggs, input.floors, t);
}
