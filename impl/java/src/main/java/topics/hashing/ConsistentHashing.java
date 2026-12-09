// Consistent hashing: servers and keys are hashed onto the same ring, and a key belongs to
// the first server at or after it. When a server joins or leaves, only the keys next to it move.
package topics.hashing;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Servers on a ring, each at {@code replicas} points, and the keys each one holds.
 *
 * <p>{@code points} holds the ring positions of the server points in increasing order, and
 * {@code owner.get(i)} is the number of the server whose point is at {@code points[i]}.
 */
public final class ConsistentHashing {
    /** Positions on the ring, numbered clockwise from the top. */
    public static final int RING = 64;

    private static final double RADIUS = 0.8; // of the ring as it is drawn

    private final Tracer t;
    private final List<String> names; // every server that may ever join: its number is its place in this list
    private final int replicas;
    private final TracedPlane circle;
    private final TracedArray points;
    private final TracedGrid load;
    private int size; // server points on the ring
    private final List<Integer> owner = new ArrayList<>();
    private final List<Integer> dot = new ArrayList<>(); // dot.get(i) is the mark on the circle for points[i]
    private final boolean[] taken = new boolean[RING]; // ring positions that hold a server point
    private final boolean[] joined;
    private int servers;
    private final List<String> keys = new ArrayList<>(); // every key stored, in order of arrival
    private final List<Integer> keyPosition = new ArrayList<>();
    private final List<Integer> keyDot = new ArrayList<>();
    private final List<List<Integer>> held = new ArrayList<>(); // held.get(s): the keys server s holds, as numbers into keys

    public ConsistentHashing(Tracer t, List<String> names, int replicas) {
        this.t = t;
        this.names = names;
        this.replicas = replicas;
        this.circle = t.plane("circle", Json.parse("{\"x_min\": -1, \"x_max\": 1, \"y_min\": -1, \"y_max\": 1}"));
        this.points = t.array("points", new int[replicas * names.size()]);
        this.load = t.table("load", List.of("keys"), names);
        List<double[]> ring = new ArrayList<>();
        for (int position = 0; position < RING; position++) {
            ring.add(at(position));
        }
        circle.path("ring", ring, true, null);
        points.extent(0, points.size());
        this.joined = new boolean[names.size()];
        for (int server = 0; server < names.size(); server++) {
            held.add(new ArrayList<>());
        }
    }

    /**
     * A 32-bit number computed from every letter of the name, then scrambled.
     *
     * <p>Without the scrambling, names that differ in one letter would land side by side.
     */
    public static long hashOf(String name) {
        int h = 0;
        for (int k = 0; k < name.length(); k++) {
            h = h * 37 + name.charAt(k); // int arithmetic wraps round, keeping 32 bits
        }
        h ^= h >>> 16;
        h *= 0x85EBCA6B;
        h ^= h >>> 13;
        h *= 0xC2B2AE35;
        h ^= h >>> 16;
        return h & 0xFFFFFFFFL; // read the 32 bits as an unsigned number
    }

    /** Where a name falls on the ring. */
    public static int positionOf(String name) {
        return (int) (hashOf(name) % RING);
    }

    /** Whether a ring position lies after {@code before} and at or before {@code upto}, going clockwise. */
    public static boolean inArc(int position, int before, int upto) {
        if (before < upto) {
            return before < position && position <= upto;
        }
        return position > before || position <= upto; // the arc passes the top of the ring
    }

    /** The place on the circle of a ring position, as {x, y}: 0 at the top, going clockwise. */
    private static double[] at(int position) {
        double angle = 2.0 * Fmath.PI * position / RING;
        return new double[] {RADIUS * Fmath.sin(angle), RADIUS * Fmath.cos(angle)};
    }

    /** Binary search for the first server point at or after a position, wrapping round to the first of all. */
    private int successor(int position) {
        int lo = 0;
        int hi = size;
        while (lo < hi) {
            int mid = (lo + hi) / 2;
            if (points.get(mid) < position) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo == size) {
            lo = 0; // past the last point: carry on round to the first
        }
        points.pointer("found", lo);
        return lo;
    }

    /** The number of the server a key belongs to. There must be a server on the ring. */
    public int locate(String key) {
        int position = positionOf(key);
        t.set("hash", key + " -> " + position);
        return owner.get(successor(position));
    }

    /** Store a key on the server it belongs to, and return that server's number. */
    public int put(String key) {
        if (keys.contains(key)) {
            return locate(key); // stored already: it is where a lookup finds it
        }
        int position = positionOf(key);
        t.set("hash", key + " -> " + position);
        double[] place = at(position);
        int mark = circle.add(place[0], place[1], key, "dot");
        int i = successor(position);
        int server = owner.get(i);
        circle.pair(mark, dot.get(i));
        circle.group(mark, server);
        keys.add(key);
        keyPosition.add(position);
        keyDot.add(mark);
        held.get(server).add(keys.size() - 1);
        load.set(0, server, held.get(server).size());
        return server;
    }

    /** Find the server a key belongs to, as a client would. */
    public int lookup(String key) {
        int server = locate(key);
        t.note(key + " is at " + positionOf(key) + ": the first server point at or after it belongs to "
                + names.get(server));
        return server;
    }

    /** Put a server on the ring. Returns how many keys moved to it. */
    public int join(int server) {
        if (joined[server]) {
            return 0;
        }
        joined[server] = true;
        servers++;
        load.set(0, server, 0);
        int moved = 0;
        for (int replica = 1; replica <= replicas; replica++) {
            String point = names.get(server) + "_" + replica;
            int position = positionOf(point);
            while (taken[position]) {
                position = (position + 1) % RING; // that position has a server point already: take the next
            }
            taken[position] = true;
            t.set("hash", point + " -> " + position);
            int i = insert(position, server);
            moved += takeOver(i);
        }
        return moved;
    }

