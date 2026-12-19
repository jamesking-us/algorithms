// Line blame: for every line of a file as it is now, find the commit that introduced it. Walk the
// history backwards. At each commit, line the file up with its parent's version: a line that the parent
// already has is passed on to the parent, at whatever position it has there, and a line with no partner
// was introduced by this commit and is settled. A commit can be ignored, as one that only reformats: the
// lines it changed are then passed on by position, so the blame falls on whoever wrote them before.
import type { TracedGrid, Tracer } from '#algoviz';

/** Line `new` up with `old` along a longest common subsequence. Return, for each line of `new`,
 * the line of `old` it is matched with, or -1 if it is not in `old`. */
function align(old: string[], next: string[]): number[] {
  const n = old.length;
  const m = next.length;
  // longest[i][j]: the most lines old[i:] and new[j:] share
  const longest: number[][] = [];
  for (let i = 0; i < n + 1; i++) {
    longest.push(new Array<number>(m + 1).fill(0));
  }
  for (let i = n - 1; i > -1; i--) {
    for (let j = m - 1; j > -1; j--) {
      if (old[i] === next[j]) {
        longest[i][j] = longest[i + 1][j + 1] + 1;
      } else {
        longest[i][j] = Math.max(longest[i + 1][j], longest[i][j + 1]);
      }
    }
  }
  const match = new Array<number>(m).fill(-1);
  let i = 0;
  let j = 0;
  while (i < n && j < m) {
    if (old[i] === next[j]) {
      match[j] = i;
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

/** For an ignored commit: where a run of lines replaced a run of the same length, pair them off
 * in order, so that each changed line leads to the line it was before. Other runs stay unmatched. */
function byPosition(match: number[], oldCount: number): number[] {
  const paired = [...match];
  let before = -1; // the last old line matched so far
  let j = 0;
  while (j < match.length) {
    if (match[j] >= 0) {
      before = match[j];
      j += 1;
      continue;
    }
    let end = j;
    while (end < match.length && match[end] < 0) {
      end += 1;
    }
    const after = end < match.length ? match[end] : oldCount;
    if (after - before - 1 === end - j) {
      for (let k = j; k < end; k++) {
        paired[k] = before + 1 + (k - j);
      }
    }
    j = end;
  }
  return paired;
}

/** Return, for each line of the last version, the number of the commit that introduced it. */
function blame(versions: string[][], names: string[], ignored: boolean[], table: TracedGrid, t: Tracer): number[] {
  const last = versions.length - 1;
  const lines = versions[last].length;
  const at = [...Array(lines).keys()]; // where each line is in the version being looked at, or -1 once it is settled
  const owner = new Array<number>(lines).fill(-1);
  let unsettled = lines;
  for (let c = last; c > -1; c--) {
    if (unsettled === 0) {
      break;
    }
    t.set('commit', names[c]);
    let match: number[] = []; // for each line of this version, its line in the parent's version, or -1
    let through = match; // the same, after pairing off what an ignored commit changed
    if (c > 0) {
      match = align(versions[c - 1], versions[c]);
      through = ignored[c] ? byPosition(match, versions[c - 1].length) : match;
      const same = match.filter((line) => line >= 0).length;
      t.note(`The diff of ${names[c]} against ${names[c - 1]}: ${same} lines kept, ${match.length - same} added, `
        + `${versions[c - 1].length - same} removed` + (ignored[c] ? '. This commit is ignored' : ''));
    }
    for (let row = 0; row < lines; row++) {
      if (at[row] < 0) {
        continue;
      }
      table.set(row, c, at[row] + 1);
      if (c > 0 && through[at[row]] >= 0) {
        table.mark(row, c, match[at[row]] >= 0 ? 'frontier' : 'visited');
        at[row] = through[at[row]]; // the parent has this line: the question passes to the parent
      } else {
        table.mark(row, c, 'done'); // no earlier version has it: this commit introduced the line
        owner[row] = c;
        at[row] = -1;
        unsettled -= 1;
      }
    }
    t.set('lines not settled', unsettled);
  }
  return owner;
}

export function run(input: { commits: { name: string; lines: string[] }[]; ignore: string[] }, t: Tracer): void {
  t.legend('frontier', 'The parent has this line too: look there');
  t.legend('done', 'Introduced here: this commit is blamed');
  t.legend('visited', 'Changed by an ignored commit: passed on by position');
  const names = input.commits.map((commit) => commit.name);
  const versions = input.commits.map((commit) => [...commit.lines]);
  const ignored = names.map((name) => input.ignore.includes(name));
  const table = t.table('history of each line', versions[versions.length - 1], names);
  const owner = blame(versions, names, ignored, table, t);
  const counts = new Array<number>(names.length).fill(0);
  for (const c of owner) {
    counts[c] += 1;
  }
  const tally = names.map((name, c) => [name, c] as const).filter(([, c]) => counts[c] > 0)
    .map(([name, c]) => `${name} ${counts[c]}`).join(', ');
  if (ignored.some((i) => i)) {
    const skipped = names.filter((_, c) => ignored[c]).join(', ');
    t.note(`With ${skipped} ignored, the lines it only changed lead back to the commits that wrote them. `
      + `Lines blamed: ${tally}`);
  } else {
    t.note(`Lines blamed: ${tally}. Each line is blamed on the last commit that changed it, whatever the `
      + 'change was');
  }
}
