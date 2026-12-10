// Bully leader election: every process has a distinct id, and the live process with the highest id
// should be coordinator. A process that finds the coordinator gone sends an election message to every
// process with a higher id. Any of them that is alive answers, which tells the sender to stand aside,
// and holds an election of its own. A process that hears no answer before its timeout has the highest
// live id: it becomes coordinator and announces it to everyone below.
package topics.systems;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class BullyElection {
    private BullyElection() {}

    private static final int IDLE = 0, ELECTING = 1, WAITING = 2, COORDINATOR = 3, DOWN = 4;
    private static final int ELECTION = 0, ANSWER = 1, ANNOUNCE = 2; // kinds of message
    private static final String[] KIND_NAMES = {"election", "answer", "coordinator"};

    private record Message(int kind, int sender, int receiver, int arrives) {}

    /** A process goes down at tick down and comes back at tick up, or never if up is -1. */
    public record Crash(int process, int down, int up) {}

    /** A process finds the coordinator gone at tick at. */
    public record Detection(int process, int at) {}

    public static final class Bully {
        private final TracedGraph g;
        private final Tracer t;
        private final Prng prng;
        private final int delay; // a message takes 1 .. delay ticks
        private final int timeout; // how long to wait for an answer: at least a round trip, 2 * delay
        private final int n; // process p has id p + 1
        private int now = 0;
        private final int[] state;
        private final int[] coordinator; // whom each process takes to be coordinator
        private final int[] deadline;
        private List<Message> inFlight = new ArrayList<>(); // in the order they were sent

        public Bully(TracedGraph g, Tracer t, Prng prng, int delay, int timeout) {
            this.g = g;
            this.t = t;
            this.prng = prng;
            this.delay = delay;
            this.timeout = timeout;
            this.n = g.size();
            state = new int[n];
            coordinator = new int[n];
            Arrays.fill(coordinator, n - 1);
            deadline = new int[n];
            Arrays.fill(deadline, -1);
            for (int p = 0; p < n; p++) {
                g.setValue(p, n); // everyone starts out following the highest id
            }
            state[n - 1] = COORDINATOR;
            g.markNode(n - 1, "done");
        }

        private void send(int kind, int sender, int receiver) {
            int arrives = now + 1 + prng.nextInt(delay);
            inFlight.add(new Message(kind, sender, receiver, arrives));
            g.labelEdge(sender, receiver, KIND_NAMES[kind]);
        }

        /** Label the link between u and v with the oldest message still on it, if any. */
        private void showLink(int u, int v) {
            for (Message m : inFlight) {
                if ((m.sender() == u && m.receiver() == v) || (m.sender() == v && m.receiver() == u)) {
                    g.labelEdge(u, v, KIND_NAMES[m.kind()]);
                    return;
                }
            }
            g.labelEdge(u, v, null);
        }

        /** Challenge every process with a higher id, and wait for an answer. */
        private void startElection(int p) {
            state[p] = ELECTING;
            g.markNode(p, "frontier");
            deadline[p] = now + timeout;
            for (int q = p + 1; q < n; q++) {
                send(ELECTION, p, q);
            }
        }

        private void becomeCoordinator(int p) {
            state[p] = COORDINATOR;
            deadline[p] = -1;
            coordinator[p] = p;
            g.markNode(p, "done");
            g.setValue(p, p + 1);
            for (int q = 0; q < p; q++) {
                send(ANNOUNCE, p, q);
            }
        }

        private void deliver(Message m) {
            showLink(m.sender(), m.receiver());
            int r = m.receiver();
            if (state[r] == DOWN) {
                return; // lost: nobody is listening
            }
            g.inspect(m.sender(), r);
            if (m.kind() == ELECTION) {
                send(ANSWER, r, m.sender()); // "I am alive and outrank you"
                if (state[r] == IDLE || state[r] == COORDINATOR) {
                    startElection(r);
                }
            } else if (m.kind() == ANSWER) {
                if (state[r] == ELECTING) {
                    state[r] = WAITING; // someone higher is alive: wait for its announcement
                    g.markNode(r, "visited");
                    deadline[r] = now + 2 * timeout; // the winner's own timeout and a round trip
                }
            } else {
                if (m.sender() < r) {
                    if (state[r] == IDLE || state[r] == COORDINATOR) {
                        t.note(g.label(m.sender()) + " claims to be coordinator, but " + g.label(r)
                                + " has a higher id and challenges it");
                        startElection(r);
                    }
                    return;
                }
                state[r] = IDLE;
                deadline[r] = -1;
                coordinator[r] = m.sender();
                g.markNode(r, "idle");
                g.setValue(r, m.sender() + 1);
            }
        }

        /** Is there anything to see at this tick: a message arriving, a timer firing, a crash? */
        private boolean busy(List<Crash> crashes, List<Detection> detections) {
            for (Message m : inFlight) {
                if (m.arrives() == now) {
                    return true;
                }
            }
            for (int p = 0; p < n; p++) {
                if (deadline[p] == now) {
                    return true;
                }
            }
            for (Crash crash : crashes) {
                if (crash.down() == now || crash.up() == now) {
                    return true;
                }
            }
            for (Detection detection : detections) {
                if (detection.at() == now) {
                    return true;
                }
            }
            return false;
        }

        /**
         * One unit of time: crashes and restarts, then processes that notice the coordinator is gone,
         * then messages that arrive, then timers that run out.
         */
        public void tick(List<Crash> crashes, List<Detection> detections) {
            now++;
            if (busy(crashes, detections)) {
                t.set("time", now);
            }
            for (Crash crash : crashes) {
                if (crash.down() == now) {
                    state[crash.process()] = DOWN;
                    deadline[crash.process()] = -1;
                    g.markNode(crash.process(), "rejected");
                    t.note(g.label(crash.process()) + " crashes");
                } else if (crash.up() == now) {
                    t.note(g.label(crash.process()) + " restarts and holds an election at once");
                    startElection(crash.process());
                }
            }
            for (Detection detection : detections) {
                if (detection.at() == now && state[detection.process()] == IDLE) {
                    t.note(g.label(detection.process()) + " gets no reply from coordinator "
                            + g.label(coordinator[detection.process()]) + " and starts an election");
                    startElection(detection.process());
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
            for (int p = 0; p < n; p++) {
                if (deadline[p] != now) {
                    continue;
                }
                if (state[p] == ELECTING) {
                    t.note("No answer reached " + g.label(p) + " within " + timeout
                            + " ticks: no live process outranks it, so it is coordinator");
                    becomeCoordinator(p);
                } else if (state[p] == WAITING) {
                    t.note(g.label(p) + " was answered but never told who won: the process above it must have failed,"
                            + " so it starts again");
                    startElection(p);
                }
            }
        }
    }

    /** Run the processes for the given number of ticks and return them. */
    public static Bully elect(TracedGraph g, Tracer t, long seed, int delay, int timeout, int ticks, List<Crash> crashes,
            List<Detection> detections) {
        Bully bully = new Bully(g, t, new Prng(seed), delay, timeout);
        for (int k = 0; k < ticks; k++) {
            bully.tick(crashes, detections);
        }
        return bully;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Electing");
        t.legend("visited", "Outranked");
        t.legend("done", "Coordinator");
        t.legend("rejected", "Down");
        TracedGraph g = t.graph("processes", input.get("graph"));
        List<Crash> crashes = new ArrayList<>();
        for (Json c : input.get("crashes").asList()) {
            crashes.add(new Crash(c.get(0).asInt(), c.get(1).asInt(), c.get(2).asInt()));
        }
        List<Detection> detections = new ArrayList<>();
        for (Json d : input.get("detections").asList()) {
            detections.add(new Detection(d.get(0).asInt(), d.get(1).asInt()));
        }
        elect(g, t, input.get("seed").asLong(), input.get("delay").asInt(), input.get("timeout").asInt(),
                input.get("ticks").asInt(), crashes, detections);
    }
}
