// Slab allocator: memory for small objects of a few fixed sizes. Each size has a cache, and a
// cache takes whole pages, called slabs, each cut into equal slots for its objects. A cache keeps its
// slabs on three lists: full, partial and empty. An allocation uses a partial slab first, then an
// empty one, and only then takes a new page; a free can move a slab from full to partial or from
// partial to empty. Empty slabs stay with their cache, ready for reuse, until a reclaim gives their
// pages back.
package topics.systems;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class SlabAllocator {
    private static final int FULL = 0; // the lists of each cache
    private static final int PARTIAL = 1;
    private static final int EMPTY = 2;
    private static final int SIZE = 0; // column 0 of the pages table shows which cache owns the page

    private static final class Slab {
        final int page;
        final String[] objects; // the object in each slot, null if it is free

        Slab(int page, int slots) {
            this.page = page;
            this.objects = new String[slots];
        }

        int inUse() {
            int count = 0;
            for (String name : objects) {
                if (name != null) {
                    count++;
                }
            }
            return count;
        }

        boolean isFull() {
            return inUse() == objects.length;
        }

        int firstFree() {
            for (int slot = 0; slot < objects.length; slot++) {
                if (objects[slot] == null) {
                    return slot;
                }
            }
            return -1;
        }
    }

    private record Place(Slab slab, int slot, int cache) {}

    private final int[] sizes;
    private final int pageSize;
    private final Tracer t;
    private final TracedBuckets[] views = new TracedBuckets[3]; // full, partial and empty slabs
    private final TracedGrid pages;
    private final List<List<List<Slab>>> lists = new ArrayList<>(); // cache -> list -> slabs, as on screen
    private final int[] owner; // the cache that owns each page, -1 if it is free
    private final Map<String, Place> where = new HashMap<>(); // object -> its slab, slot and cache

    public SlabAllocator(int[] sizes, int pageSize, int pageCount, Tracer t) {
        this.sizes = sizes;
        this.pageSize = pageSize;
        this.t = t;
        // One row of buckets per kind of list, with a bucket for each cache.
        List<String> sizesShown = new ArrayList<>();
        for (int size : sizes) {
            sizesShown.add(Integer.toString(size));
        }
        String[] kinds = {"full", "partial", "empty"};
        for (int kind = 0; kind < 3; kind++) {
            views[kind] = t.buckets(kinds[kind] + " slabs", sizes.length, sizesShown);
        }
        int most = pageSize / sizes[0];
        List<String> rows = new ArrayList<>();
        for (int p = 0; p < pageCount; p++) {
            rows.add("page " + p);
        }
        List<String> cols = new ArrayList<>();
        cols.add("size");
        for (int s = 0; s < most; s++) {
            cols.add(Integer.toString(s));
        }
        this.pages = t.table("pages", rows, cols);
        for (int cache = 0; cache < sizes.length; cache++) {
            lists.add(List.of(new ArrayList<>(), new ArrayList<>(), new ArrayList<>()));
        }
        this.owner = new int[pageCount];
        Arrays.fill(owner, -1);
    }

    private List<Slab> list(int cache, int kind) {
        return lists.get(cache).get(kind);
    }

    /** Move a slab from one of its cache's lists to the end of another. */
    private void move(Slab slab, int cache, int source, int target) {
        int index = list(cache, source).indexOf(slab);
        list(cache, source).remove(index);
        views[source].remove(cache, index);
        list(cache, target).add(slab);
        views[target].put(cache, slab.page, slab.inUse(), "p" + slab.page);
    }

    /** Update the count of objects in use shown beside a slab on its list. */
    private void showCount(Slab slab, int cache, int kind) {
        views[kind].setValue(cache, list(cache, kind).indexOf(slab), slab.inUse());
    }

    /** Take the lowest free page and cut it into slots for the cache's objects. */
    private Slab newSlab(int cache) {
        int page = -1;
        for (int p = 0; p < owner.length; p++) {
            if (owner[p] < 0) {
                page = p;
                break;
            }
        }
        if (page < 0) {
            return null;
        }
        owner[page] = cache;
        Slab slab = new Slab(page, pageSize / sizes[cache]);
        pages.set(page, SIZE, sizes[cache]);
        for (int slot = 0; slot < slab.objects.length; slot++) {
            pages.mark(page, slot + 1, "frontier"); // a free slot
        }
        list(cache, EMPTY).add(slab);
        views[EMPTY].put(cache, page, 0, "p" + page);
        return slab;
    }

    /** Place an object of {@code size} bytes in the smallest cache that fits it. */
    public boolean alloc(String name, int size) {
        int cache = 0;
        while (cache < sizes.length && sizes[cache] < size) {
            cache++;
        }
        if (cache == sizes.length) {
            t.note("No cache holds objects of " + size + " bytes: " + name + " fails");
            return false;
        }
        t.set("cache", sizes[cache]);
        views[PARTIAL].probe(cache);
        Slab slab;
        if (!list(cache, PARTIAL).isEmpty()) {
            slab = list(cache, PARTIAL).get(0);
        } else {
            views[EMPTY].probe(cache);
            if (list(cache, EMPTY).isEmpty() && newSlab(cache) == null) {
                t.note("Every page belongs to a slab and the " + sizes[cache] + "-byte cache has no free slot: " + name
                        + " fails");
                return false;
            }
            slab = list(cache, EMPTY).get(0);
            move(slab, cache, EMPTY, PARTIAL);
        }
        int slot = slab.firstFree();
        slab.objects[slot] = name;
        pages.setText(slab.page, slot + 1, name);
        pages.mark(slab.page, slot + 1, "done");
        where.put(name, new Place(slab, slot, cache));
        if (slab.isFull()) {
            move(slab, cache, PARTIAL, FULL);
        } else {
            showCount(slab, cache, PARTIAL);
        }
        return true;
    }

    /** Give an object's slot back to its slab. A name that holds no object is ignored. */
    public void free(String name) {
        Place place = where.remove(name);
        if (place == null) {
            return;
        }
        Slab slab = place.slab();
        int slot = place.slot();
        int cache = place.cache();
        boolean wasFull = slab.isFull();
        slab.objects[slot] = null;
        pages.clear(slab.page, slot + 1);
        pages.mark(slab.page, slot + 1, "frontier");
        if (wasFull) {
            move(slab, cache, FULL, PARTIAL);
        }
        if (slab.inUse() == 0) {
            move(slab, cache, PARTIAL, EMPTY);
        } else if (!wasFull) {
            showCount(slab, cache, PARTIAL);
        }
    }

    /** Give the pages of every empty slab back. Return how many were freed. */
    public int reclaim() {
        int freed = 0;
        for (int cache = 0; cache < sizes.length; cache++) {
            views[EMPTY].probe(cache);
            while (!list(cache, EMPTY).isEmpty()) {
                Slab slab = list(cache, EMPTY).remove(0);
                views[EMPTY].remove(cache, 0);
                pages.clear(slab.page, SIZE);
                for (int slot = 0; slot < slab.objects.length; slot++) {
                    pages.mark(slab.page, slot + 1, "idle");
                }
                owner[slab.page] = -1;
                freed++;
            }
        }
        t.note("Reclaim: " + freed + " empty slabs give their pages back");
        return freed;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Free slot");
        t.legend("done", "In use");
        SlabAllocator allocator = new SlabAllocator(input.get("sizes").asIntArray(), input.get("page_size").asInt(),
                input.get("pages").asInt(), t);
        for (Json op : input.get("ops").asList()) {
            String kind = op.get(0).asString();
            if (kind.equals("alloc")) {
                allocator.alloc(op.get(1).asString(), op.get(2).asInt());
            } else if (kind.equals("free")) {
                allocator.free(op.get(1).asString());
            } else {
                allocator.reclaim();
            }
        }
    }
}
