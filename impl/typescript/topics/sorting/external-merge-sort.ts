// External merge sort: sort data that does not fit in memory by sorting memory-sized chunks, then merging them.
import type { TracedArray, Tracer } from '#algoviz';

type Run = [number, number]; // the first and last position of a sorted run on a disk

/**
 * The data is on a disk and only `memorySize` values fit in memory at once.
 *
 * A merge takes up to `fanIn` runs at a time. It keeps the front value of each in memory and
 * uses the slots that are left as an output buffer, so it needs 2 <= fanIn < memorySize.
 */
class ExternalMergeSort {
  private readonly t: Tracer;
  private readonly n: number;
  private readonly disks: TracedArray[];
  private readonly memory: TracedArray;
  private readonly memorySize: number;
  private readonly fanIn: number;
  private passes = 0;
  private reads = 0; // values read from a disk
  private writes = 0; // values written to a disk

  constructor(t: Tracer, values: number[], memorySize: number, fanIn: number) {
    this.t = t;
    this.n = values.length;
    // The data starts on disk A. Each merge pass reads one disk and writes the other.
    this.disks = [t.array('disk A', values), t.array('disk B', new Array<number>(this.n).fill(0))];
    this.memory = t.array('memory', new Array<number>(memorySize).fill(0));
    this.memorySize = memorySize;
    this.fanIn = fanIn;
    this.disks[1].extent(0, this.n);
    this.memory.extent(0, memorySize);
  }

  /** Sort the data and return which disk it ends up on: 0 for A, 1 for B. */
  sort(): number {
    let runs = this.makeRuns();
    let source = 0;
    while (runs.length > 1) {
      runs = this.mergePass(source, runs);
      source = 1 - source;
    }
    const result = this.disks[source];
    if (this.n > 0) {
      result.range(runName(0), 0, -1);
    }
    for (let i = 0; i < this.n; i++) {
      result.mark(i, 'done');
    }
    return source;
  }

  /** Pass 1: read a memory-load at a time, sort it in memory and write it back as a run. */
  private makeRuns(): Run[] {
    this.startPass('read the input one memory-load at a time, sort it, and write it back as a run');
    const disk = this.disks[0];
    const memory = this.memory;
    const runs: Run[] = [];
    for (let lo = 0; lo < this.n; lo += this.memorySize) {
      const hi = Math.min(lo + this.memorySize, this.n) - 1;
      disk.range('chunk', lo, hi);
      for (let i = lo; i <= hi; i++) {
        memory.set(i - lo, disk.get(i));
      }
      this.reads += hi - lo + 1;
      this.showIo();
      insertionSort(memory, hi - lo + 1);
      for (let i = lo; i <= hi; i++) {
        disk.set(i, memory.peek(i - lo));
      }
      this.writes += hi - lo + 1;
      this.showIo();
      memory.extent(0, this.memorySize);
      disk.range(runName(runs.length), lo, hi);
      runs.push([lo, hi]);
    }
    if (this.n > 0) {
      disk.range('chunk', 0, -1);
    }
    return runs;
  }

  /** Merge the runs on one disk, fanIn at a time, into longer runs on the other. Return the new runs. */
  private mergePass(source: number, runs: Run[]): Run[] {
    this.startPass(`merge the runs ${this.fanIn} at a time onto ${source === 0 ? 'disk B' : 'disk A'}`);
    const target = this.disks[1 - source];
    const merged: Run[] = [];
    for (let first = 0; first < runs.length; first += this.fanIn) {
      const count = Math.min(this.fanIn, runs.length - first);
      merged.push(this.merge(this.disks[source], runs, first, count, target, merged.length));
    }
    this.disks[source].extent(0, this.n); // the old runs are no longer needed: their space is free again
    return merged;
  }

  /** Merge runs[first .. first+count-1] of the source into one run at the same positions of the target. */
  private merge(source: TracedArray, runs: Run[], first: number, count: number, target: TracedArray, index: number): Run {
    const memory = this.memory;
    const start = runs[first][0];
    const end = runs[first + count - 1][1];
    const capacity = this.memorySize - count; // the output buffer is whatever the run fronts leave free
    target.range(runName(index), start, end); // where the merged run will be
    memory.range('fronts', 0, count - 1);
    memory.range('output buffer', count, this.memorySize - 1);
    const nextUnread: number[] = [];
    for (let r = 0; r < count; r++) {
      nextUnread.push(runs[first + r][0]);
    }
    for (let r = 0; r < count; r++) { // slot r of memory holds the front value of the r-th of these runs
      this.readFront(source, r, first + r, nextUnread[r], runs[first + r][1]);
      nextUnread[r]++;
    }
    const live: number[] = []; // the runs that still have a front value in memory
    for (let r = 0; r < count; r++) {
      live.push(r);
    }
    let written = start; // where on the target the next value goes
    let buffered = 0;
    while (live.length > 0) {
      let best = live[0];
      for (const r of live.slice(1)) {
        if (memory.less(r, best)) { // strictly smaller, so equal values leave in the order of their runs
          best = r;
        }
      }
      memory.set(count + buffered, memory.peek(best));
      buffered++;
      if (nextUnread[best] <= runs[first + best][1]) {
        this.readFront(source, best, first + best, nextUnread[best], runs[first + best][1]);
        nextUnread[best]++;
      } else {
        memory.mark(best, 'rejected'); // this run is used up
        live.splice(live.indexOf(best), 1);
      }
      if (buffered === capacity || live.length === 0) { // the buffer is full, or nothing more is coming: write it out
        for (let i = 0; i < buffered; i++) {
          target.set(written + i, memory.peek(count + i));
        }
        memory.extent(count, this.memorySize);
        this.writes += buffered;
        this.showIo();
        written += buffered;
        buffered = 0;
      }
    }
    for (let r = 0; r < count; r++) {
      memory.mark(r, 'idle');
    }
    memory.range('fronts', 0, -1);
    memory.range('output buffer', 0, -1);
    memory.extent(0, this.memorySize);
    return [start, end];
  }

  /** Read the value at `position` of a run into its slot in memory. The run now starts one further on. */
  private readFront(source: TracedArray, slot: number, run: number, position: number, last: number): void {
    this.memory.set(slot, source.get(position));
    this.reads++;
    source.range(runName(run), position + 1, last);
  }

  private startPass(what: string): void {
    this.passes++;
    this.t.set('passes', this.passes);
    this.t.note(`Pass ${this.passes}: ${what}`);
  }

  private showIo(): void {
    this.t.set('disk I/O', `${this.reads} read, ${this.writes} written`);
  }
}

/** Sort a[0..n-1] in memory. Any in-memory sort will do here. */
function insertionSort(a: TracedArray, n: number): void {
  for (let i = 1; i < n; i++) {
    let j = i;
    while (j > 0 && a.less(j, j - 1)) {
      a.swap(j - 1, j);
      j--;
    }
  }
}

/** What a run is called on screen: "1st run" is the leftmost on its disk. */
function runName(index: number): string {
  const suffixes = ['st', 'nd', 'rd'];
  return `${index + 1}${index < 3 ? suffixes[index] : 'th'} run`;
}

interface Input {
  values: number[];
  memory: number;
  fan_in: number;
}

export function run(input: Input, t: Tracer): void {
  new ExternalMergeSort(t, input.values, input.memory, input.fan_in).sort();
}
