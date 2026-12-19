// MapReduce, counting words. Each map task reads one split of the input and emits a pair (word, 1)
// for every word; a combiner, if used, adds up the pairs of one task before they leave it. A partition
// function, hash(word) mod R, sends every pair for a word to the same one of R reducers. Each reducer
// sorts the pairs it received by word, so equal words sit together, and adds up each word's counts. The
// job ends when the slowest reducer does. Near the end of the map phase the master starts a backup copy
// of a task that is still running, and takes whichever copy finishes first.
import type { TracedBuckets, TracedGrid, TracedText, Tracer } from '#algoviz';

const INPUT = 0; // the columns of the tasks table
const PER_ITEM = 1;
const START = 2;
const FINISH = 3;

/** The 32-bit FNV-1a hash of an ASCII string. */
function fnv1a(text: string): number {
  let h = 2166136261;
  for (let i = 0; i < text.length; i++) {
    h = (h ^ text.charCodeAt(i)) >>> 0;
    h = Math.imul(h, 16777619) >>> 0;
  }
  return h;
}

function partition(word: string, reducers: number): number {
  return fnv1a(word) % reducers;
}

class Job {
  private readonly t: Tracer;
  private readonly documents: string[];
  readonly maps: number;
  private readonly split: TracedText;
  private readonly shuffle: TracedBuckets;
  readonly received: [string, number][][]; // each bucket's pairs
  readonly tasks: TracedGrid;
  private readonly counts: TracedGrid;
  readonly output: [string, number][] = [];

  constructor(documents: string[], reducers: number, t: Tracer) {
    this.t = t;
    this.documents = documents;
    this.maps = documents.length;
    this.split = t.text('split', '');
    this.shuffle = t.buckets(
      'shuffle',
      reducers,
      Array.from({ length: reducers }, (_, r) => `reducer ${r}`),
    );
    this.received = Array.from({ length: reducers }, () => []);
    const rowLabels = [
      ...Array.from({ length: this.maps }, (_, m) => `M${m + 1}`),
      ...Array.from({ length: reducers }, (_, r) => `R${r}`),
    ];
    this.tasks = t.table('tasks', rowLabels, ['input', 'per item', 'start', 'finish']);
    this.counts = t.table('counts', [], ['reducer', 'count']);
  }

  /** Send a pair to the reducer its word belongs to. Its entry is keyed by the map task. */
  private emit(m: number, word: string, count: number): void {
    const r = partition(word, this.shuffle.count());
    this.shuffle.put(r, m + 1, count, word);
    this.received[r].push([word, count]);
  }

  /** Read one split and emit its pairs. Return how many pairs left the task. */
  mapTask(m: number, combiner: boolean): number {
    const document = this.documents[m];
    this.split.clear();
    this.split.append(document);
    const words = document.split(' ');
    const localWords: string[] = []; // with a combiner: each word once, in order of first appearance
    const localCounts: number[] = [];
    let start = 0;
    for (const word of words) {
      this.split.range('word', start, start + word.length - 1);
      start += word.length + 1;
      if (!combiner) {
        this.emit(m, word, 1);
      } else if (localWords.includes(word)) {
        localCounts[localWords.indexOf(word)] += 1;
      } else {
        localWords.push(word);
        localCounts.push(1);
      }
    }
    this.split.range('word', 1, 0);
    if (!combiner) {
      return words.length;
    }
    for (let k = 0; k < localWords.length; k++) {
      this.emit(m, localWords[k], localCounts[k]);
    }
    return localWords.length;
  }

  /** Each map task runs on its own worker for words[m] * speeds[m] ticks. With backup tasks, once
   * only one task is still running, the worker that finished first runs a second copy of it. Return
   * the time the map phase ends. */
  scheduleMaps(words: number[], speeds: number[], backup: boolean): number {
    const finish = Array.from({ length: this.maps }, (_, m) => words[m] * speeds[m]);
    for (let m = 0; m < this.maps; m++) {
      this.tasks.set(m, FINISH, finish[m]);
    }
    const end = Math.max(...finish);
    if (!backup || this.maps < 2) {
      return end;
    }
    const last = finish.indexOf(end); // the task still running when every other has finished
    const launch = Math.max(...finish.filter((_, m) => m !== last));
    let idle = 0; // the worker that has been idle longest
    for (let m = 1; m < this.maps; m++) {
      if (finish[m] < finish[idle]) {
        idle = m;
      }
    }
    const copy = launch + words[last] * speeds[idle];
    const row = this.tasks.addRow(`backup of M${last + 1}`);
    this.tasks.set(row, INPUT, words[last]);
    this.tasks.set(row, PER_ITEM, speeds[idle]);
    this.tasks.set(row, START, launch);
    this.tasks.set(row, FINISH, copy);
    if (copy < end) {
      this.tasks.mark(last, FINISH, 'rejected');
      this.tasks.mark(row, FINISH, 'done');
      this.t.note(
        `At tick ${launch} only M${last + 1} is still running: a backup copy on the worker that ran ` +
          `M${idle + 1} finishes at ${copy}, before the original would at ${end}, so the original is killed`,
      );
      return copy;
    }
    this.tasks.mark(row, FINISH, 'rejected');
    this.t.note(
      `The backup copy of M${last + 1} would finish at ${copy}, no sooner than the original: it is wasted work`,
    );
    return end;
  }

