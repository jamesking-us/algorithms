// Spinlocks and read-copy-update, with threads interleaved one shared-memory step at a time by a
// scripted schedule.
//
// - Test-and-set: a thread atomically sets a flag and looks at the old value; 0 means it got the lock.
//   Whoever happens to try first after a release wins, so a thread can starve.
// - Ticket lock: a thread takes the next number and waits until "now serving" reaches it: first come,
//   first served.
// - MCS lock: a thread appends its own node to a queue with one atomic swap of the tail and spins on a
//   flag in its own node; the holder hands the lock on by clearing its successor's flag.
// - Read-copy-update: readers take no lock at all. A writer copies the data, changes the copy, publishes
//   it with one pointer store, and frees the old version only after every reader that might still be
//   using it has finished (the grace period).
package topics.systems;

import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class SpinlocksAndRcu {
    private static final int DOING = 0, ACQUIRED = 1, SPINS = 2, EXTRA = 3; // columns of the threads table
    private static final int MAX_STEPS = 600; // the scheduler stops here whatever happens

    private static final class Thread {
        String phase = "start";
        int done; // acquisitions (or reads, or updates) finished
        int spins;
        int left; // steps left in the critical section, or in the read
        int ticket;
        TracedNode node; // its MCS queue node, or the version a reader holds
        TracedNode predecessor;
        String shown = "";
    }

    /** What every mechanism shares: the threads, their table, and the scheduler. */
    private abstract static class Machine {
        final Tracer t;
        final int rounds;
        final int critical;
        final List<String> names;
        final List<Thread> threads = new ArrayList<>();
        final TracedGrid table;
        TracedPlot chart;
        int now; // steps taken

        Machine(Json input, List<String> names, List<String> columns, Tracer t) {
            this.t = t;
            rounds = input.get("rounds").asInt();
            critical = input.get("critical").asInt();
            this.names = names;
            for (int i = 0; i < names.size(); i++) {
                threads.add(new Thread());
            }
            table = t.table("threads", names, columns);
            for (int i = 0; i < names.size(); i++) {
                table.set(i, ACQUIRED, 0);
                table.set(i, SPINS, 0);
            }
        }

        /** Say what thread i is doing, if that has changed. */
        void show(int i, String text, String state) {
            Thread thread = threads.get(i);
            if (!thread.shown.equals(text)) {
                thread.shown = text;
                table.setText(i, DOING, text);
                table.mark(i, DOING, state);
            }
        }

        void spin(int i) {
            Thread thread = threads.get(i);
            thread.spins++;
            table.set(i, SPINS, thread.spins);
        }

        /** Thread i is in its critical section. */
        void enter(int i) {
            Thread thread = threads.get(i);
            thread.phase = "critical";
            thread.left = critical;
            show(i, "holding", "path");
        }

        void finishRound(int i) {
            Thread thread = threads.get(i);
            thread.done++;
            table.set(i, ACQUIRED, thread.done);
            if (chart != null) {
                chart.add(names.get(i), now, thread.done);
            }
            if (thread.done == rounds) {
                thread.phase = "finished";
                show(i, "done", "done");
            } else {
                thread.phase = "start";
                show(i, "outside", "idle");
            }
        }

        boolean finished() {
            return threads.stream().allMatch(thread -> thread.phase.equals("finished"));
        }

        abstract void step(int i);

        /** Run the scripted steps, then let the threads take turns until all are finished. */
        void simulate(String schedule) {
            int turn = 0;
            while (now < MAX_STEPS && !finished()) {
                int i;
                if (now < schedule.length()) {
                    i = schedule.charAt(now) - '0';
                } else {
                    i = turn % threads.size();
                    turn++;
                }
                now++;
                if (i < threads.size() && !threads.get(i).phase.equals("finished")) {
                    step(i);
                }
            }
        }

        /** The last point of each thread's line in the chart, and the closing note. */
        void conclude() {
            if (chart != null) {
                for (int i = 0; i < names.size(); i++) {
                    chart.add(names.get(i), now, threads.get(i).done);
                }
            }
            List<String> spins = new ArrayList<>();
            for (int i = 0; i < threads.size(); i++) {
                spins.add(names.get(i) + " " + threads.get(i).spins);
            }
            t.note("Finished after " + now + " steps. Steps spent spinning: " + String.join(", ", spins));
        }
    }

    private static List<String> threadNames(int count) {
        List<String> names = new ArrayList<>();
        for (int i = 0; i < count; i++) {
            names.add("T" + i);
        }
        return names;
    }

    /** A spinlock of one of three kinds, each thread taking it `rounds` times. */
    private static final class Lock extends Machine {
        private final String kind;
        private TracedNodes queue;
        private int flag; // test-and-set: 1 while the lock is held
        private int nextTicket;
        private int serving;
        private TracedNode tail; // MCS: the last node in the queue

        Lock(Json input, Tracer t) {
            super(input, threadNames(input.get("threads").asInt()),
                    input.get("mechanism").asString().equals("ticket")
                            ? List.of("doing", "acquired", "spins", "ticket")
                            : List.of("doing", "acquired", "spins"), t);
            kind = input.get("mechanism").asString();
            chart = t.plot("times acquired", names, "step", "acquisitions",
                    new PlotOptions().steps(names.toArray(new String[0])));
            for (String name : names) {
                chart.add(name, 0, 0);
            }
            if (kind.equals("tas")) {
                t.set("lock", 0);
            } else if (kind.equals("ticket")) {
                t.set("next ticket", 0);
                t.set("now serving", 0);
            } else {
                queue = t.nodes("queue", "list");
            }
        }

        @Override
        void step(int i) {
            Thread thread = threads.get(i);
            if (thread.phase.equals("critical")) {
                thread.left--;
                if (thread.left == 0) {
                    thread.phase = "release";
                }
            } else if (thread.phase.equals("release") || thread.phase.equals("handing over")) {
                release(i);
            } else if (kind.equals("tas")) {
                testAndSet(i);
            } else if (kind.equals("ticket")) {
                takeTicket(i);
            } else {
                mcs(i);
            }
        }

        /** One atomic test-and-set: write 1 into the flag and look at what was there. */
        private void testAndSet(int i) {
            int old = flag;
            flag = 1;
            if (old == 0) {
                t.set("lock", 1);
                enter(i);
            } else {
                spin(i);
                show(i, "waiting", "frontier");
            }
        }

        private void takeTicket(int i) {
            Thread thread = threads.get(i);
            if (thread.phase.equals("start")) { // one atomic fetch-and-add
                thread.ticket = nextTicket;
                nextTicket++;
                t.set("next ticket", nextTicket);
                table.set(i, EXTRA, thread.ticket);
                thread.phase = "waiting";
                show(i, "waiting", "frontier");
            } else if (serving == thread.ticket) {
                enter(i);
            } else {
                spin(i);
            }
        }

        private void mcs(int i) {
            Thread thread = threads.get(i);
            if (thread.phase.equals("start")) { // one atomic swap: the tail becomes this thread's node
                thread.node = queue.create(1, names.get(i));
                thread.predecessor = tail;
                tail = thread.node;
                queue.pointer("tail", tail);
                if (thread.predecessor == null) {
                    thread.node.setValue(0);
                    thread.node.mark("path");
                    enter(i);
                } else {
                    thread.phase = "linking";
                    show(i, "linking", "frontier");
                }
            } else if (thread.phase.equals("linking")) {
                thread.predecessor.setNext(thread.node);
                thread.phase = "waiting";
                show(i, "waiting", "frontier");
            } else if (thread.node.value() == 0) { // a read of its own node only
                thread.node.mark("path");
                enter(i);
            } else {
                spin(i);
            }
        }

        private void release(int i) {
            Thread thread = threads.get(i);
            if (kind.equals("tas")) {
                flag = 0;
                t.set("lock", 0);
            } else if (kind.equals("ticket")) {
                serving++;
                t.set("now serving", serving);
            } else {
                TracedNode node = thread.node;
                if (node.next() == null) {
                    if (tail == node) { // compare-and-swap the tail from this node to nil: nobody is waiting
                        tail = null;
                        queue.drop("tail");
                        queue.free(node);
                    } else if (thread.phase.equals("release")) { // someone has swapped the tail but not linked yet
                        thread.phase = "handing over";
                        show(i, "handoff", "frontier");
                        t.note(names.get(i) + " finds no successor linked, but the tail is no longer its node: a thread "
                                + "is between its swap and its link. " + names.get(i) + " must wait for it");
                        return;
                    } else {
                        spin(i);
                        return;
                    }
                } else {
                    node.next().setValue(0); // hand the lock straight to the next thread in the queue
                    queue.free(node);
                }
                thread.node = null;
            }
            finishRound(i);
        }
    }

    private static List<String> rcuNames(int count) {
        List<String> names = new ArrayList<>();
        names.add("writer");
        for (int k = 1; k < count; k++) {
            names.add("reader " + k);
        }
        return names;
    }

    /** One writer (thread 0) and some readers sharing a pointer to the current version of the data. */
    private static final class Rcu extends Machine {
        private final boolean grace;
        private final TracedNodes versions;
        private int made = 1;
        private TracedNode current;
        private TracedNode old;
        private TracedNode copy;
        private final List<Integer> freed = new ArrayList<>(); // the versions freed, by node number
        private List<Integer> waitingFor = new ArrayList<>(); // readers that may still hold the old version
        private final boolean[] reading;
        private boolean explained; // the grace period has been explained once

        Rcu(Json input, Tracer t) {
            super(input, rcuNames(input.get("threads").asInt()), List.of("doing", "finished", "spins", "sees"), t);
            grace = input.get("grace").asBoolean();
            versions = t.nodes("versions", "list");
            current = versions.create(1, "v1");
            versions.pointer("current", current);
            reading = new boolean[names.size()];
        }

        private static String label(TracedNode node) {
            return "v" + (node.id() + 1);
        }

        @Override
        void step(int i) {
            if (i == 0) {
                write(i);
            } else {
                read(i);
            }
        }

        private void read(int i) {
            Thread thread = threads.get(i);
            if (thread.phase.equals("start")) { // enter a read-side section and load the pointer: no lock, no write
                reading[i] = true;
                thread.node = current;
                versions.pointer(names.get(i), thread.node);
                table.setText(i, EXTRA, label(thread.node));
                thread.phase = "reading";
                thread.left = critical;
                show(i, "reading", "path");
            } else if (thread.phase.equals("reading")) {
                if (freed.contains(thread.node.id())) {
                    if (!thread.shown.equals("unsafe")) {
                        t.note("The writer has freed " + label(thread.node) + ", which " + names.get(i)
                                + " still holds: it reads memory that may already hold something else");
                    }
                    show(i, "unsafe", "rejected");
                } else {
                    thread.node.value(); // a read of the version it holds
                }
                thread.left--;
                if (thread.left == 0) {
                    thread.phase = "leaving";
                }
            } else { // leave the read-side section
                reading[i] = false;
                if (waitingFor.remove(Integer.valueOf(i))) {
                    t.set("grace period", waited());
                }
                versions.drop(names.get(i));
                table.clear(i, EXTRA);
                finishRound(i);
            }
        }

        private String waiting(List<Integer> readers) {
            return readers.stream().map(names::get).collect(Collectors.joining(", "));
        }

        private String waited() {
            return waitingFor.isEmpty() ? "over" : "waiting for " + waiting(waitingFor);
        }

        private void write(int i) {
            Thread thread = threads.get(i);
            if (thread.phase.equals("start")) { // copy the current version into new memory
                made++;
                int value = current.value();
                copy = versions.create(value, "v" + made);
                show(i, "copying", "frontier");
                thread.phase = "update";
            } else if (thread.phase.equals("update")) { // change the private copy: no reader can see it yet
                copy.setValue(copy.peek() + 1);
                show(i, "editing", "frontier");
                thread.phase = "publish";
            } else if (thread.phase.equals("publish")) { // one pointer store makes the copy current
                old = current;
                current = copy;
                versions.pointer("current", current);
                waitingFor = new ArrayList<>();
                for (int k = 1; k < threads.size(); k++) {
                    if (reading[k]) {
                        waitingFor.add(k);
                    }
                }
                if (grace) {
                    if (!waitingFor.isEmpty() && !explained) {
                        t.note(label(current) + " is published: readers from now on see it. Readers already inside "
                                + "may hold " + label(old) + ", so it must stay until each of them has left");
                    }
                    t.set("grace period", waited());
                    thread.phase = "waiting";
                    show(i, "waiting", "frontier");
                } else {
                    thread.phase = "free";
                    show(i, "freeing", "rejected");
                }
            } else if (thread.phase.equals("waiting")) {
                if (!waitingFor.isEmpty()) {
                    spin(i);
                } else {
                    if (!explained) {
                        explained = true;
                        t.note("Every reader that could have seen " + label(old) + " has left: the grace period is "
                                + "over and nobody can reach " + label(old) + " any more");
                    }
                    thread.phase = "free";
                    show(i, "freeing", "frontier");
                }
            } else { // free the old version
                if (!waitingFor.isEmpty()) {
                    t.note("The writer frees " + label(old) + " while " + waiting(waitingFor)
                            + " may still be reading it");
                }
                freed.add(old.id());
                versions.free(old);
                old = null;
                t.set("grace period", null);
                finishRound(i);
            }
        }
    }

    public static void run(Json input, Tracer t) {
        Machine machine;
        if (input.get("mechanism").asString().equals("rcu")) {
            t.legend("path", "Reading");
            t.legend("frontier", "Writing");
            t.legend("rejected", "Unsafe");
            t.legend("done", "Finished");
            machine = new Rcu(input, t);
        } else {
            t.legend("path", "Holds the lock");
            t.legend("frontier", "Waiting");
            t.legend("done", "Finished");
            machine = new Lock(input, t);
        }
        machine.simulate(input.get("schedule").asString());
        machine.conclude();
    }
}
