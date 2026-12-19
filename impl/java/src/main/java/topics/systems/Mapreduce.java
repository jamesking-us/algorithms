// MapReduce, counting words. Each map task reads one split of the input and emits a pair (word, 1)
// for every word; a combiner, if used, adds up the pairs of one task before they leave it. A partition
// function, hash(word) mod R, sends every pair for a word to the same one of R reducers. Each reducer
// sorts the pairs it received by word, so equal words sit together, and adds up each word's counts. The
// job ends when the slowest reducer does. Near the end of the map phase the master starts a backup copy
// of a task that is still running, and takes whichever copy finishes first.
package topics.systems;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Mapreduce {
    private Mapreduce() {}

    private static final int INPUT = 0, PER_ITEM = 1, START = 2, FINISH = 3; // the columns of the tasks table

    /** A word and its count. */
    public record Pair(String word, int count) {}

    /** The 32-bit FNV-1a hash of an ASCII string, as an unsigned value in a long. */
    public static long fnv1a(String text) {
        int h = 0x811C9DC5;
        for (int i = 0; i < text.length(); i++) {
            h ^= text.charAt(i);
            h *= 16777619;
        }
        return Integer.toUnsignedLong(h);
    }

    public static int partition(String word, int reducers) {
        return (int) (fnv1a(word) % reducers);
    }

    public static final class Job {
        private final Tracer t;
        private final List<String> documents;
        private final int maps;
        private final TracedText split;
        private final TracedBuckets shuffle;
        private final List<List<Pair>> received = new ArrayList<>(); // each bucket's pairs
        private final TracedGrid tasks;
        private final TracedGrid counts;
        private final List<Pair> output = new ArrayList<>();

        public Job(List<String> documents, int reducers, Tracer t) {
            this.t = t;
            this.documents = documents;
            this.maps = documents.size();
            this.split = t.text("split", "");
            List<String> bucketLabels = new ArrayList<>();
            for (int r = 0; r < reducers; r++) {
                bucketLabels.add("reducer " + r);
                received.add(new ArrayList<>());
            }
            this.shuffle = t.buckets("shuffle", reducers, bucketLabels);
            List<String> rowLabels = new ArrayList<>();
            for (int m = 0; m < maps; m++) {
                rowLabels.add("M" + (m + 1));
            }
            for (int r = 0; r < reducers; r++) {
                rowLabels.add("R" + r);
            }
            this.tasks = t.table("tasks", rowLabels, List.of("input", "per item", "start", "finish"));
            this.counts = t.table("counts", List.of(), List.of("reducer", "count"));
        }

        public int maps() {
            return maps;
        }

        public TracedGrid tasks() {
            return tasks;
        }

        public int received(int r) {
            return received.get(r).size();
        }

        public List<Pair> output() {
            return output;
        }

        /** Send a pair to the reducer its word belongs to. Its entry is keyed by the map task. */
        private void emit(int m, String word, int count) {
            int r = partition(word, shuffle.count());
            shuffle.put(r, m + 1, count, word);
            received.get(r).add(new Pair(word, count));
        }

        /** Read one split and emit its pairs. Return how many pairs left the task. */
        public int mapTask(int m, boolean combiner) {
            String document = documents.get(m);
            split.clear();
            split.append(document);
            String[] words = document.split(" ");
            List<String> localWords = new ArrayList<>(); // with a combiner: each word once, in order of first appearance
            List<Integer> localCounts = new ArrayList<>();
            int start = 0;
            for (String word : words) {
                split.range("word", start, start + word.length() - 1);
                start += word.length() + 1;
                if (!combiner) {
                    emit(m, word, 1);
                } else if (localWords.contains(word)) {
                    int k = localWords.indexOf(word);
                    localCounts.set(k, localCounts.get(k) + 1);
                } else {
                    localWords.add(word);
                    localCounts.add(1);
                }
            }
            split.range("word", 1, 0);
            if (!combiner) {
                return words.length;
            }
            for (int k = 0; k < localWords.size(); k++) {
                emit(m, localWords.get(k), localCounts.get(k));
            }
            return localWords.size();
        }

        /**
         * Each map task runs on its own worker for words[m] * speeds[m] ticks. With backup tasks, once only one
         * task is still running, the worker that finished first runs a second copy of it. Return the time the
         * map phase ends.
         */
        public int scheduleMaps(int[] words, int[] speeds, boolean backup) {
            int[] finish = new int[maps];
            for (int m = 0; m < maps; m++) {
                finish[m] = words[m] * speeds[m];
            }
            for (int m = 0; m < maps; m++) {
                tasks.set(m, FINISH, finish[m]);
            }
            int last = 0; // the task still running when every other has finished
            for (int m = 1; m < maps; m++) {
                if (finish[m] > finish[last]) {
                    last = m;
                }
            }
            int end = finish[last];
            if (!backup || maps < 2) {
                return end;
            }
            int launch = 0;
            int idle = 0; // the worker that has been idle longest
            for (int m = 0; m < maps; m++) {
                if (m != last) {
                    launch = Math.max(launch, finish[m]);
                }
                if (finish[m] < finish[idle]) {
                    idle = m;
                }
            }
            int copy = launch + words[last] * speeds[idle];
            int row = tasks.addRow("backup of M" + (last + 1));
            tasks.set(row, INPUT, words[last]);
            tasks.set(row, PER_ITEM, speeds[idle]);
            tasks.set(row, START, launch);
            tasks.set(row, FINISH, copy);
            if (copy < end) {
                tasks.mark(last, FINISH, "rejected");
                tasks.mark(row, FINISH, "done");
                t.note("At tick " + launch + " only M" + (last + 1) + " is still running: a backup copy on the worker that ran M"
                        + (idle + 1) + " finishes at " + copy + ", before the original would at " + end
                        + ", so the original is killed");
                return copy;
            }
            tasks.mark(row, FINISH, "rejected");
            t.note("The backup copy of M" + (last + 1) + " would finish at " + copy + ", no sooner than the original: it is wasted work");
            return end;
        }

        /** Sort reducer r's pairs by word and add up each word's counts, one tick per pair. Return when it finishes. */
        public int reduce(int r, int start) {
            List<Pair> pairs = received.get(r);
            int n = pairs.size();
            int row = maps + r;
            shuffle.probe(r);
            tasks.set(row, START, start);
            tasks.set(row, FINISH, start + n);
            int[] order = new int[n];
            for (int i = 0; i < n; i++) {
                order[i] = i;
            }
            for (int i = 1; i < n; i++) { // insertion sort by word: stable, so equal words keep their order
                int j = i;
                while (j > 0 && pairs.get(order[j - 1]).word().compareTo(pairs.get(order[j]).word()) > 0) {
                    int swap = order[j - 1];
                    order[j - 1] = order[j];
                    order[j] = swap;
                    j--;
                }
            }
            int k = 0;
            while (k < n) {
                String word = pairs.get(order[k]).word();
                int total = 0;
                while (k < n && pairs.get(order[k]).word().equals(word)) {
                    shuffle.key(r, order[k]);
                    total += pairs.get(order[k]).count();
                    k++;
                }
                int out = counts.addRow(word);
                counts.set(out, 0, r);
                counts.set(out, 1, total);
                output.add(new Pair(word, total));
            }
            shuffle.mark(r, "done");
            return start + n;
        }
    }

    /**
     * Count the words of the documents. Return (word, count) for every word, reducer by reducer, each reducer's
     * words in sorted order.
     */
    public static List<Pair> count(List<String> documents, int reducers, boolean combiner, int[] speeds, boolean backup, Tracer t) {
        Job job = new Job(documents, reducers, t);
        int[] words = new int[documents.size()];
        int allWords = 0;
        for (int m = 0; m < words.length; m++) {
            words[m] = documents.get(m).split(" ").length;
            allWords += words[m];
        }
        int shuffled = 0;
        for (int m = 0; m < job.maps(); m++) {
            t.set("task", "M" + (m + 1));
            job.tasks().set(m, INPUT, words[m]);
            job.tasks().set(m, PER_ITEM, speeds[m]);
            job.tasks().set(m, START, 0);
            shuffled += job.mapTask(m, combiner);
            t.set("pairs shuffled", shuffled);
        }
        t.set("task", null);
        if (combiner) {
            t.note("With the combiner " + shuffled + " pairs cross the network; without it there would be " + allWords);
        }
        int mapEnd = job.scheduleMaps(words, speeds, backup);
        t.set("map phase ends", mapEnd);
        int heaviest = 0;
        for (int r = 0; r < reducers; r++) {
            job.tasks().set(job.maps() + r, INPUT, job.received(r));
            job.tasks().set(job.maps() + r, PER_ITEM, 1);
            if (job.received(r) > job.received(heaviest)) {
                heaviest = r;
            }
        }
        if (2 * job.received(heaviest) * reducers > 3 * shuffled) { // more than half as much again as its fair share
            t.note("Reducer " + heaviest + " receives " + job.received(heaviest) + " of the " + shuffled + " pairs: the job must wait for it");
        }
        int jobEnd = mapEnd;
        for (int r = 0; r < reducers; r++) {
            jobEnd = Math.max(jobEnd, job.reduce(r, mapEnd));
        }
        t.set("job ends", jobEnd);
        return job.output();
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Reduced");
        t.legend("rejected", "Killed");
        List<String> documents = new ArrayList<>();
        for (Json d : input.get("documents").asList()) {
            documents.add(d.asString());
        }
        count(documents, input.get("reducers").asInt(), input.get("combiner").asBoolean(), input.get("speeds").asIntArray(),
                input.get("backup").asBoolean(), t);
    }
}
