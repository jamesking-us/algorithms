// An XOR linked list: a doubly linked list in which each node keeps one link, the address of
// the node before it xor the address of the node after it.
package topics.linear;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A list of integers stored in a small memory of numbered cells.
 *
 * <p>The node at address a keeps its value in memory[value][a] and, in memory[link][a],
 * prev xor next: the addresses of its two neighbours combined into one number. Address 0
 * means no node, so the ends of the list keep the address of their only neighbour.
 */
public final class XorLinkedList {
    private static final int VALUE = 0; // the rows of the memory table
    private static final int LINK = 1;
    private static final int NULL = 0; // the address of no node

    private final Tracer t;
    private final int capacity;
    private final int width;
    private final TracedGrid memory;
    private final List<Integer> free; // the allocator hands out the first free address
    private final boolean[] used;
    private int head = NULL;
    private int tail = NULL;
    private int count = 0;

    public XorLinkedList(Tracer t, int capacity, List<Integer> addresses) {
        this.t = t;
        this.capacity = capacity;
        this.width = Math.max(4, 32 - Integer.numberOfLeadingZeros(capacity));
        List<String> labels = new ArrayList<>();
        for (int a = 1; a <= capacity; a++) {
            labels.add(String.valueOf(a));
        }
        this.memory = t.table("memory", List.of("value", "link"), labels);
        this.free = new ArrayList<>(addresses);
        this.used = new boolean[capacity + 1];
        t.legend("active", "Current node");
        t.legend("visited", "Passed");
    }

    /** x written in {@code width} binary digits. */
    static String binary(int x, int width) {
        StringBuilder digits = new StringBuilder();
        for (int k = width - 1; k >= 0; k--) {
            digits.append(((x >> k) & 1) == 1 ? '1' : '0');
        }
        return digits.toString();
    }

    private int allocate() {
        int address = free.remove(0);
        used[address] = true;
        return address;
    }

    private void release(int address) {
        memory.clear(VALUE, address - 1);
        memory.clear(LINK, address - 1);
        used[address] = false;
        free.add(0, address);
    }

    private void showEnds() {
        t.set("relink", null);
        t.set("head", head);
        t.set("tail", tail);
    }

    /** Replace neighbour {@code old} by {@code fresh} in the link at {@code address}: link xor old xor fresh. */
    private void relink(int address, int old, int fresh) {
        int link = memory.get(LINK, address - 1);
        int w = width;
        int changed = link ^ old ^ fresh;
        t.set("relink", binary(link, w) + " xor " + binary(old, w) + " xor " + binary(fresh, w) + " = " + binary(changed, w));
        memory.set(LINK, address - 1, changed);
    }

    /** Add a value before the head. Returns false if memory is full. */
    public boolean pushFront(int value) {
        if (free.isEmpty()) {
            t.note("No free address: memory is full");
            return false;
        }
        int address = allocate();
        memory.set(VALUE, address - 1, value);
        memory.set(LINK, address - 1, NULL ^ head); // no node before it, the old head after it
        if (head != NULL) {
            relink(head, NULL, address); // the old head's prev was 0 and is now the new node
        } else {
            tail = address;
        }
        head = address;
        count++;
        showEnds();
        return true;
    }

    /** Add a value after the tail. Returns false if memory is full. */
    public boolean pushBack(int value) {
        if (free.isEmpty()) {
            t.note("No free address: memory is full");
            return false;
        }
        int address = allocate();
        memory.set(VALUE, address - 1, value);
        memory.set(LINK, address - 1, tail ^ NULL); // the old tail before it, no node after it
        if (tail != NULL) {
            relink(tail, NULL, address); // the old tail's next was 0 and is now the new node
        } else {
            head = address;
        }
        tail = address;
        count++;
        showEnds();
        return true;
    }

    /** Remove the head and return its value, or null if the list is empty. */
    public Integer popFront() {
        if (head == NULL) {
            t.note("The list is empty");
            return null;
        }
        int address = head;
        int value = memory.get(VALUE, address - 1);
        int after = memory.get(LINK, address - 1) ^ NULL; // the head has no node before it
        if (after != NULL) {
            relink(after, address, NULL);
        } else {
            tail = NULL;
        }
        head = after;
        release(address);
        count--;
        showEnds();
        return value;
    }

