// Lock-free queue (Michael and Scott): a linked list with a dummy node at the front, changed only
// by compare-and-swap. A thread reads the shared pointers into locals, decides what the next state
// should be, and installs it with one compare-and-swap that succeeds only if the pointer still has
// the value the thread read; otherwise it reads again. An enqueue takes two steps (link the node,
// then move the tail), so any thread that finds the tail lagging moves it forward itself.
//
// The same file runs a lock-free stack with a free list, to show the ABA problem: a compare-and-swap
// cannot tell "unchanged" from "changed and changed back", unless a version counter is compared too.
//
// The threads are interleaved one shared-memory step at a time by a scripted schedule.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedList;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LockFreeQueue {
    private static final int OP = 0; // the first column of the threads table: what the thread is doing
    private static final int HEAD = 1, TAIL = 2, NEXT = 3, CAS_NEXT = 4, CAS_TAIL = 5, CAS_HEAD = 6; // the queue's steps
    private static final List<String> QUEUE_COLUMNS = List.of("op", "head", "tail", "next", "CAS next", "CAS tail", "CAS head");
    private static final int TOP = 1, AFTER = 2, CAS_TOP = 3, VERSION = 4; // the stack's steps, and their columns
    private static final List<String> STACK_COLUMNS = List.of("op", "top", "next", "CAS top", "version");
    private static final int MAX_STEPS = 400; // the scheduler stops here whatever happens

    private LockFreeQueue() {}

    /** One operation of a thread: its kind, and the value for an enqueue or a push. */
    private record Op(String kind, int value) {}

    /** One thread: its list of operations, where it is in the current one, and its local variables. */
    private static final class Thread {
        final List<Op> ops = new ArrayList<>();
        int at; // the operation it is on
        int pc = -1; // the column of its next step; -1 between operations
        TracedNode node; // the node it is adding
        TracedNode first; // its snapshot of head (queue) or top (stack)
        TracedNode tail;
        TracedNode next;
        int version;
        boolean linked; // an enqueue has linked its node and only has the tail left to move
        boolean stale; // a compare-and-swap failed: the snapshot is to be thrown away and read again
        int failedAt = -1; // the column of that compare-and-swap
        List<Integer> shown = new ArrayList<>(); // the columns of its row that hold a snapshot or a result

        Thread(Json list) {
            for (Json op : list.asList()) {
                ops.add(new Op(op.get(0).asString(), op.size() > 1 ? op.get(1).asInt() : 0));
            }
        }

        boolean finished() {
            return at == ops.size();
        }
    }

    /** What the queue and the stack share: the threads, their table, and the scheduler. */
    private abstract static class Machine {
        final Tracer t;
        final List<Thread> threads = new ArrayList<>();
        final TracedGrid table;
        final List<String> label = new ArrayList<>(); // by node number
        final List<Integer> results = new ArrayList<>();
        private int failed; // compare-and-swaps that failed
        private int running = -1;

        Machine(List<String> columns, Json threadList, Tracer t) {
            this.t = t;
            List<String> names = new ArrayList<>();
            for (Json ops : threadList.asList()) {
                names.add("T" + threads.size());
                threads.add(new Thread(ops));
            }
            this.table = t.table("threads", names, columns);
        }

        String name(TracedNode node) {
            return node == null ? "nil" : label.get(node.id());
        }

        /** Write a snapshot or a result into thread i's row. */
        void show(int i, int column, String text) {
            table.setText(i, column, text);
            threads.get(i).shown.add(column);
        }

        /** Move thread i to its next step. A failed compare-and-swap stays marked until the row is wiped. */
        void go(int i, int column) {
            Thread thread = threads.get(i);
            if (thread.pc >= 0) {
                table.mark(i, thread.pc, thread.pc == thread.failedAt ? "target" : "idle");
            }
            thread.pc = column;
            if (column >= 0) {
                table.mark(i, column, "active");
            }
        }

        /** Forget thread i's snapshot: it is about to read everything again. */
        void wipe(int i) {
            Thread thread = threads.get(i);
            for (int column : thread.shown) {
                table.clear(i, column);
            }
            if (thread.failedAt >= 0) {
                table.mark(i, thread.failedAt, thread.failedAt == thread.pc ? "active" : "idle");
            }
            thread.shown = new ArrayList<>();
            thread.failedAt = -1;
            thread.stale = false;
        }

        void fail(int i, int column, String why) {
            show(i, column, "fail");
            threads.get(i).failedAt = column;
            failed++;
            t.set("failed compare-and-swaps", failed);
            t.note("T" + i + ": " + why);
        }

        /** Send thread i back to its first step. Its row keeps the failed attempt until it runs again. */
        void retry(int i, int column) {
            threads.get(i).stale = true;
            go(i, column);
        }

        void finish(int i) {
            Thread thread = threads.get(i);
            thread.at++;
            go(i, -1);
            if (thread.finished()) {
                table.mark(i, OP, "done");
            }
        }

        abstract void begin(int i);

        abstract void step(int i);

        private boolean allFinished() {
            for (Thread thread : threads) {
                if (!thread.finished()) {
                    return false;
                }
            }
            return true;
        }

        /** Run the scripted steps, then let the threads take turns until every operation is done. */
        void simulate(String schedule) {
            int steps = 0;
            int turn = 0;
            while (steps < MAX_STEPS && !allFinished()) {
                int i;
                if (steps < schedule.length()) {
                    i = schedule.charAt(steps) - '0';
                } else {
                    i = turn % threads.size();
                    turn++;
                }
                steps++;
                if (i >= threads.size() || threads.get(i).finished()) {
                    continue;
                }
                if (i != running) {
                    running = i;
                    t.set("running", "T" + i);
                }
                if (threads.get(i).pc < 0) {
                    wipe(i);
                    begin(i);
                } else if (threads.get(i).stale) {
                    wipe(i);
                }
                step(i);
            }
        }
    }

    private static final class MichaelScottQueue extends Machine {
        private final TracedNodes nodes;
        private final TracedList taken;
        private TracedNode head;
        private TracedNode tail;

        MichaelScottQueue(int[] initial, Json threadList, Tracer t) {
            super(QUEUE_COLUMNS, threadList, t);
            this.nodes = t.nodes("queue", "list");
            this.taken = t.list("dequeued");
            this.head = create(0, "D"); // the dummy node: the first value is in the node after head
            head.mark("visited");
            this.tail = head;
            for (int value : initial) {
                TracedNode node = create(value, String.valueOf(value));
                tail.setNext(node);
                tail = node;
            }
            nodes.pointer("head", head);
            nodes.pointer("tail", tail);
        }

        private TracedNode create(int value, String text) {
            TracedNode node = nodes.create(value, text);
            label.add(text);
            return node;
        }

        @Override
        void begin(int i) {
            Thread thread = threads.get(i);
            Op op = thread.ops.get(thread.at);
            table.setText(i, OP, op.kind());
            thread.linked = false;
            if (op.kind().equals("enq")) {
                thread.node = create(op.value(), String.valueOf(op.value())); // private until it is linked
                go(i, TAIL);
            } else {
                go(i, HEAD);
            }
        }

        /** Thread i takes its next step: one read or one compare-and-swap of shared memory. */
        @Override
        void step(int i) {
            Thread thread = threads.get(i);
            boolean enqueue = thread.ops.get(thread.at).kind().equals("enq");
            if (thread.pc == HEAD) {
                thread.first = head;
                show(i, HEAD, name(thread.first));
                go(i, TAIL);
            } else if (thread.pc == TAIL) {
                thread.tail = tail;
                show(i, TAIL, name(thread.tail));
                go(i, NEXT);
            } else if (thread.pc == NEXT) {
                thread.next = enqueue ? thread.tail.next() : thread.first.next();
                show(i, NEXT, name(thread.next));
                if (enqueue) {
                    if (thread.next == null) {
                        go(i, CAS_NEXT);
                    } else {
                        t.note("T" + i + ": a node already follows the tail it read, so the tail is lagging. Help it forward first");
                        go(i, CAS_TAIL);
                    }
                } else if (thread.first != thread.tail) {
                    go(i, CAS_HEAD);
                } else if (thread.next == null) {
                    t.note("T" + i + ": head and tail are the same node and nothing follows it: the queue is empty");
                    finish(i);
                } else {
                    t.note("T" + i + ": head and tail are the same node, yet a node follows it: the tail is lagging. "
                            + "Help it forward first");
                    go(i, CAS_TAIL);
                }
            } else if (thread.pc == CAS_NEXT) {
                // Link the new node after the tail this thread read, if nothing follows it yet.
                if (thread.tail.next() == null) {
                    thread.tail.setNext(thread.node);
                    show(i, CAS_NEXT, "ok");
                    thread.linked = true;
                    go(i, CAS_TAIL);
                } else {
                    fail(i, CAS_NEXT, name(thread.tail)
                            + ".next is no longer nil: another thread linked its node first. Read again");
                    retry(i, TAIL);
                }
            } else if (thread.pc == CAS_TAIL) {
                // Move the shared tail on, if it is still the node this thread read.
                TracedNode target = thread.linked ? thread.node : thread.next;
                if (tail == thread.tail) {
                    tail = target;
                    nodes.pointer("tail", target);
                    show(i, CAS_TAIL, "ok");
                } else if (thread.linked) {
                    fail(i, CAS_TAIL, "the tail has moved already: another thread helped. Nothing is left to do");
                } else {
                    fail(i, CAS_TAIL, "the tail has moved already. Read again");
                }
                if (thread.linked) {
                    finish(i);
                } else {
                    retry(i, enqueue ? TAIL : HEAD);
                }
            } else {
                // CAS_HEAD: move the shared head on, if it is still the node this thread read.
                if (head == thread.first) {
                    TracedNode old = head;
                    head = thread.next;
                    nodes.pointer("head", head);
                    int value = head.value();
                    head.mark("visited"); // the node whose value was taken is the new dummy
                    nodes.free(old);
                    taken.append(value);
                    results.add(value);
                    show(i, CAS_HEAD, "ok");
                    finish(i);
                } else {
                    fail(i, CAS_HEAD, "the head has moved: another thread took that value. Read again");
                    retry(i, HEAD);
                }
            }
        }

        /** The values in the queue, front first, untraced. */
        List<Integer> contents() {
            List<Integer> values = new ArrayList<>();
            for (TracedNode node = head.next(); node != null; node = node.next()) {
                values.add(node.peek());
            }
            return values;
        }
    }

    /** A lock-free stack whose popped nodes go to a free list and are handed out again, oldest first. */
    private static final class TreiberStack extends Machine {
        private final boolean versioned;
        private final TracedNodes nodes;
        private final TracedList taken;
        private final List<Integer> value = new ArrayList<>(); // by node number
        private final List<TracedNode> free = new ArrayList<>();
        private TracedNode top;
        private int changes; // successful compare-and-swaps of top: the version counter, when one is used

        TreiberStack(int[] initial, Json threadList, boolean versioned, Tracer t) {
            super(versioned ? STACK_COLUMNS : STACK_COLUMNS.subList(0, 4), threadList, t);
            this.versioned = versioned;
            this.nodes = t.nodes("stack", "list");
            this.taken = t.list("popped");
            TracedNode below = null;
            for (int v : initial) { // the top of the stack comes first
                TracedNode node = allocate(v);
                if (below == null) {
                    top = node;
                } else {
                    below.setNext(node);
                }
                below = node;
            }
            nodes.pointer("top", top);
            if (versioned) {
                t.set("version", 0);
            }
        }

        /** A node for the value: the one freed longest ago, or a new one if none is free. */
        private TracedNode allocate(int v) {
            TracedNode node;
            if (!free.isEmpty()) {
                node = free.remove(0);
                node.mark("idle");
                value.set(node.id(), v);
            } else {
                String text = String.valueOf((char) ('A' + label.size()));
                node = nodes.create(v, text);
                label.add(text);
                value.add(v);
            }
            node.note(String.valueOf(v));
            return node;
        }

        @Override
        void begin(int i) {
            Thread thread = threads.get(i);
            table.setText(i, OP, thread.ops.get(thread.at).kind());
            thread.node = null;
            go(i, TOP);
        }

        /** Thread i takes its next step: one read or one compare-and-swap of shared memory. */
        @Override
        void step(int i) {
            Thread thread = threads.get(i);
            Op op = thread.ops.get(thread.at);
            boolean push = op.kind().equals("push");
            if (thread.pc == TOP) {
                if (push && thread.node == null) {
                    thread.node = allocate(op.value());
                }
                thread.first = top;
                thread.version = changes;
                show(i, TOP, name(thread.first));
                if (versioned) {
                    show(i, VERSION, String.valueOf(thread.version));
                }
                if (push) {
                    thread.node.setNext(thread.first); // its own node, not yet shared
                    go(i, CAS_TOP);
                } else if (thread.first == null) {
                    t.note("T" + i + ": top is nil: the stack is empty");
                    finish(i);
                } else {
                    go(i, AFTER);
                }
            } else if (thread.pc == AFTER) {
                thread.next = thread.first.next();
                show(i, AFTER, name(thread.next));
                go(i, CAS_TOP);
            } else {
                // CAS_TOP: change the shared top, if it is still the node (and the version) this thread read.
                boolean sameNode = top == thread.first;
                if (sameNode && (thread.version == changes || !versioned)) {
                    if (thread.version != changes) {
                        t.note("T" + i + ": top is " + name(top) + ", as it was when T" + i
                                + " read it, so the compare-and-swap succeeds. But top changed " + (changes - thread.version)
                                + " times in between: this is not the " + name(top) + " that T" + i + " saw");
                    }
                    if (push) {
                        top = thread.node;
                    } else {
                        top = thread.next;
                        taken.append(value.get(thread.first.id()));
                        results.add(value.get(thread.first.id()));
                        free.add(thread.first);
                        thread.first.mark("frontier");
                    }
                    changes++;
                    nodes.pointer("top", top);
                    if (versioned) {
                        t.set("version", changes);
                    }
                    show(i, CAS_TOP, "ok");
                    finish(i);
                } else {
                    if (sameNode) {
                        fail(i, CAS_TOP, "top is " + name(top) + " again, but the version is " + changes + ", not "
                                + thread.version + ": the stack changed in between. Read again");
                    } else {
                        fail(i, CAS_TOP, "top has changed. Read again");
                    }
                    retry(i, TOP);
                }
            }
        }

        /** The values on the stack, top first, untraced. Follows at most as many links as there are nodes. */
        List<Integer> contents() {
            List<Integer> values = new ArrayList<>();
            TracedNode node = top;
            while (node != null && values.size() < label.size()) {
                values.add(value.get(node.id()));
                node = node.next();
            }
            return values;
        }

        /** Is free memory linked into the stack? */
        boolean corrupt() {
            TracedNode node = top;
            for (int k = 0; k < label.size() + 1; k++) {
                if (node == null) {
                    return false;
                }
                if (free.contains(node)) {
                    return true;
                }
                node = node.next();
            }
            return true; // more links than nodes: the stack goes round in a circle
        }
    }

    private static String joined(List<Integer> values) {
        List<String> words = new ArrayList<>();
        for (int v : values) {
            words.add(String.valueOf(v));
        }
        return String.join(" ", words);
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Next step");
        t.legend("target", "Failed compare-and-swap");
        t.legend("done", "Thread finished");
        int[] initial = input.get("initial").asIntArray();
        if (input.get("structure").asString().equals("queue")) {
            t.legend("visited", "Dummy node");
            MichaelScottQueue queue = new MichaelScottQueue(initial, input.get("threads"), t);
            queue.simulate(input.get("schedule").asString());
            t.set("left in the queue", joined(queue.contents()));
        } else {
            t.legend("frontier", "Free memory");
            TreiberStack stack = new TreiberStack(initial, input.get("threads"), input.get("versioned").asBoolean(), t);
            stack.simulate(input.get("schedule").asString());
            t.set("left on the stack", joined(stack.contents()));
            if (stack.corrupt()) {
                t.note("The stack is corrupt: top leads to free memory, which the allocator may hand out again at any time");
            }
        }
    }
}
