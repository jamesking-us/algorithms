// File leases with heartbeats: before editing a file an agent claims a lease on it. A lease has an owner
// and an expiry time; the owner pushes the expiry back with a heartbeat, and anyone else who wants the
// file waits. A lease that is not renewed expires and passes to the next in line, so a crashed owner
// cannot block the file for ever. Every grant also raises the file's fencing number, and a write must
// carry the number of the grant it was made under: a write from an owner whose lease has since been given
// to another carries an old number and is rejected. The agents are a script of timed actions.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class FileLeases {
    private FileLeases() {}

    private static final int OWNER = 0, EXPIRES = 1, FENCING = 2, CONTENT = 3; // the columns of the files table

    /** The lease service and the file store behind it. */
    public static final class Leases {
        private final TracedGrid files;
        private final TracedGrid timeline;
        private final Tracer t;
        private final List<String> agents;
        private final List<String> names;
        private final int[][] rows; // rows[agent][file] is that pair's row of the timeline
        private final int ttl; // how long a lease lasts without a heartbeat
        private final boolean fencing; // whether the store checks the fencing number of a write
        private final int[] owner;
        private final int[] expires;
        private final int[] grants; // the file's fencing number: how many times it has been granted
        private final int[] content;
        private final List<List<Integer>> waiting = new ArrayList<>();
        // What each agent believes about each file: that it holds the lease, under which grant, and
        // what the file contained when it last read or wrote it.
        private final boolean[][] believes;
        private final int[][] token;
        private final int[][] copy;
        int lostUpdates;

        public Leases(TracedGrid files, TracedGrid timeline, Tracer t, List<String> agents, List<String> names,
                int[] content, int[][] rows, int ttl, boolean fencing) {
            this.files = files;
            this.timeline = timeline;
            this.t = t;
            this.agents = agents;
            this.names = names;
            this.rows = rows;
            this.ttl = ttl;
            this.fencing = fencing;
            int count = names.size();
            owner = new int[count];
            Arrays.fill(owner, -1);
            expires = new int[count];
            grants = new int[count];
            this.content = content.clone();
            for (int file = 0; file < count; file++) {
                waiting.add(new ArrayList<>());
            }
            believes = new boolean[agents.size()][count];
            token = new int[agents.size()][count];
            copy = new int[agents.size()][count];
        }

        private void show(int agent, int file, int time, String text, String state) {
            timeline.setText(rows[agent][file], time, text);
            if (!state.isEmpty()) {
                timeline.mark(rows[agent][file], time, state);
            }
        }

        private void grant(int agent, int file, int now) {
            owner[file] = agent;
            expires[file] = now + ttl;
            grants[file]++;
            files.setText(file, OWNER, agents.get(agent));
            files.set(file, EXPIRES, expires[file]);
            files.set(file, FENCING, grants[file]);
            believes[agent][file] = true;
            token[agent][file] = grants[file];
            copy[agent][file] = content[file]; // the new owner reads the file
            show(agent, file, now, "get", "done");
        }

        /** The file is free: the first agent waiting for it, if any, gets the lease. */
        private void passOn(int file, int now) {
            owner[file] = -1;
            if (!waiting.get(file).isEmpty()) {
                int next = waiting.get(file).remove(0);
                grant(next, file, now);
            } else {
                files.setText(file, OWNER, "-");
                files.clear(file, EXPIRES);
            }
        }

        /** Take back every lease whose time ran out at or before `now`, and pass each on at that time. */
        public void expire(int now) {
            for (int file = 0; file < names.size(); file++) {
                while (owner[file] >= 0 && expires[file] <= now) {
                    int at = expires[file];
                    int late = owner[file];
                    t.set("time", at);
                    show(late, file, at, "exp", "visited");
                    passOn(file, at);
                    String heir = owner[file] >= 0
                            ? "it passes to " + agents.get(owner[file]) + ", who was waiting"
                            : "the file is free";
                    t.note("No heartbeat from " + agents.get(late) + ": its lease on " + names.get(file)
                            + " runs out at time " + at + " and " + heir);
                }
            }
        }

        public void claim(int agent, int file, int now) {
            if (owner[file] < 0) {
                grant(agent, file, now);
            } else if (owner[file] == agent) {
                renew(agent, file, now);
            } else {
                believes[agent][file] = false; // it can see that someone else holds the lease
                if (!waiting.get(file).contains(agent)) {
                    waiting.get(file).add(agent);
                }
                show(agent, file, now, "wait", "frontier");
            }
        }

        /** A heartbeat: the owner says it is still alive, and the expiry moves back. */
        public void renew(int agent, int file, int now) {
            if (owner[file] != agent) {
                believes[agent][file] = false;
                show(agent, file, now, "hb", "rejected");
                return;
            }
            expires[file] = now + ttl;
            files.set(file, EXPIRES, expires[file]);
            show(agent, file, now, "hb", "");
        }

        /**
         * The agent adds `add` to its copy of the file and writes the result. Return whether the store
         * took the write.
         */
        public boolean write(int agent, int file, int now, int add) {
            if (!believes[agent][file]) { // an agent that knows it has no lease does not write
                show(agent, file, now, "skip", "");
                return false;
            }
            if (fencing && token[agent][file] < grants[file]) {
                believes[agent][file] = false;
                show(agent, file, now, "wr", "rejected");
                t.note(agents.get(agent) + " writes under grant " + token[agent][file] + ", but " + names.get(file)
                        + " is at grant " + grants[file] + ": the store rejects the stale write");
                return false;
            }
            int value = copy[agent][file] + add;
            boolean overwritten = content[file] != copy[agent][file]; // someone wrote since this agent read
            content[file] = value;
            copy[agent][file] = value;
            files.set(file, CONTENT, value);
            show(agent, file, now, "wr", "done");
            if (overwritten) {
                lostUpdates++;
                files.mark(file, CONTENT, "target");
                t.note(agents.get(agent) + " still believes it holds the lease and writes over a newer version of "
                        + names.get(file) + ": the other agent's update is lost");
            }
            return true;
        }

        public void release(int agent, int file, int now) {
            believes[agent][file] = false;
            show(agent, file, now, "rel", "");
            if (owner[file] == agent) {
                passOn(file, now);
            }
        }
    }

    private static List<String> strings(Json list) {
        List<String> out = new ArrayList<>();
        for (Json item : list.asList()) {
            out.add(item.asString());
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Granted or accepted");
        t.legend("frontier", "Waiting");
        t.legend("visited", "Lease expired");
        t.legend("rejected", "Rejected");
        t.legend("target", "Lost update");
        List<String> agents = strings(input.get("agents"));
        List<String> names = strings(input.get("files"));
        int[] content = input.get("content").asIntArray();
        List<Json> events = input.get("events").asList();
        int until = input.get("until").asInt();
        // One row of the timeline for every agent and file that meet in the script, in order of appearance.
        int[][] rows = new int[agents.size()][names.size()];
        for (int[] row : rows) {
            Arrays.fill(row, -1);
        }
        List<String> labels = new ArrayList<>();
        for (Json event : events) {
            int agent = event.get("agent").asInt();
            int file = event.get("file").asInt();
            if (rows[agent][file] < 0) {
                rows[agent][file] = labels.size();
                labels.add(agents.get(agent) + ": " + names.get(file));
            }
        }
        List<String> times = new ArrayList<>();
        for (int time = 0; time <= until; time++) {
            times.add(String.valueOf(time));
        }
        TracedGrid files = t.table("files", names, List.of("owner", "expires", "fencing", "content"));
        TracedGrid timeline = t.table("timeline", labels, times);
        for (int file = 0; file < names.size(); file++) {
            files.setText(file, OWNER, "-");
            files.set(file, FENCING, 0);
            files.set(file, CONTENT, content[file]);
        }
        Leases leases = new Leases(files, timeline, t, agents, names, content, rows, input.get("ttl").asInt(),
                input.get("fencing").asBoolean());
        for (Json event : events) {
            int now = event.get("time").asInt();
            leases.expire(now);
            t.set("time", now);
            int agent = event.get("agent").asInt();
            int file = event.get("file").asInt();
            switch (event.get("action").asString()) {
                case "claim" -> leases.claim(agent, file, now);
                case "renew" -> leases.renew(agent, file, now);
                case "write" -> leases.write(agent, file, now, event.get("add").asInt());
                default -> leases.release(agent, file, now);
            }
        }
        leases.expire(until);
        t.set("time", until);
        if (leases.lostUpdates > 0) {
            t.note("Without a fencing check " + leases.lostUpdates
                    + (leases.lostUpdates == 1 ? " update was" : " updates were")
                    + " lost: an expired lease stopped nobody from writing");
        } else {
            t.note("No update was lost: every write that was taken built on the newest version of its file");
        }
    }
}