    /** Remove the tail and return its value, or null if the list is empty. */
    public Integer popBack() {
        if (tail == NULL) {
            t.note("The list is empty");
            return null;
        }
        int address = tail;
        int value = memory.get(VALUE, address - 1);
        int before = memory.get(LINK, address - 1) ^ NULL; // the tail has no node after it
        if (before != NULL) {
            relink(before, address, NULL);
        } else {
            head = NULL;
        }
        tail = before;
        release(address);
        count--;
        showEnds();
        return value;
    }

    /**
     * The values met going from {@code cur} away from its neighbour {@code prev}, to the end of the list.
     *
     * <p>At each node the address ahead is prev xor link: knowing where we came from cancels
     * it out of the link and leaves where we go next.
     */
    public List<Integer> walk(int prev, int cur) {
        List<Integer> values = new ArrayList<>();
        List<Integer> passed = new ArrayList<>();
        StringBuilder shown = new StringBuilder();
        int steps = 0;
        while (cur != NULL && steps < count) {
            if (cur > capacity || !used[cur]) {
                t.note("Address " + cur + " holds no node: the two addresses were not neighbours");
                break;
            }
            t.set("prev", prev);
            t.set("cur", cur);
            memory.mark(VALUE, cur - 1, "active");
            values.add(memory.get(VALUE, cur - 1));
            shown.append(values.size() > 1 ? " " : "").append(values.get(values.size() - 1));
            t.set("values", shown.toString());
            int link = memory.get(LINK, cur - 1);
            int ahead = prev ^ link;
            int w = width;
            t.set("next", "prev xor link = " + binary(prev, w) + " xor " + binary(link, w) + " = " + binary(ahead, w)
                    + " = " + ahead);
            memory.mark(VALUE, cur - 1, "visited");
            passed.add(cur);
            prev = cur;
            cur = ahead;
            steps++;
        }
        for (int address : passed) {
            memory.mark(VALUE, address - 1, "idle");
        }
        for (String name : List.of("prev", "cur", "next")) {
            t.set(name, null);
        }
        return values;
    }

    /** Head to tail: start at the head, with 0 as the node before it. */
    public List<Integer> forward() {
        t.note("Forward: start at the head, whose previous address is 0");
        return walk(NULL, head);
    }

    /** Tail to head: the same walk, started from the other end. */
    public List<Integer> backward() {
        t.note("Backward: the same steps, starting at the tail with 0 as the node after it");
        return walk(NULL, tail);
    }

    /** Try to walk from one address alone. Its link mixes two unknown addresses. */
    public void start(int address) {
        if (address > capacity || !used[address]) {
            t.note("Address " + address + " holds no node");
            return;
        }
        memory.mark(VALUE, address - 1, "active");
        int link = memory.get(LINK, address - 1);
        int w = width;
        StringBuilder shown = new StringBuilder(binary(link, w));
        int pairs = 0;
        for (int a = 0; a < 1 << w; a++) {
            int b = a ^ link;
            if (a <= b && pairs < 4) {
                shown.append(" = ").append(binary(a, w)).append(" xor ").append(binary(b, w));
                pairs++;
            }
        }
        t.set("link", shown.toString());
        t.note("Only address " + address + ": its link " + link + " is prev xor next, one number for two unknowns, "
                + "so neither neighbour can be found");
        memory.mark(VALUE, address - 1, "idle");
        t.set("link", null);
    }

    public static void run(Json input, Tracer t) {
        List<Integer> addresses = new ArrayList<>();
        for (Json address : input.get("addresses").asList()) {
            addresses.add(address.asInt());
        }
        XorLinkedList items = new XorLinkedList(t, input.get("capacity").asInt(), addresses);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            switch (name) {
                case "push_front" -> items.pushFront(operation.get(1).asInt());
                case "push_back" -> items.pushBack(operation.get(1).asInt());
                case "pop_front" -> items.popFront();
                case "pop_back" -> items.popBack();
                case "forward" -> items.forward();
                case "backward" -> items.backward();
                case "start" -> items.start(operation.get(1).asInt());
                case "walk" -> items.walk(operation.get(1).asInt(), operation.get(2).asInt());
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