  /** Sort reducer r's pairs by word and add up each word's counts, one tick per pair. Return when
   * the reducer finishes. */
  reduce(r: number, start: number): number {
    const pairs = this.received[r];
    const row = this.maps + r;
    this.shuffle.probe(r);
    this.tasks.set(row, START, start);
    this.tasks.set(row, FINISH, start + pairs.length);
    const order = pairs.map((_, i) => i);
    for (let i = 1; i < order.length; i++) {
      // insertion sort by word: stable, so equal words keep their order
      let j = i;
      while (j > 0 && pairs[order[j - 1]][0] > pairs[order[j]][0]) {
        [order[j - 1], order[j]] = [order[j], order[j - 1]];
        j -= 1;
      }
    }
    let k = 0;
    while (k < order.length) {
      const word = pairs[order[k]][0];
      let total = 0;
      while (k < order.length && pairs[order[k]][0] === word) {
        this.shuffle.key(r, order[k]);
        total += pairs[order[k]][1];
        k += 1;
      }
      const out = this.counts.addRow(word);
      this.counts.set(out, 0, r);
      this.counts.set(out, 1, total);
      this.output.push([word, total]);
    }
    this.shuffle.mark(r, 'done');
    return start + pairs.length;
  }
}

/** Count the words of the documents. Return [word, count] for every word, reducer by reducer, each
 * reducer's words in sorted order. */
function mapreduce(
  documents: string[],
  reducers: number,
  combiner: boolean,
  speeds: number[],
  backup: boolean,
  t: Tracer,
): [string, number][] {
  const job = new Job(documents, reducers, t);
  const words = documents.map((document) => document.split(' ').length);
  let shuffled = 0;
  for (let m = 0; m < job.maps; m++) {
    t.set('task', `M${m + 1}`);
    job.tasks.set(m, INPUT, words[m]);
    job.tasks.set(m, PER_ITEM, speeds[m]);
    job.tasks.set(m, START, 0);
    shuffled += job.mapTask(m, combiner);
    t.set('pairs shuffled', shuffled);
  }
  t.set('task', null);
  if (combiner) {
    t.note(
      `With the combiner ${shuffled} pairs cross the network; without it there would be ${words.reduce((a, b) => a + b, 0)}`,
    );
  }
  const mapEnd = job.scheduleMaps(words, speeds, backup);
  t.set('map phase ends', mapEnd);
  let heaviest = 0;
  for (let r = 0; r < reducers; r++) {
    job.tasks.set(job.maps + r, INPUT, job.received[r].length);
    job.tasks.set(job.maps + r, PER_ITEM, 1);
    if (job.received[r].length > job.received[heaviest].length) {
      heaviest = r;
    }
  }
  if (2 * job.received[heaviest].length * reducers > 3 * shuffled) {
    // more than half as much again as its fair share
    t.note(
      `Reducer ${heaviest} receives ${job.received[heaviest].length} of the ${shuffled} pairs: ` +
        'the job must wait for it',
    );
  }
  let jobEnd = mapEnd;
  for (let r = 0; r < reducers; r++) {
    jobEnd = Math.max(jobEnd, job.reduce(r, mapEnd));
  }
  t.set('job ends', jobEnd);
  return job.output;
}

export function run(
  input: { documents: string[]; reducers: number; combiner: boolean; speeds: number[]; backup: boolean },
  t: Tracer,
): void {
  t.legend('done', 'Reduced');
  t.legend('rejected', 'Killed');
  mapreduce(input.documents, input.reducers, input.combiner, input.speeds, input.backup, t);
}
