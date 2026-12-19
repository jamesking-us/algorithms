// Edit formats, search and replace: an agent changes a file by naming a piece of text that is in
// it and the text to put in its place. The edit is applied only if the search text occurs exactly
// once: no match means the file is not what the agent thinks it is, and two matches leave it unclear
// which one was meant.
//
// No language model runs here: the edits are scripted, where a real agent's model would write them.
import type { TracedText, Tracer } from '#algoviz';

/** Where the search text occurs in the file. Stops at the second match: two is already too many. */
function findMatches(file: TracedText, search: TracedText): number[] {
  const n = file.size();
  const m = search.size();
  const matches: number[] = [];
  for (let start = 0; start < n - m + 1; start++) {
    search.align(file, start);
    let matched = 0;
    while (matched < m && file.equal(start + matched, search, matched)) {
      matched += 1;
    }
    if (matched === m) {
      matches.push(start);
      if (matches.length === 2) {
        break;
      }
    }
  }
  return matches;
}

/** Replace the one occurrence of the search text. Return where it matched (at most two places
 * are reported); the file changes only if that is exactly one place. */
function applyEdit(file: TracedText, search: TracedText, replacement: string): number[] {
  const matches = findMatches(file, search);
  if (matches.length === 1) {
    const at = matches[0];
    search.align(file, at);
    file.splice(at, search.size(), replacement);
    for (let i = at; i < at + replacement.length; i++) {
      file.mark(i, 'done');
    }
  }
  return matches;
}

interface Edit {
  search: string;
  replace: string;
}

/** Apply the edits one after another, each to the file the earlier ones left. Return the number
 * of matches each edit found (2 stands for two or more). */
function applyAll(file: TracedText, edits: Edit[], t: Tracer): number[] {
  const search = t.text('search', '');
  const replace = t.text('replace', '');
  const counts: number[] = [];
  let applied = 0;
  for (let k = 0; k < edits.length; k++) {
    const edit = edits[k];
    if (counts.length > 0 && counts[counts.length - 1] === 2) {
      file.range('first match', 0, -1); // the refused edit's two matches are no longer shown
      file.range('second match', 0, -1);
    }
    search.splice(0, search.size(), edit.search);
    replace.splice(0, replace.size(), edit.replace);
    const matches = applyEdit(file, search, edit.replace);
    if (matches.length === 1) {
      applied += 1;
      t.set(`edit ${k + 1}`, `applied at position ${matches[0]}`);
    } else if (matches.length === 0) {
      t.set(`edit ${k + 1}`, 'refused, no match');
      t.note(
        `Edit ${k + 1}: the search text is nowhere in the file. The file is not what the edit ` +
          'was written against, so the edit is refused and nothing changes',
      );
    } else {
      file.range('first match', matches[0], matches[0] + search.size() - 1);
      file.range('second match', matches[1], matches[1] + search.size() - 1);
      t.set(`edit ${k + 1}`, 'refused, more than one match');
      t.note(
        `Edit ${k + 1}: the search text matches at position ${matches[0]} and again at ` +
          `${matches[1]}, and nothing says which was meant. The edit is refused and nothing changes`,
      );
    }
    counts.push(matches.length);
    t.set('edits applied', `${applied} of ${k + 1}`);
  }
  return counts;
}

interface Input {
  file: string;
  edits: Edit[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Replaced');
  const file = t.text('file', input.file);
  applyAll(file, input.edits, t);
}
