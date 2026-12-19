// Trigram index for code search: to find a string in many files without reading them all, index every
// file by the three-character pieces (trigrams) it contains. Each trigram has a posting list: the files it
// occurs in. A file that contains the query must contain every trigram of the query, so intersecting those
// posting lists gives the only files that can match. They are candidates, not answers: each is then read
// to confirm, because the trigrams may all be there without being next to each other.
import type { TracedGrid, Tracer } from '#algoviz';

/** The distinct three-character pieces of a text, in order of first appearance. */
function trigrams(text: string): string[] {
  const found: string[] = [];
  for (let i = 0; i < text.length - 2; i++) {
    const piece = text.slice(i, i + 3);
    if (!found.includes(piece)) {
      found.push(piece);
    }
  }
  return found;
}

/** The posting list of every trigram: the numbers of the files that contain it, ascending. */
function buildIndex(contents: string[]): Map<string, number[]> {
  const index = new Map<string, number[]>();
  for (const [file, content] of contents.entries()) {
    for (const piece of trigrams(content)) {
      let posting = index.get(piece);
      if (posting === undefined) {
        posting = [];
        index.set(piece, posting);
      }
      posting.push(file);
    }
  }
  return index;
}

/** The numbers in both of two ascending lists, found by walking the two together. */
function intersect(a: number[], b: number[]): number[] {
  const both: number[] = [];
  let i = 0;
  let j = 0;
  while (i < a.length && j < b.length) {
    if (a[i] === b[j]) {
      both.push(a[i]);
      i += 1;
      j += 1;
    } else if (a[i] < b[j]) {
      i += 1;
    } else {
      j += 1;
    }
  }
  return both;
}

/** Find the files that contain the query. Return the candidates the index gives and, of those,
 * the files that really match. */
function search(query: string, contents: string[], index: Map<string, number[]>, lists: TracedGrid, files: TracedGrid,
  t: Tracer): [number[], number[]] {
  let candidates = [...contents.keys()]; // without a trigram to look up, every file is a candidate
  t.set('candidates', candidates.length);
  for (const piece of trigrams(query)) {
    const row = lists.addRow('"' + piece + '"');
    const posting = index.get(piece) ?? [];
    for (const file of posting) {
      lists.setText(row, file, 'x');
    }
    candidates = intersect(candidates, posting);
    for (const file of candidates) {
      lists.mark(row, file, 'frontier');
    }
    t.set('candidates', candidates.length);
    if (candidates.length === 0) {
      break; // no file has every trigram so far: nothing can match
    }
  }
  const matches: number[] = [];
  let scanned = 0;
  t.set('files read', scanned);
  for (const file of candidates) { // confirm each candidate by reading it
    files.mark(file, 0, 'active');
    scanned += 1;
    t.set('files read', scanned);
    if (contents[file].includes(query)) {
      matches.push(file);
      files.setText(file, 0, 'yes');
      files.mark(file, 0, 'done');
    } else {
      files.setText(file, 0, 'no');
      files.mark(file, 0, 'path');
    }
  }
  return [candidates, matches];
}

export function run(input: { names: string[]; contents: string[]; query: string }, t: Tracer): void {
  t.legend('frontier', 'Still a candidate');
  t.legend('active', 'Being read');
  t.legend('done', 'Contains the query');
  t.legend('path', 'Read for nothing');
  const names = input.names;
  const contents = input.contents;
  const query = input.query;
  const index = buildIndex(contents);
  t.set('query', '"' + query + '"');
  t.set('trigrams in the index', index.size);
  const files = t.table('files', names.map((name, f) => name + ': ' + contents[f]), ['match']);
  const lists = t.table('posting lists', [], names);
  if (query.length < 3) {
    t.note('The query is shorter than three characters and so has no trigram: the index cannot rule out '
      + 'any file, and every file must be read');
  }
  const [candidates, matches] = search(query, contents, index, lists, files, t);
  if (query.length >= 3 && matches.length < candidates.length) {
    t.note(`${candidates.length - matches.length} of the ${candidates.length} candidates had every trigram of the `
      + 'query but not the query: the trigrams were there, just not side by side');
  }
  t.note(`${matches.length} of ${names.length} files match, found by reading ${candidates.length} of them`);
}
