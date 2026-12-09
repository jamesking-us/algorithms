// Raft leader election: servers count time in terms. A follower that hears nothing from a leader
// for a randomized timeout becomes a candidate for the next term, votes for itself and asks the
// others for their votes. Each server votes at most once per term, so at most one candidate can win
// a majority; the winner sends heartbeats that keep the others from starting elections. If the vote
// splits, the candidates time out again, at different random moments, and the next term decides.
package topics.systems;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class RaftLeaderElection {
    private RaftLeaderElection() {}

    private static final int FOLLOWER = 0, CANDIDATE = 1, LEADER = 2, DOWN = 3;
    private static final int VOTED_FOR = 0, VOTES = 1, TIMEOUT = 2; // the columns of the servers table
    private static final int REQUEST = 0, VOTE = 1, HEARTBEAT = 2; // kinds of message

    private record Message(int kind, int sender, int receiver, int term, boolean granted, int arrives) {}

    /** A server goes down at tick down and comes back at tick up. */
    public record Crash(int server, int down, int up) {}

    public static final class Raft {
        private final TracedGraph g;
        private final Tracer t;
        private final Prng prng;
        private final int timeout; // an election timeout lasts timeout + a random 0 .. spread - 1 ticks
        private final int spread;
        private final int heartbeat; // ticks between a leader's heartbeats
        private final int delay; // a message takes 1 .. delay ticks
        private final int n;
        private int now = 0;
        private final int[] term;
        private final int[] role;
        private final int[] votedFor;
        private final int[] votes;
        private final int[] deadline; // when the election timer fires
        private final int[] nextHeartbeat;
        private List<Message> inFlight = new ArrayList<>(); // in the order they were sent
        private final TracedGrid servers;

        public Raft(TracedGraph g, Tracer t, Prng prng, int timeout, int spread, int heartbeat, int delay) {
            this.g = g;
            this.t = t;
            this.prng = prng;
            this.timeout = timeout;
            this.spread = spread;
            this.heartbeat = heartbeat;
            this.delay = delay;
            this.n = g.size();
            term = new int[n];
            role = new int[n];
            votedFor = new int[n];
            Arrays.fill(votedFor, -1);
            votes = new int[n];
            deadline = new int[n];
            nextHeartbeat = new int[n];
            List<String> labels = new ArrayList<>();
            for (int i = 0; i < n; i++) {
                labels.add(g.label(i));
            }
            servers = t.table("servers", labels, List.of("voted for", "votes", "timeout"));
            for (int i = 0; i < n; i++) {
                g.setValue(i, 0); // every server starts in term 0
                resetTimer(i);
            }
        }

        /** Wait a fresh random time before suspecting the leader is gone. */
        private void resetTimer(int i) {
            deadline[i] = now + timeout + prng.nextInt(spread);
            servers.set(i, TIMEOUT, deadline[i]);
        }

        private void send(int kind, int sender, int receiver, boolean granted) {
            int arrives = now + 1 + prng.nextInt(delay);
            inFlight.add(new Message(kind, sender, receiver, term[sender], granted, arrives));
        }

        /** Server i is in a new term and has not voted in it. */
        private void forgetVote(int i) {
            int v = votedFor[i];
            if (v == -1) {
                return;
            }
            if (v != i && votedFor[v] != i) {
                g.markEdge(i, v, "idle");
            }
            votedFor[i] = -1;
            servers.clear(i, VOTED_FOR);
        }

        /** A message carries a newer term: adopt it and become a follower. */
        private void adoptTerm(int i, int newTerm) {
            term[i] = newTerm;
            g.setValue(i, newTerm);
            forgetVote(i);
            if (role[i] != FOLLOWER) {
                if (role[i] == LEADER) {
                    resetTimer(i);
                }
                role[i] = FOLLOWER;
                g.markNode(i, "idle");
                servers.clear(i, VOTES);
            }
        }

        private void startElection(int i) {
            term[i]++;
            g.setValue(i, term[i]);
            forgetVote(i);
            role[i] = CANDIDATE;
            g.markNode(i, "frontier");
            votedFor[i] = i; // a candidate votes for itself
            servers.set(i, VOTED_FOR, i + 1);
            votes[i] = 1;
            servers.set(i, VOTES, 1);
            resetTimer(i);
            for (int j = 0; j < n; j++) {
                if (j != i) {
                    send(REQUEST, i, j, false);
                }
            }
        }

        private void becomeLeader(int i) {
            role[i] = LEADER;
            g.markNode(i, "done");
            servers.clear(i, TIMEOUT); // a leader does not wait for anyone
            t.note(g.label(i) + " has " + votes[i] + " of " + n + " votes: leader of term " + term[i]);
            nextHeartbeat[i] = now;
        }

        private void deliver(Message m) {
            int r = m.receiver();
            if (role[r] == DOWN) {
                return; // lost: nobody is listening
            }
            g.inspect(m.sender(), r);
            if (m.term() > term[r]) {
                adoptTerm(r, m.term());
            }
            if (m.kind() == REQUEST) {
                boolean granted = m.term() == term[r] && (votedFor[r] == -1 || votedFor[r] == m.sender());
                if (granted) {
                    votedFor[r] = m.sender();
                    servers.set(r, VOTED_FOR, m.sender() + 1);
                    g.markEdge(r, m.sender(), "tree");
                    resetTimer(r);
                }
                send(VOTE, r, m.sender(), granted);
            } else if (m.kind() == VOTE) {
                if (role[r] == CANDIDATE && m.term() == term[r] && m.granted()) {
                    votes[r]++;
                    servers.set(r, VOTES, votes[r]);
                    if (2 * votes[r] > n) {
                        becomeLeader(r);
                    }
                }
            } else if (m.term() == term[r]) { // a heartbeat from the leader of this term
                if (role[r] == CANDIDATE) {
                    role[r] = FOLLOWER; // someone else won
                    g.markNode(r, "idle");
                    servers.clear(r, VOTES);
                }
                resetTimer(r);
            }
        }

        /** Is there anything to see at this tick: a message arriving, a timer firing, a crash? */
        private boolean busy(List<Crash> crashes) {
            for (Message m : inFlight) {
                if (m.arrives() == now) {
                    return true;
                }
            }
            for (int i = 0; i < n; i++) {
                if ((role[i] == FOLLOWER || role[i] == CANDIDATE) && deadline[i] == now) {
                    return true;
                }
            }
            for (Crash crash : crashes) {
                if (crash.down() == now || crash.up() == now) {
                    return true;
                }
            }
            return false;
        }

        /**
         * One unit of time: crashes and restarts, then messages that arrive, then timers that fire,
         * then heartbeats that are due.
         */
        public void tick(List<Crash> crashes) {
            now++;
            if (busy(crashes)) {
                t.set("time", now);
            }
            for (Crash crash : crashes) {
                int server = crash.server();
                if (crash.down() == now) {
                    role[server] = DOWN;
                    g.markNode(server, "rejected");
                    servers.clear(server, VOTES);
                    servers.clear(server, TIMEOUT);
                    t.note(g.label(server) + " crashes");
                } else if (crash.up() == now) {
                    role[server] = FOLLOWER; // it remembers its term and its vote, nothing else
                    g.markNode(server, "idle");
                    resetTimer(server);
                    t.note(g.label(server) + " restarts as a follower in term " + term[server]);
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
            List<String> standing = new ArrayList<>();
            List<String> retrying = new ArrayList<>();
            for (int i = 0; i < n; i++) {
                if (role[i] == FOLLOWER && deadline[i] == now) {
                    standing.add(g.label(i));
                }
                if (role[i] == CANDIDATE && deadline[i] == now) {
                    retrying.add(g.label(i));
                }
            }
            if (standing.size() == 1) {
                t.note(standing.get(0) + " hears from no leader before its timeout and stands for election");
            } else if (!standing.isEmpty()) {
                t.note(String.join(", ", standing) + " hear from no leader before their timeouts and stand for election");
            }
            if (!retrying.isEmpty()) {
                t.note("Split vote: " + String.join(", ", retrying) + " won no majority in time and stand again in a new term");
            }
            for (int i = 0; i < n; i++) {
                if ((role[i] == FOLLOWER || role[i] == CANDIDATE) && deadline[i] == now) {
                    startElection(i);
                }
            }
            for (int i = 0; i < n; i++) {
                if (role[i] == LEADER && nextHeartbeat[i] == now) {
                    for (int j = 0; j < n; j++) {
                        if (j != i) {
                            send(HEARTBEAT, i, j, false);
                        }
                    }
                    nextHeartbeat[i] = now + heartbeat;
                }
            }
        }
    }

    /** Run the cluster for the given number of ticks and return it. */
    public static Raft elect(TracedGraph g, Tracer t, long seed, int timeout, int spread, int heartbeat, int delay, int ticks,
            List<Crash> crashes) {
        Raft raft = new Raft(g, t, new Prng(seed), timeout, spread, heartbeat, delay);
        for (int k = 0; k < ticks; k++) {
            raft.tick(crashes);
        }
        return raft;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Candidate");
        t.legend("done", "Leader");
        t.legend("rejected", "Down");
        t.legend("tree", "Vote");
        TracedGraph g = t.graph("cluster", input.get("graph"));
        List<Crash> crashes = new ArrayList<>();
        for (Json c : input.get("crashes").asList()) {
            crashes.add(new Crash(c.get(0).asInt(), c.get(1).asInt(), c.get(2).asInt()));
        }
        elect(g, t, input.get("seed").asLong(), input.get("timeout").asInt(), input.get("spread").asInt(),
                input.get("heartbeat").asInt(), input.get("delay").asInt(), input.get("ticks").asInt(), crashes);
    }
}
