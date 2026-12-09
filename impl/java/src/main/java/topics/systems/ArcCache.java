// Adaptive replacement cache (ARC): a cache of c pages split between T1, pages seen once lately,
// and T2, pages seen at least twice. Two ghost lists, B1 and B2, remember the pages recently evicted
// from each. A miss that finds its page in a ghost list shows which side was evicted too soon, and
// moves the target size p of T1 towards that side.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ArcCache {
    private ArcCache() {}

    public enum Outcome { HIT, GHOST, MISS }

    /** One of ARC's four lists, least recently used first, drawn as a linked list. */
    private static final class PageList {
        private final TracedNodes nodes;
        private final TracedNode label;
        private final List<TracedNode> items = new ArrayList<>();

        PageList(Tracer t, String name) {
            nodes = t.nodes(name, "list");
            // The first node only carries the list's name; the pages hang off it.
            label = nodes.create(0, name);
            nodes.pointer("head", label);
        }

        int size() {
            return items.size();
        }

        /** Where the page is in the list, or -1. A cache finds it with a hash table, so this is not traced. */
        int find(int page) {
            for (int i = 0; i < items.size(); i++) {
                if (items.get(i).peek() == page) {
                    return i;
                }
            }
            return -1;
        }

        /** Add a page at the most recently used end. */
        void push(int page) {
            TracedNode node = nodes.create(page);
            TracedNode last = items.isEmpty() ? label : items.get(items.size() - 1);
            last.setNext(node);
            items.add(node);
        }

        /** Take out the page at position i (0 is the least recently used) and return it. */
        int remove(int i) {
            TracedNode node = items.remove(i);
            int page = node.peek();
            TracedNode before = i > 0 ? items.get(i - 1) : label;
            before.setNext(node.next());
            nodes.free(node);
            return page;
        }
    }

    private static final class Arc {
        private final Tracer t;
        private final int c;
        private int p = 0; // the target size of T1
        private final PageList t1;
        private final PageList t2;
        private final PageList b1;
        private final PageList b2;

        Arc(Tracer t, int capacity) {
            this.t = t;
            this.c = capacity;
            t1 = new PageList(t, "T1");
            t2 = new PageList(t, "T2");
            b1 = new PageList(t, "B1");
            b2 = new PageList(t, "B2");
            t.set("p", p);
        }

        /** Serve one reference. Return HIT, GHOST (a miss remembered by a ghost list) or MISS. */
        Outcome request(int page) {
            int i = t1.find(page);
            if (i >= 0) {
                t1.remove(i); // seen twice now: it moves to T2
                t2.push(page);
                return Outcome.HIT;
            }
            i = t2.find(page);
            if (i >= 0) {
                t2.remove(i);
                t2.push(page);
                return Outcome.HIT;
            }

            i = b1.find(page);
            if (i >= 0) {
                // Evicted from T1 too soon: T1 should be bigger.
                int delta = b1.size() >= b2.size() ? 1 : b2.size() / b1.size();
                p = Math.min(c, p + delta);
                t.set("p", p);
                replace(false);
                b1.remove(i);
                t2.push(page);
                return Outcome.GHOST;
            }
            i = b2.find(page);
            if (i >= 0) {
                // Evicted from T2 too soon: T2 should be bigger, so T1 smaller.
                int delta = b2.size() >= b1.size() ? 1 : b1.size() / b2.size();
                p = Math.max(0, p - delta);
                t.set("p", p);
                replace(true);
                b2.remove(i);
                t2.push(page);
                return Outcome.GHOST;
            }

            // A page not seen lately. Make room, and keep the ghost lists within their bounds.
            if (t1.size() + b1.size() == c) {
                if (t1.size() < c) {
                    b1.remove(0);
                    replace(false);
                } else {
                    t1.remove(0); // B1 is empty and T1 fills the cache: its oldest page is forgotten
                }
            } else {
                int total = t1.size() + t2.size() + b1.size() + b2.size();
                if (total >= c) {
                    if (total == 2 * c) {
                        b2.remove(0);
                    }
                    replace(false);
                }
            }
            t1.push(page);
            return Outcome.MISS;
        }

        /**
         * Evict from the cache: from T1 if it is over its target p, otherwise from T2. The page
         * is remembered at the recent end of the matching ghost list.
         */
        private void replace(boolean inB2) {
            int size = t1.size();
            if (size > 0 && (size > p || (inB2 && size == p))) {
                b1.push(t1.remove(0));
            } else {
                b2.push(t2.remove(0));
            }
        }
    }

    /** One reference to a plain LRU cache, least recently used first. Untraced. Return whether it hit. */
    private static boolean lruStep(List<Integer> recent, int page, int capacity) {
        boolean hit = recent.remove(Integer.valueOf(page));
        if (!hit && recent.size() == capacity) {
            recent.remove(0);
        }
        recent.add(page);
        return hit;
    }

    /** Serve the references with ARC and with LRU, side by side. Return the hits of each. */
    public static int[] compare(int[] references, int capacity, Tracer t) {
        List<String> columns = new ArrayList<>();
        for (int page : references) {
            columns.add(String.valueOf(page));
        }
        TracedGrid table = t.table("hits", List.of("ARC", "LRU"), columns);
        TracedPlot chart = t.plot("target", List.of("p", "T1 size"), "reference", "pages");
        Arc cache = new Arc(t, capacity);
        List<Integer> recent = new ArrayList<>();
        int[] hits = {0, 0};
        for (int now = 0; now < references.length; now++) {
            int page = references[now];
            Outcome outcome = cache.request(page);
            table.set(0, now, page);
            if (outcome == Outcome.HIT) {
                hits[0]++;
                t.set("ARC hits", hits[0]);
                table.mark(0, now, "target");
            } else {
                table.mark(0, now, outcome == Outcome.GHOST ? "pivot" : "frontier");
            }
            table.set(1, now, page);
            if (lruStep(recent, page, capacity)) {
                hits[1]++;
                t.set("LRU hits", hits[1]);
                table.mark(1, now, "target");
            } else {
                table.mark(1, now, "frontier");
            }
            chart.add("p", now, cache.p);
            chart.add("T1 size", now, cache.t1.size());
        }
        return hits;
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Hit");
        t.legend("frontier", "Miss");
        t.legend("pivot", "Ghost hit");
        compare(input.get("references").asIntArray(), input.get("capacity").asInt(), t);
    }
}
