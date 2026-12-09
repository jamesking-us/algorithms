// Page replacement: when a page is needed and every frame is full, FIFO evicts the page loaded
// longest ago, LRU the page used longest ago, and the optimal policy the page not needed for the
// longest time to come.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class PageReplacement {
    private PageReplacement() {}

    public static final List<String> POLICIES = List.of("FIFO", "LRU", "optimal");

    /** The next position after {@code now} at which {@code page} is referenced, or the number of references if never. */
    private static int nextUse(List<Integer> references, int now, int page) {
        for (int i = now + 1; i < references.size(); i++) {
            if (references.get(i) == page) {
                return i;
            }
        }
        return references.size();
    }

    /** The position of {@code value} in {@code values}, or -1. */
    private static int indexOf(int[] values, int value) {
        for (int i = 0; i < values.length; i++) {
            if (values[i] == value) {
                return i;
            }
        }
        return -1;
    }

    /**
     * Serve every reference under one policy. Column i of the table shows the frames after
     * reference i, with a fault or a hit marked. Return the number of faults.
     */
    public static int simulate(String policy, List<Integer> references, int frameCount, Tracer t) {
        List<String> rows = new ArrayList<>();
        for (int f = 0; f < frameCount; f++) {
            rows.add("frame " + f);
        }
        List<String> columns = new ArrayList<>();
        for (int page : references) {
            columns.add(String.valueOf(page));
        }
        TracedGrid table = t.table(policy, rows, columns);
        TracedQueue order = policy.equals("FIFO") ? t.queue("FIFO queue") : null; // pages in the order they were loaded
        int[] pages = new int[frameCount]; // the page in each frame, or -1 for an empty frame
        Arrays.fill(pages, -1);
        int[] lastUsed = new int[frameCount]; // for LRU: when each frame's page was last referenced
        int faults = 0;
        for (int now = 0; now < references.size(); now++) {
            int page = references.get(now);
            int frame = indexOf(pages, page);
            boolean hit = frame >= 0;
            if (!hit) {
                faults++;
                t.set(policy + " faults", faults);
                frame = indexOf(pages, -1); // an empty frame needs no eviction
                if (frame < 0) {
                    frame = victim(policy, references, now, pages, lastUsed, order, t);
                }
                pages[frame] = page;
                if (order != null) {
                    order.push(page);
                }
            }
            lastUsed[frame] = now;

            for (int f = 0; f < frameCount; f++) { // draw this step's column
                if (pages[f] >= 0) {
                    table.set(f, now, pages[f]);
                }
            }
            table.mark(frame, now, hit ? "target" : "frontier"); // a hit finds its page; a fault brings one in
        }
        return faults;
    }

    /** The frame whose page is evicted. Every frame is full. */
    private static int victim(String policy, List<Integer> references, int now, int[] pages, int[] lastUsed,
            TracedQueue order, Tracer t) {
        if (policy.equals("FIFO")) {
            int oldest = order.pop();
            return indexOf(pages, oldest);
        }
        int frame = 0;
        if (policy.equals("LRU")) {
            for (int f = 1; f < pages.length; f++) {
                if (lastUsed[f] < lastUsed[frame]) {
                    frame = f;
                }
            }
            t.note("Evict page " + pages[frame] + ": its last use, at reference " + lastUsed[frame] + ", is the oldest");
            return frame;
        }
        int farthest = nextUse(references, now, pages[0]);
        for (int f = 1; f < pages.length; f++) {
            int upcoming = nextUse(references, now, pages[f]);
            if (upcoming > farthest) {
                frame = f;
                farthest = upcoming;
            }
        }
        if (farthest == references.size()) {
            t.note("Evict page " + pages[frame] + ": it is never needed again");
        } else {
            t.note("Evict page " + pages[frame] + ": it is next needed at reference " + farthest + ", the furthest ahead");
        }
        return frame;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Fault");
        t.legend("target", "Hit");
        List<Integer> references = new ArrayList<>();
        for (Json page : input.get("references").asList()) {
            references.add(page.asInt());
        }
        int frames = input.get("frames").asInt();
        for (String policy : POLICIES) {
            simulate(policy, references, frames, t);
        }
    }
}
