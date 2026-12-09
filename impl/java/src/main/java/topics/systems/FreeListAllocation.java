// Free-list allocation: the free blocks of a heap are kept in a list in address order. A request
// takes the first block big enough (first fit), the smallest (best fit) or the largest (worst fit)
// and splits off what it needs; a freed block is merged with free neighbours.
package topics.systems;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.HashMap;
import java.util.Map;

public final class FreeListAllocation {
    private final Tracer t;
    private final String fit;
    private final TracedArray memory;
    private final TracedNodes blocks;
    private final Map<Integer, Integer> start = new HashMap<>(); // node id -> address of the free block it stands for
    private final Map<String, int[]> allocated = new HashMap<>(); // name -> {address, size}
    private TracedNode head;

    public FreeListAllocation(Tracer t, int size, String fit) {
        this.t = t;
        this.fit = fit;
        // The first unit of every block is its header and holds the block's size.
        int[] units = new int[size];
        units[0] = size;
        this.memory = t.array("memory", units);
        this.blocks = t.nodes("free list", "list");
        head = newFreeBlock(0, size);
        blocks.pointer("head", head);
        showFreeSpace();
    }

    private TracedNode newFreeBlock(int address, int size) {
        TracedNode node = blocks.create(size);
        node.note("@" + address);
        start.put(node.id(), address);
        return node;
    }

    /** Reserve {@code size} units for {@code name}. Return the address, or -1 if no free block is big enough. */
    public int malloc(String name, int size) {
        TracedNode prev = null;
        TracedNode node = head;
        TracedNode chosen = null;
        TracedNode chosenPrev = null;
        while (node != null) {
            blocks.pointer("cur", node);
            int block = node.value();
            if (block >= size) {
                if (fit.equals("first")) {
                    chosen = node;
                    chosenPrev = prev;
                    break;
                }
                if (chosen == null || (fit.equals("best") && block < chosen.peek())
                        || (fit.equals("worst") && block > chosen.peek())) {
                    chosen = node;
                    chosenPrev = prev;
                    blocks.pointer("choice", chosen);
                }
            }
            prev = node;
            node = node.next();
        }
        if (head != null) {
            blocks.drop("cur");
        }
        if (chosen != null && !fit.equals("first")) {
            blocks.drop("choice");
        }
        if (chosen == null) {
            t.note("No free block holds " + size + " units, although " + totalFree() + " units are free: " + name + " fails");
            return -1;
        }

        int address = start.get(chosen.id());
        int left = chosen.peek() - size;
        if (left == 0) {
            // An exact fit: the whole block leaves the free list.
            if (chosenPrev == null) {
                head = chosen.next();
                blocks.pointer("head", head);
            } else {
                chosenPrev.setNext(chosen.next());
            }
            blocks.free(chosen);
        } else {
            // Split: the front is handed out and the rest stays free.
            chosen.setValue(left);
            start.put(chosen.id(), address + size);
            chosen.note("@" + (address + size));
            memory.set(address + size, left);
        }
        memory.set(address, size);
        memory.range(name, address, address + size - 1);
        allocated.put(name, new int[] {address, size});
        showFreeSpace();
        return address;
    }

    /**
     * Return {@code name}'s block to the free list, merging it with a free block on either side.
     * A name that holds no block (its malloc failed) is ignored.
     */
    public void free(String name) {
        int[] taken = allocated.remove(name);
        if (taken == null) {
            return;
        }
        int address = taken[0];
        int size = taken[1];
        memory.range(name, 1, 0);
        // Find its place in address order: after prev, before node.
        TracedNode prev = null;
        TracedNode node = head;
        while (node != null && start.get(node.id()) < address) {
            blocks.pointer("cur", node);
            prev = node;
            node = node.next();
        }
        if (prev != null) {
            blocks.drop("cur");
        }
        TracedNode block = newFreeBlock(address, size);
        block.setNext(node);
        if (prev == null) {
            head = block;
            blocks.pointer("head", head);
        } else {
            prev.setNext(block);
        }

        if (node != null && address + size == start.get(node.id())) {
            // The block after is free too: absorb it.
            int following = node.value();
            block.setValue(size + following);
            memory.set(address, size + following);
            memory.set(address + size, 0); // its header is now ordinary space
            block.setNext(node.next());
            blocks.free(node);
        }
        if (prev != null && start.get(prev.id()) + prev.peek() == address) {
            // The block before is free too: it absorbs this one.
            int preceding = prev.value();
            int merged = preceding + block.peek();
            prev.setValue(merged);
            memory.set(start.get(prev.id()), merged);
            memory.set(address, 0);
            prev.setNext(block.next());
            blocks.free(block);
        }
        showFreeSpace();
    }

    public int totalFree() {
        int total = 0;
        for (TracedNode node = head; node != null; node = node.next()) {
            total += node.peek();
        }
        return total;
    }

    public int largestFree() {
        int largest = 0;
        for (TracedNode node = head; node != null; node = node.next()) {
            largest = Math.max(largest, node.peek());
        }
        return largest;
    }

    /** Fragmentation at a glance: all the free space, and the most of it one request can get. */
    private void showFreeSpace() {
        t.set("total free", totalFree());
        t.set("largest free block", largestFree());
    }

    public static void run(Json input, Tracer t) {
        FreeListAllocation allocator = new FreeListAllocation(t, input.get("size").asInt(), input.get("fit").asString());
        for (Json request : input.get("requests").asList()) {
            String kind = request.get(0).asString();
            switch (kind) {
                case "malloc" -> allocator.malloc(request.get(1).asString(), request.get(2).asInt());
                case "free" -> allocator.free(request.get(1).asString());
                default -> throw new IllegalArgumentException("unknown request: " + kind);
            }
        }
    }
}
