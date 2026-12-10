// Paxos, single decree: proposers get a majority of acceptors to agree on one value, even when
// proposals compete and messages are slow. In phase 1 a proposer picks a proposal number and asks the
// acceptors to promise to ignore anything numbered lower; each promise reports the proposal the acceptor
// last accepted. With promises from a majority, in phase 2 the proposer asks them to accept its number
// with a value: the value of the highest-numbered proposal reported, or its own if none was. A value
// accepted by a majority is chosen, and every later proposal carries it.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class Paxos {
    private Paxos() {}

    private static final int IDLE = 0, PREPARING = 1, ACCEPTING = 2, BACKING_OFF = 3, LEARNED = 4; // what a proposer is doing
    private static final int PREPARE = 0, PROMISE = 1, ACCEPT = 2, ACCEPTED = 3, REJECT = 4; // kinds of message
    private static final int NUMBER = 0, PROMISES = 1, ACCEPTS = 2, VALUE = 3; // the columns of the proposers table
    private static final int PROMISED = 0, ACCEPTED_NUMBER = 1, ACCEPTED_VALUE = 2; // the columns of the acceptors table

    /**
     * A message about proposal number. value is the value to accept, or in a promise the value already
     * accepted; other is, in a promise, the number already accepted, in a rejection the number promised.
     */
    private record Message(int kind, int proposer, int acceptor, int number, int value, int other, int arrives) {
        String text() {
            return switch (kind) {
                case PREPARE -> "prepare " + number;
                case PROMISE -> "promise " + number + (other > 0 ? " [" + other + ": " + value + "]" : "");
                case ACCEPT -> "accept " + number + ": " + value;
                case ACCEPTED -> "accepted " + number;
                default -> "reject " + number + " < " + other;
            };
        }
    }

    public static final class Cluster {
        private final TracedGraph g;
        private final Tracer t;
        private final int proposers; // nodes 0 .. proposers - 1 propose; the rest accept
        private final int acceptors;
        private final int majority;
        private final int[] own; // the value each proposer would like chosen
        private final int[][] delays; // delays[p][a]: ticks a message takes between proposer p and acceptor a
        private final int[] retry; // ticks a rejected proposer waits before it tries a higher number
        private final int[] down; // acceptors that have crashed: messages to them are lost
        private int now = 0;
        private final int[] phase;
        private final int[] number;
        private final int[] highestSeen; // the highest number it has heard of
        private final int[] best; // the highest accepted number reported in promises this round
        private final int[] retryAt;
        private List<Message> inFlight = new ArrayList<>(); // in the order they were sent
        private int chosen = 0; // the chosen value once a proposer has learned it; values are positive
        private final TracedGrid ptable;
        private final TracedGrid atable;

        public Cluster(TracedGraph g, Tracer t, int[] values, int[][] delays, int[] retry, int[] down) {
            this.g = g;
            this.t = t;
            this.proposers = values.length;
            this.acceptors = g.size() - proposers;
            this.majority = acceptors / 2 + 1;
            this.own = values;
            this.delays = delays;
            this.retry = retry;
            this.down = down;
            phase = new int[proposers];
            number = new int[proposers];
            highestSeen = new int[proposers];
            best = new int[proposers];
            retryAt = new int[proposers];
            Arrays.fill(retryAt, -1);
            List<String> proposerLabels = new ArrayList<>();
            for (int p = 0; p < proposers; p++) {
                proposerLabels.add(g.label(p));
            }
            List<String> acceptorLabels = new ArrayList<>();
            for (int a = 0; a < acceptors; a++) {
                acceptorLabels.add(g.label(proposers + a));
            }
            ptable = t.table("proposers", proposerLabels, List.of("number", "promises", "accepts", "value"));
            // What each acceptor has promised and accepted; an empty cell reads as 0, nothing yet.
            atable = t.table("acceptors", acceptorLabels, List.of("promised", "accepted", "value"));
            for (int a : down) {
                g.markNode(proposers + a, "pivot");
            }
        }

        public int chosen() {
            return chosen;
        }

        private void send(int kind, int p, int a, int n, int value, int other) {
            Message m = new Message(kind, p, a, n, value, other, now + delays[p][a]);
            inFlight.add(m);
            g.labelEdge(p, proposers + a, m.text());
        }

        /** Label the link between p and a with the oldest message still on it, if any. */
        private void showLink(int p, int a) {
            for (Message m : inFlight) {
                if (m.proposer() == p && m.acceptor() == a) {
                    g.labelEdge(p, proposers + a, m.text());
                    return;
                }
            }
            g.labelEdge(p, proposers + a, null);
        }

        /** Phase 1: take a number higher than any seen, and ask every acceptor for a promise. */
        private void prepare(int p) {
            int n = p + 1;
            while (n <= highestSeen[p]) {
                n += proposers; // proposer p owns the numbers p + 1, p + 1 + proposers, ...
            }
            number[p] = n;
            highestSeen[p] = n;
            phase[p] = PREPARING;
            best[p] = 0;
            ptable.set(p, NUMBER, n);
            ptable.set(p, PROMISES, 0);
            ptable.clear(p, ACCEPTS);
            ptable.clear(p, VALUE);
            g.markNode(p, "frontier");
            t.note(g.label(p) + " starts proposal " + n + ": it asks the acceptors to promise to ignore any proposal"
                    + " numbered below " + n);
            for (int a = 0; a < acceptors; a++) {
                send(PREPARE, p, a, n, 0, 0);
            }
        }

        private void onPrepare(Message m) {
            int a = m.acceptor();
            int promised = atable.get(a, PROMISED);
            if (m.number() > promised) {
                atable.set(a, PROMISED, m.number());
                int accepted = atable.get(a, ACCEPTED_NUMBER);
                int value = atable.get(a, ACCEPTED_VALUE);
                if (accepted == 0) {
                    g.markNode(proposers + a, "visited");
                }
                send(PROMISE, m.proposer(), a, m.number(), value, accepted);
            } else {
                send(REJECT, m.proposer(), a, m.number(), 0, promised);
            }
        }

        private void onPromise(Message m) {
            int p = m.proposer();
            if (phase[p] != PREPARING || m.number() != number[p]) {
                return; // a late reply to a round it has left
            }
            int promises = ptable.get(p, PROMISES) + 1;
            ptable.set(p, PROMISES, promises);
            if (m.other() > best[p]) { // the acceptor had accepted something: remember the highest such
                best[p] = m.other();
                ptable.set(p, VALUE, m.value());
            }
            if (promises < majority) {
                return;
            }
            // Phase 2: propose the value of the highest-numbered proposal reported, or our own.
            String name = g.label(p);
            if (best[p] == 0) {
                ptable.set(p, VALUE, own[p]);
                t.note(name + " has promises from a majority, and none of them has accepted anything: it may propose"
                        + " its own value, " + own[p]);
            } else {
                int reported = ptable.value(p, VALUE);
                t.note(name + " has promises from a majority. The highest proposal they report as accepted is "
                        + best[p] + " with value " + reported + ", so " + name + " must propose " + reported
                        + ", not a value of its own");
            }
            int proposed = ptable.get(p, VALUE);
            phase[p] = ACCEPTING;
            ptable.set(p, ACCEPTS, 0);
            g.markNode(p, "active");
            for (int a = 0; a < acceptors; a++) {
                send(ACCEPT, p, a, number[p], proposed, 0);
            }
        }

        private void onAccept(Message m) {
            int a = m.acceptor();
            int promised = atable.get(a, PROMISED);
            if (m.number() >= promised) {
                atable.set(a, PROMISED, m.number());
                atable.set(a, ACCEPTED_NUMBER, m.number());
                atable.set(a, ACCEPTED_VALUE, m.value());
                g.markNode(proposers + a, "path");
                send(ACCEPTED, m.proposer(), a, m.number(), m.value(), 0);
            } else {
                send(REJECT, m.proposer(), a, m.number(), 0, promised);
            }
        }

        private void onAccepted(Message m) {
            int p = m.proposer();
            if (phase[p] != ACCEPTING || m.number() != number[p]) {
                return;
            }
            int accepts = ptable.get(p, ACCEPTS) + 1;
            ptable.set(p, ACCEPTS, accepts);
            if (accepts == majority) {
                phase[p] = LEARNED;
                g.markNode(p, "done");
                if (chosen == 0) {
                    chosen = m.value();
                    t.set("chosen", m.value());
                    t.note("A majority has accepted proposal " + m.number() + ": the value " + m.value()
                            + " is chosen, and every later proposal will carry it");
                } else {
                    t.note("A majority has accepted proposal " + m.number() + " too, with the same value " + m.value()
                            + ": " + g.label(p) + " learns it");
                }
            }
        }

        private void onReject(Message m) {
            int p = m.proposer();
            highestSeen[p] = Math.max(highestSeen[p], m.other());
            if ((phase[p] != PREPARING && phase[p] != ACCEPTING) || m.number() != number[p]) {
                return;
            }
            phase[p] = BACKING_OFF;
            retryAt[p] = now + retry[p];
            g.markNode(p, "rejected");
            t.note(g.label(proposers + m.acceptor()) + " has promised " + m.other() + ", so it rejects proposal "
                    + m.number() + ": " + g.label(p) + " gives up this round and tries again in " + retry[p] + " ticks");
        }

        private boolean isDown(int a) {
            for (int d : down) {
                if (d == a) {
                    return true;
                }
            }
            return false;
        }

        private void deliver(Message m) {
            showLink(m.proposer(), m.acceptor());
            boolean toAcceptor = m.kind() == PREPARE || m.kind() == ACCEPT;
            if (toAcceptor && isDown(m.acceptor())) {
                return; // lost: the acceptor has crashed
            }
            if (toAcceptor) {
                g.inspect(m.proposer(), proposers + m.acceptor());
            } else {
                g.inspect(proposers + m.acceptor(), m.proposer());
            }
            switch (m.kind()) {
                case PREPARE -> onPrepare(m);
                case PROMISE -> onPromise(m);
                case ACCEPT -> onAccept(m);
                case ACCEPTED -> onAccepted(m);
                default -> onReject(m);
            }
        }

        /** Is there anything to see at this tick: a proposer starting, a message arriving? */
        private boolean busy(int[] starts) {
            for (int p = 0; p < proposers; p++) {
                if (starts[p] == now || retryAt[p] == now) {
                    return true;
                }
            }
            for (Message m : inFlight) {
                if (m.arrives() == now) {
                    return true;
                }
            }
            return false;
        }

        /** One unit of time: proposers that start or retry, then messages that arrive. */
        public void tick(int[] starts) {
            now++;
            if (busy(starts)) {
                t.set("time", now);
            }
            for (int p = 0; p < proposers; p++) {
                if (starts[p] == now || (retryAt[p] == now && phase[p] == BACKING_OFF)) {
                    prepare(p);
                }
            }
            List<Message> arriving = new ArrayList<>();
            List<Message> later = new ArrayList<>();
            for (Message m : inFlight) {
                (m.arrives() == now ? arriving : later).add(m);
            }
            inFlight = later;
            for (Message m : arriving) {
                deliver(m);
            }
        }
    }

    /**
     * Run for the given number of ticks and return the state. Proposer p starts at tick starts[p] (never
     * if -1) and would like values[p] chosen.
     */
    public static Cluster paxos(TracedGraph g, Tracer t, int[] values, int[] starts, int[][] delays, int[] retry,
            int[] down, int ticks) {
        Cluster cluster = new Cluster(g, t, values, delays, retry, down);
        for (int k = 0; k < ticks; k++) {
            cluster.tick(starts);
        }
        return cluster;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Preparing");
        t.legend("active", "Accepting");
        t.legend("done", "Learned");
        t.legend("rejected", "Backing off");
        t.legend("visited", "Promised");
        t.legend("path", "Accepted");
        t.legend("pivot", "Down");
        TracedGraph g = t.graph("cluster", input.get("graph"));
        List<Json> rows = input.get("delays").asList();
        int[][] delays = new int[rows.size()][];
        for (int p = 0; p < rows.size(); p++) {
            delays[p] = rows.get(p).asIntArray();
        }
        paxos(g, t, input.get("values").asIntArray(), input.get("starts").asIntArray(), delays,
                input.get("retry").asIntArray(), input.get("down").asIntArray(), input.get("ticks").asInt());
    }
}
