// Three-way merge: two people (or two agents) each changed their own copy of a file, and the version
// both started from, the base, is still known. Line each copy up with the base, then walk the three
// together. Where all three agree the line is kept. Between such lines lies a region that someone changed:
// if only one side changed it, take that side; if both made the same change, take it once; if they differ,
// it is a conflict that the merge cannot decide. Every letter here stands for one line of the file.
import type { TracedText, Tracer } from '#algoviz';

/** Line `side` up with `base` along a longest common subsequence. Return, for each line of the
 * base, the line of `side` it is matched with, or -1 if the side changed or deleted it. */
function align(base: string, side: string): number[] {
  const n = base.length;
  const m = side.length;
  // longest[i][j]: the most lines base[i:] and side[j:] share
  const longest: number[][] = [];
  for (let i = 0; i < n + 1; i++) {
    longest.push(new Array<number>(m + 1).fill(0));
  }
  for (let i = n - 1; i > -1; i--) {
    for (let j = m - 1; j > -1; j--) {
      if (base[i] === side[j]) {
        longest[i][j] = longest[i + 1][j + 1] + 1;
      } else {
        longest[i][j] = Math.max(longest[i + 1][j], longest[i][j + 1]);
      }
    }
  }
  const match = new Array<number>(n).fill(-1);
  let i = 0;
  let j = 0;
  while (i < n && j < m) {
    if (base[i] === side[j]) {
      match[i] = j;
      i += 1;
      j += 1;
    } else if (longest[i + 1][j] >= longest[i][j + 1]) {
      i += 1;
    } else {
      j += 1;
    }
  }
  return match;
}

/** A region as it is named in a caption. */
function show(lines: string): string {
  return lines !== '' ? lines : 'nothing';
}

/** Merge the changes of both sides into `merged`. Return the number of conflicts. */
function merge(base: TracedText, ours: TracedText, theirs: TracedText, merged: TracedText, t: Tracer): number {
  const baseLines = base.toString();
  const ourLines = ours.toString();
  const theirLines = theirs.toString();
  const inOurs = align(baseLines, ourLines);
  const inTheirs = align(baseLines, theirLines);
  const n = baseLines.length;
  for (let i = 0; i < n; i++) { // a base line that both sides kept is stable: the walk synchronises on these
    if (inOurs[i] >= 0 && inTheirs[i] >= 0) {
      base.mark(i, 'visited');
      ours.mark(inOurs[i], 'visited');
      theirs.mark(inTheirs[i], 'visited');
    }
  }
  let conflicts = 0;
  let b = 0; // how far the walk has come in the base, in ours and in theirs
  let o = 0;
  let th = 0;
  while (b < n || o < ourLines.length || th < theirLines.length) {
    // The region runs up to the next stable line; if that line is next in all three, the region
    // is instead the run of stable lines that starts there.
    let end = b;
    while (end < n && (inOurs[end] < 0 || inTheirs[end] < 0)) {
      end += 1;
    }
    let ourEnd = end < n ? inOurs[end] : ourLines.length;
    let theirEnd = end < n ? inTheirs[end] : theirLines.length;
    const stable = end === b && ourEnd === o && theirEnd === th;
    if (stable) {
      while (end < n && inOurs[end] === ourEnd && inTheirs[end] === theirEnd) {
        end += 1;
        ourEnd += 1;
        theirEnd += 1;
      }
    }
    base.range('region', b, end - 1);
    ours.range('region', o, ourEnd - 1);
    theirs.range('region', th, theirEnd - 1);
    const was = baseLines.slice(b, end);
    const mine = ourLines.slice(o, ourEnd);
    const yours = theirLines.slice(th, theirEnd);
    let taken = was; // what goes into the merged file for this region
    let state = '';
    if (stable) {
      // kept as it is
    } else if (mine === yours) {
      taken = mine;
      state = 'done';
      t.note(`Both sides turned ${show(was)} into ${show(mine)}: the same change, taken once`);
    } else if (mine === was) {
      taken = yours;
      state = 'path';
      t.note(`Only theirs changed this region, ${show(was)} into ${show(yours)}: take theirs`);
    } else if (yours === was) {
      taken = mine;
      state = 'frontier';
      t.note(`Only ours changed this region, ${show(was)} into ${show(mine)}: take ours`);
    } else {
      conflicts += 1;
      taken = '<' + mine + '|' + yours + '>';
      state = 'target';
      t.set('conflicts', conflicts);
      t.note(`Conflict: the base had ${show(was)}, ours has ${show(mine)} and theirs has ${show(yours)}. `
        + 'Both are written out between markers for someone to choose');
    }
    const at = merged.size();
    if (taken !== '') {
      merged.append(taken);
    }
    if (state !== '') {
      for (let k = at; k < merged.size(); k++) {
        merged.mark(k, state);
      }
    }
    b = end;
    o = ourEnd;
    th = theirEnd;
  }
  base.range('region', 0, -1);
  ours.range('region', 0, -1);
  theirs.range('region', 0, -1);
  return conflicts;
}

export function run(input: { base: string; ours: string; theirs: string }, t: Tracer): void {
  t.legend('visited', 'Stable: the same line in all three');
  t.legend('frontier', 'Taken from ours');
  t.legend('path', 'Taken from theirs');
  t.legend('done', 'Same change on both sides');
  t.legend('target', 'Conflict');
  const ours = t.text('ours', input.ours);
  const base = t.text('base', input.base);
  const theirs = t.text('theirs', input.theirs);
  const merged = t.text('merged', '');
  t.set('conflicts', 0);
  const conflicts = merge(base, ours, theirs, merged, t);
  if (conflicts === 0) {
    t.note(`A clean merge: ${merged.toString()} holds every change from both sides`);
  } else {
    t.note(`The merge stops with ${conflicts} conflict${conflicts > 1 ? 's' : ''} left to resolve by hand`);
  }
}
