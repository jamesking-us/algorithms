// External merge sort: sort data that does not fit in memory by sorting memory-sized chunks, then merging them.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * The data is on a disk and only memorySize values fit in memory at once.
 *
 * <p>A merge takes up to fanIn runs at a time. It keeps the front value of each in memory and
 * uses the slots that are left as an output buffer, so it needs 2 &lt;= fanIn &lt; memorySize.
 */
public final class ExternalMergeSort {
    /** The first and last position of a sorted run on a disk. */
    private record Run(int first, int last) {}

    private final Tracer t;
    private final int n;
    // The data starts on disk A. Each merge pass reads one disk and writes the other.
    private final TracedArray[] disks;
    private final TracedArray memory;
    private final int memorySize;
    private final int fanIn;
    private int passes;
    private int reads; // values read from a disk
    private int writes; // values written to a disk

    public ExternalMergeSort(Tracer t, int[] values, int memorySize, int fanIn) {
        this.t = t;
        this.n = values.length;
        this.disks = new TracedArray[] {t.array("disk A", values), t.array("disk B", new int[n])};
        this.memory = t.array("memory", new int[memorySize]);
        this.memorySize = memorySize;
        this.fanIn = fanIn;
        disks[1].extent(0, n);
        memory.extent(0, memorySize);
    }

    /** Sort the data and return which disk it ends up on: 0 for A, 1 for B. */
    public int sort() {
        List<Run> runs = makeRuns();
        int source = 0;
        while (runs.size() > 1) {
            runs = mergePass(source, runs);
            source = 1 - source;
        }
        TracedArray result = disks[source];
        if (n > 0) {
            result.range(runName(0), 0, -1);
        }
        for (int i = 0; i < n; i++) {
            result.mark(i, "done");
        }
        return source;
    }

    /** Pass 1: read a memory-load at a time, sort it in memory and write it back as a run. */
    private List<Run> makeRuns() {
        startPass("read the input one memory-load at a time, sort it, and write it back as a run");
        TracedArray disk = disks[0];
        List<Run> runs = new ArrayList<>();
        for (int lo = 0; lo < n; lo += memorySize) {
            int hi = Math.min(lo + memorySize, n) - 1;
            disk.range("chunk", lo, hi);
            for (int i = lo; i <= hi; i++) {
                memory.set(i - lo, disk.get(i));
            }
            reads += hi - lo + 1;
            showIo();
            insertionSort(memory, hi - lo + 1);
            for (int i = lo; i <= hi; i++) {
                disk.set(i, memory.peek(i - lo));
            }
            writes += hi - lo + 1;
            showIo();
            memory.extent(0, memorySize);
            disk.range(runName(runs.size()), lo, hi);
            runs.add(new Run(lo, hi));
        }
        if (n > 0) {
            disk.range("chunk", 0, -1);
        }
        return runs;
    }

    /** Merge the runs on one disk, fanIn at a time, into longer runs on the other. Return the new runs. */
    private List<Run> mergePass(int source, List<Run> runs) {
        startPass("merge the runs " + fanIn + " at a time onto " + (source == 0 ? "disk B" : "disk A"));
        TracedArray target = disks[1 - source];
        List<Run> merged = new ArrayList<>();
        for (int first = 0; first < runs.size(); first += fanIn) {
            int count = Math.min(fanIn, runs.size() - first);
            merged.add(merge(disks[source], runs, first, count, target, merged.size()));
        }
        disks[source].extent(0, n); // the old runs are no longer needed: their space is free again
        return merged;
    }

    /** Merge runs[first .. first+count-1] of the source into one run at the same positions of the target. */
    private Run merge(TracedArray source, List<Run> runs, int first, int count, TracedArray target, int index) {
        int start = runs.get(first).first();
        int end = runs.get(first + count - 1).last();
        int capacity = memorySize - count; // the output buffer is whatever the run fronts leave free
        target.range(runName(index), start, end); // where the merged run will be
        memory.range("fronts", 0, count - 1);
        memory.range("output buffer", count, memorySize - 1);
        int[] nextUnread = new int[count];
        for (int r = 0; r < count; r++) {
            nextUnread[r] = runs.get(first + r).first();
        }
        for (int r = 0; r < count; r++) { // slot r of memory holds the front value of the r-th of these runs
            readFront(source, r, first + r, nextUnread[r], runs.get(first + r).last());
            nextUnread[r]++;
        }
        List<Integer> live = new ArrayList<>(); // the runs that still have a front value in memory
        for (int r = 0; r < count; r++) {
            live.add(r);
        }
        int written = start; // where on the target the next value goes
        int buffered = 0;
        while (!live.isEmpty()) {
            int best = live.get(0);
            for (int r : live.subList(1, live.size())) {
                if (memory.less(r, best)) { // strictly smaller, so equal values leave in the order of their runs
                    best = r;
                }
            }
            memory.set(count + buffered, memory.peek(best));
            buffered++;
            if (nextUnread[best] <= runs.get(first + best).last()) {
                readFront(source, best, first + best, nextUnread[best], runs.get(first + best).last());
                nextUnread[best]++;
            } else {
                memory.mark(best, "rejected"); // this run is used up
                live.remove(Integer.valueOf(best));
            }
            if (buffered == capacity || live.isEmpty()) { // the buffer is full, or nothing more is coming: write it out
                for (int i = 0; i < buffered; i++) {
                    target.set(written + i, memory.peek(count + i));
                }
                memory.extent(count, memorySize);
                writes += buffered;
                showIo();
                written += buffered;
                buffered = 0;
            }
        }
        for (int r = 0; r < count; r++) {
            memory.mark(r, "idle");
        }
        memory.range("fronts", 0, -1);
        memory.range("output buffer", 0, -1);
        memory.extent(0, memorySize);
        return new Run(start, end);
    }

    /** Read the value at `position` of a run into its slot in memory. The run now starts one further on. */
    private void readFront(TracedArray source, int slot, int run, int position, int last) {
        memory.set(slot, source.get(position));
        reads++;
        source.range(runName(run), position + 1, last);
    }

    private void startPass(String what) {
        passes++;
        t.set("passes", passes);
        t.note("Pass " + passes + ": " + what);
    }

    private void showIo() {
        t.set("disk I/O", reads + " read, " + writes + " written");
    }

    /** Sort a[0..n-1] in memory. Any in-memory sort will do here. */
    private static void insertionSort(TracedArray a, int n) {
        for (int i = 1; i < n; i++) {
            int j = i;
            while (j > 0 && a.less(j, j - 1)) {
                a.swap(j - 1, j);
                j--;
            }
        }
    }

    /** What a run is called on screen: "1st run" is the leftmost on its disk. */
    private static String runName(int index) {
        String[] suffixes = {"st", "nd", "rd"};
        return (index + 1) + (index < 3 ? suffixes[index] : "th") + " run";
    }

    public static void run(Json input, Tracer t) {
        int[] values = input.get("values").asIntArray();
        new ExternalMergeSort(t, values, input.get("memory").asInt(), input.get("fan_in").asInt()).sort();
    }
}
