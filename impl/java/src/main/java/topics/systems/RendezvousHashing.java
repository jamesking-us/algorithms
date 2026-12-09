// Rendezvous hashing (highest random weight): a key scores every server with a hash of the pair
// and belongs to the server with the highest score. When a server leaves, only its own keys move,
// each to its runner-up; when one joins, it takes only the keys on which it now scores highest.
package topics.systems;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class RendezvousHashing {
    private final Tracer t;
    private final List<String> servers; // every server that may ever be up: its number is its place here
    private final List<String> keys;
    private final TracedGrid scores;
    private final TracedBuckets holders;
    private final boolean[] up;
    private final boolean[] left; // has left at some time, so its column is struck out
    private final int[] owner;

    public RendezvousHashing(Tracer t, List<String> servers, List<String> keys) {
        this.t = t;
        this.servers = servers;
        this.keys = keys;
        this.scores = t.table("scores", keys, servers);
        this.holders = t.buckets("servers", servers.size(), servers);
        this.up = new boolean[servers.size()];
        this.left = new boolean[servers.size()];
        this.owner = new int[keys.size()];
        Arrays.fill(owner, -1);
    }

    /**
     * A 32-bit number computed from every letter of the text, then scrambled so that texts
     * differing in one letter get unrelated numbers.
     */
    static int hashOf(String text) {
        int h = 0;
        for (char letter : text.toCharArray()) {
            h = h * 37 + letter; // int arithmetic wraps at 32 bits, as unsigned arithmetic does
        }
        h ^= h >>> 16;
        h *= 0x85EBCA6B;
        h ^= h >>> 13;
        h *= 0xC2B2AE35;
        h ^= h >>> 16;
        return h;
    }

    /** The weight of a key on a server: a hash of the two names together, from 0 to 999. */
    static int score(String key, String server) {
        return Integer.remainderUnsigned(hashOf(key + "@" + server), 1000);
    }

    /** Score key k on every server that is up and give it to the highest. Ties go to the earlier server. */
    public int place(int k) {
        int best = -1;
        int bestScore = -1;
        for (int s = 0; s < servers.size(); s++) {
            if (up[s]) {
                int value = score(keys.get(k), servers.get(s));
                scores.set(k, s, value);
                if (value > bestScore) {
                    best = s;
                    bestScore = value;
                }
            }
        }
        assign(k, best);
        return best;
    }

    /** Move key k to server s: out of its old server's list, into the new one's. */
    private void assign(int k, int s) {
        int old = owner[k];
        if (old >= 0) {
            if (up[old]) {
                scores.mark(k, old, "idle"); // a server that has gone keeps its column struck out
            }
            for (int i = 0; i < holders.size(old); i++) {
                if (holders.peekKey(old, i) == k) {
                    holders.remove(old, i);
                    break;
                }
            }
        }
        owner[k] = s;
        scores.mark(k, s, "done");
        holders.put(s, k, keys.get(k));
    }

    /**
     * Take a server away. Each of its keys goes to the best of the servers still up, read from
     * the scores already known; no other key moves. Return how many keys moved.
     */
    public int leave(int s) {
        up[s] = false;
        left[s] = true;
        for (int k = 0; k < keys.size(); k++) {
            scores.mark(k, s, "rejected");
        }
        int moved = 0;
        for (int k = 0; k < keys.size(); k++) {
            if (owner[k] != s) {
                continue;
            }
            int best = -1;
            int bestScore = -1;
            for (int other = 0; other < servers.size(); other++) {
                if (up[other]) {
                    int value = scores.get(k, other);
                    if (value > bestScore) {
                        best = other;
                        bestScore = value;
                    }
                }
            }
            assign(k, best);
            moved++;
        }
        return moved;
    }

    /**
     * Bring a server up. It scores every key, and takes a key only where it beats the key's
     * present owner. Return how many keys moved.
     */
    public int join(int s) {
        up[s] = true;
        int moved = 0;
        for (int k = 0; k < keys.size(); k++) {
            if (left[s]) {
                scores.mark(k, s, "idle");
            }
            int value = score(keys.get(k), servers.get(s));
            scores.set(k, s, value);
            int current = scores.get(k, owner[k]);
            if (value > current || (value == current && s < owner[k])) {
                assign(k, s);
                moved++;
            }
        }
        left[s] = false;
        return moved;
    }

    /** Find a key's server as a client would: the highest score among the servers that are up. */
    public int lookup(int k) {
        int best = -1;
        int bestScore = -1;
        for (int s = 0; s < servers.size(); s++) {
            if (up[s]) {
                int value = scores.get(k, s);
                if (value > bestScore) {
                    best = s;
                    bestScore = value;
                }
            }
        }
        t.note(keys.get(k) + " scores " + bestScore + " on " + servers.get(best) + ", higher than on any other server that is up");
        return best;
    }

    public int countUp() {
        int count = 0;
        for (boolean on : up) {
            if (on) {
                count++;
            }
        }
        return count;
    }

    /** How many keys would change server under {@code hash mod servers} when the number of servers changes. */
    public int movedByModulo(int before, int after) {
        int moved = 0;
        for (String key : keys) {
            int h = hashOf(key);
            if (Integer.remainderUnsigned(h, before) != Integer.remainderUnsigned(h, after)) {
                moved++;
            }
        }
        return moved;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Highest score: owner");
        t.legend("rejected", "Server gone");
        List<String> servers = new ArrayList<>();
        for (Json name : input.get("servers").asList()) {
            servers.add(name.asString());
        }
        List<String> keys = new ArrayList<>();
        for (Json key : input.get("keys").asList()) {
            keys.add(key.asString());
        }
        RendezvousHashing hrw = new RendezvousHashing(t, servers, keys);
        for (Json name : input.get("up").asList()) {
            hrw.up[servers.indexOf(name.asString())] = true;
        }
        for (int k = 0; k < keys.size(); k++) {
            hrw.place(k);
        }
        for (Json operation : input.get("operations").asList()) {
            String op = operation.get(0).asString();
            String what = operation.get(1).asString();
            int before = hrw.countUp();
            if (op.equals("leave") && hrw.up[servers.indexOf(what)] && before > 1) {
                int moved = hrw.leave(servers.indexOf(what));
                int modulo = hrw.movedByModulo(before, before - 1);
                t.note(moved + " of " + keys.size() + " keys moved off " + what + ". Under hash mod servers, going from "
                        + before + " to " + (before - 1) + " would move " + modulo);
            } else if (op.equals("join") && !hrw.up[servers.indexOf(what)]) {
                int moved = hrw.join(servers.indexOf(what));
                int modulo = hrw.movedByModulo(before, before + 1);
                t.note(moved + " of " + keys.size() + " keys moved to " + what + ". Under hash mod servers, going from "
                        + before + " to " + (before + 1) + " would move " + modulo);
            } else if (op.equals("lookup")) {
                hrw.lookup(keys.indexOf(what));
            }
        }
    }
}