    /** Add a server point, keeping the points in order. Returns where it went. */
    private int insert(int position, int server) {
        int i = size;
        while (i > 0 && points.peek(i - 1) > position) {
            points.set(i, points.peek(i - 1)); // shift the later points up to make room
            i--;
        }
        points.set(i, position);
        size++;
        double[] place = at(position);
        int mark = circle.add(place[0], place[1], names.get(server), "diamond");
        circle.group(mark, server);
        owner.add(i, server);
        dot.add(i, mark);
        return i;
    }

    /** Move to the new point at {@code points[i]} the keys between the point before it and itself. */
    private int takeOver(int i) {
        if (size == 1) {
            return 0;
        }
        int server = owner.get(i);
        int after = owner.get((i + 1) % size); // until now these keys went on to the next point
        if (after == server) {
            return 0;
        }
        int before = points.peek((i + size - 1) % size);
        int position = points.peek(i);
        List<Integer> moving = new ArrayList<>();
        List<Integer> staying = new ArrayList<>();
        for (int k : held.get(after)) {
            if (inArc(keyPosition.get(k), before, position)) {
                moving.add(k);
            } else {
                staying.add(k);
            }
        }
        if (moving.isEmpty()) {
            return 0;
        }
        circle.path("arc", arc(before, position), false, "active");
        List<String> listed = new ArrayList<>();
        for (int k : moving) {
            listed.add(keys.get(k));
        }
        t.note(names.get(server) + " takes the keys after " + before + " up to " + position + " from "
                + names.get(after) + ": " + String.join(", ", listed));
        for (int k : moving) {
            circle.group(keyDot.get(k), server);
            held.get(server).add(k);
        }
        held.set(after, staying);
        load.set(0, after, held.get(after).size());
        load.set(0, server, held.get(server).size());
        circle.path("arc", List.of(), false, null);
        return moving.size();
    }

    /** The stretch of the ring from one position clockwise to another. */
    private static List<double[]> arc(int before, int position) {
        List<double[]> arc = new ArrayList<>();
        arc.add(at(before));
        while (before != position) {
            before = (before + 1) % RING;
            arc.add(at(before));
        }
        return arc;
    }

    /** Take a server off the ring. Its keys go to whichever server now follows them. Returns how many. */
    public int leave(int server) {
        if (!joined[server] || servers == 1) {
            return 0;
        }
        joined[server] = false;
        servers--;
        int i = 0;
        while (i < size) {
            if (owner.get(i) == server) {
                remove(i);
            } else {
                i++;
            }
        }
        List<Integer> orphans = held.get(server);
        held.set(server, new ArrayList<>());
        load.set(0, server, 0);
        if (!orphans.isEmpty()) {
            t.note(names.get(server) + " has left: each of its keys goes on round the ring to the next server point");
        }
        for (int k : orphans) {
            i = successor(keyPosition.get(k));
            int heir = owner.get(i);
            circle.pair(keyDot.get(k), dot.get(i));
            circle.group(keyDot.get(k), heir);
            held.get(heir).add(k);
            load.set(0, heir, held.get(heir).size());
        }
        return orphans.size();
    }

    /** Take the server point at {@code points[i]} off the ring and close the gap. */
    private void remove(int i) {
        taken[points.peek(i)] = false;
        circle.remove(dot.get(i));
        for (int j = i; j < size - 1; j++) {
            points.set(j, points.peek(j + 1));
        }
        size--;
        points.extent(size, points.size());
        owner.remove(i);
        dot.remove(i);
    }

    /** How many of the keys would change server under "hash mod servers" when the number of servers changes. */
    public int movedByModulo(int before, int after) {
        int moved = 0;
        for (String key : keys) {
            if (hashOf(key) % before != hashOf(key) % after) {
                moved++;
            }
        }
        return moved;
    }

    /** The number of servers on the ring. */
    public int servers() {
        return servers;
    }

    /** The number of keys stored. */
    public int keyCount() {
        return keys.size();
    }

    public static void run(Json input, Tracer t) {
        List<String> names = new ArrayList<>();
        for (Json name : input.get("servers").asList()) {
            names.add(name.asString());
        }
        ConsistentHashing ring = new ConsistentHashing(t, names, input.get("replicas").asInt());
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            String what = operation.get(1).asString();
            if (name.equals("join")) {
                int servers = ring.servers();
                int moved = ring.join(names.indexOf(what));
                if (servers > 0 && ring.servers() > servers && ring.keyCount() > 0) {
                    int modulo = ring.movedByModulo(servers, servers + 1);
                    t.note(moved + " of " + ring.keyCount() + " keys moved to " + what
                            + ". Under hash mod servers, going from " + servers + " to " + (servers + 1)
                            + " would move " + modulo + " of them");
                }
            } else if (name.equals("leave")) {
                int servers = ring.servers();
                int moved = ring.leave(names.indexOf(what));
                if (ring.servers() < servers && ring.keyCount() > 0) {
                    int modulo = ring.movedByModulo(servers, servers - 1);
                    t.note(moved + " of " + ring.keyCount() + " keys moved off " + what
                            + ". Under hash mod servers, going from " + servers + " to " + (servers - 1)
                            + " would move " + modulo + " of them");
                }
            } else if (name.equals("put") && ring.servers() > 0) {
                ring.put(what);
            } else if (name.equals("lookup") && ring.servers() > 0) {
                ring.lookup(what);
            }
        }
    }
}
