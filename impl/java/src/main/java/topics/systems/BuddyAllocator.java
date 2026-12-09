// Buddy allocator: a heap of 2^k units is handed out in blocks whose sizes are powers of two. A
// request is rounded up to a power of two, and a larger free block is split in halves, called
// buddies, until one half is the right size. When a block is freed and its buddy is free and whole,
// the two merge back into the block they were split from.
package topics.systems;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedBuckets;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class BuddyAllocator {
    private final Tracer t;
    private final int top; // the heap is one block of 2^top units
    private final TracedArray memory;
    private final TracedNodes tree;
    private final TracedBuckets freeLists;
    private final Map<List<Integer>, TracedNode> blocks = new HashMap<>(); // [address, order] -> the block's node
    private final Map<String, int[]> allocated = new HashMap<>(); // name -> address, order, units asked for
    private int wasted;

    public BuddyAllocator(Tracer t, int size) {
        this.t = t;
        this.top = orderFor(size);
        // The first unit of every block, free or allocated, holds the block's size.
        int[] units = new int[size];
        units[0] = size;
        this.memory = t.array("memory", units);
        this.tree = t.nodes("blocks", "tree");
        this.freeLists = t.buckets("free lists", top + 1); // list k holds the free blocks of 2^k units
        TracedNode root = newBlock(0, top);
        tree.pointer("root", root);
        freeLists.put(top, 0, "@0");
    }

    /** The smallest k with 2^k >= units. */
    private static int orderFor(int units) {
        int order = 0;
        while ((1 << order) < units) {
            order++;
        }
        return order;
    }

    private TracedNode newBlock(int address, int order) {
        TracedNode node = tree.create(1 << order);
        node.note("@" + address);
        blocks.put(List.of(address, order), node);
        return node;
    }

    /** Give {@code name} a block of at least {@code units} units. Return its address, or -1. */
    public int malloc(String name, int units) {
        int order = orderFor(units);
        int k = order;
        while (k <= top) {
            freeLists.probe(k);
            if (freeLists.size(k) > 0) {
                break;
            }
            k++; // nothing free of this size: look at the next size up
        }
        if (k > top) {
            t.note("No free block has " + (1 << order) + " or more units: " + name + " fails");
            return -1;
        }

        int address = freeLists.key(k, 0);
        freeLists.remove(k, 0);
        while (k > order) {
            // Split: keep the lower half and put its buddy, the upper half, on the free list.
            k--;
            int buddy = address + (1 << k);
            TracedNode parent = blocks.get(List.of(address, k + 1));
            parent.mark("visited");
            parent.setLeft(newBlock(address, k));
            parent.setRight(newBlock(buddy, k));
            memory.set(address, 1 << k);
            memory.set(buddy, 1 << k);
            freeLists.put(k, buddy, "@" + buddy);
        }
        blocks.get(List.of(address, order)).mark("done");
        memory.range(name, address, address + (1 << order) - 1);
        allocated.put(name, new int[] {address, order, units});
        wasted += (1 << order) - units;
        t.set("wasted inside blocks", wasted);
        return address;
    }

    /**
     * Return {@code name}'s block, merging it with its buddy for as long as the buddy is free.
     * A name that holds no block is ignored.
     */
    public void free(String name) {
        int[] block = allocated.remove(name);
        if (block == null) {
            return;
        }
        int address = block[0];
        int order = block[1];
        wasted -= (1 << order) - block[2];
        t.set("wasted inside blocks", wasted);
        memory.range(name, 1, 0);
        blocks.get(List.of(address, order)).mark("idle");
        while (order < top) {
            int buddy = address ^ (1 << order); // the other half of the block this one was split from
            freeLists.probe(order);
            int found = -1;
            for (int i = 0; i < freeLists.size(order); i++) {
                if (freeLists.key(order, i) == buddy) {
                    found = i;
                    break;
                }
            }
            if (found < 0) {
                break; // the buddy is in use, or split: no merge
            }
            freeLists.remove(order, found);
            int low = Math.min(address, buddy);
            memory.set(Math.max(address, buddy), 0); // the upper half's header becomes ordinary space
            memory.set(low, 1 << (order + 1));
            tree.free(blocks.remove(List.of(low, order)));
            tree.free(blocks.remove(List.of(low + (1 << order), order)));
            blocks.get(List.of(low, order + 1)).mark("idle");
            address = low;
            order++;
        }
        freeLists.put(order, address, "@" + address);
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Allocated");
        t.legend("visited", "Split");
        BuddyAllocator allocator = new BuddyAllocator(t, input.get("size").asInt());
        for (Json request : input.get("requests").asList()) {
            String kind = request.get(0).asString();
            if (kind.equals("malloc")) {
                allocator.malloc(request.get(1).asString(), request.get(2).asInt());
            } else if (kind.equals("free")) {
                allocator.free(request.get(1).asString());
            }
        }
    }
}
