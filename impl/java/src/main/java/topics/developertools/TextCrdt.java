// Text CRDT (a replicated growable array): several replicas of one text are edited at the same time,
// with no lock and no server deciding the order. Every character has an identity that never changes, made
// of a counter and the replica that typed it. An insertion names the character it goes after, and a
// deletion names the character it removes, which stays in the list as a tombstone so that later operations
// can still refer to it. Replicas apply each other's operations in whatever order they arrive and end with
// the same text.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class TextCrdt {
    private TextCrdt() {}

    static final int SITES = 4; // an identity is counter * SITES + site, so identities compare by counter, then by site
    static final String SITE_NAMES = "sAB"; // site 0 wrote the starting text, sites 1 and 2 are the replicas A and B
    static final int START = 0; // the identity of the marker before the first character

    /** An identity as it is shown: the site and the counter, such as A5. */
    static String idName(int identity) {
        return SITE_NAMES.charAt(identity % SITES) + Integer.toString(identity / SITES);
    }

    static final class Operation {
        final boolean insert; // an insertion or a deletion
        final int identity; // of the new character (0 for a deletion)
        final int reference; // the character to insert after, or the character to delete
        final char letter;
        int number = -1; // its row in the table of operations, once it has one

        Operation(boolean insert, int identity, int reference, char letter) {
            this.insert = insert;
            this.identity = identity;
            this.reference = reference;
            this.letter = letter;
        }

        String describe() {
            if (insert) {
                return idName(identity) + ": put " + letter + " after " + idName(reference);
            }
            return "delete " + idName(reference);
        }
    }

    static final class Replica {
        final int site;
        private int clock; // the largest counter this replica has seen
        private final List<Integer> ids = new ArrayList<>(); // the identity of every element, in text order
        private final List<Character> chars = new ArrayList<>();
        private final List<Boolean> deleted = new ArrayList<>();
        private final List<Operation> waiting = new ArrayList<>(); // arrived before the character they refer to
        private final TracedNodes nodes;
        private final List<TracedNode> picture = new ArrayList<>();

        Replica(int site, String start, Tracer t) {
            this.site = site;
            clock = start.length();
            ids.add(START); // element 0 is the start marker
            chars.add('^');
            deleted.add(false);
            nodes = t.nodes("replica " + SITE_NAMES.charAt(site), "list");
            picture.add(nodes.create(0, "^"));
            for (int k = 0; k < start.length(); k++) {
                place(k + 1, (k + 1) * SITES, start.charAt(k));
            }
        }

        /** What a reader of this replica sees: the characters that are not deleted. */
        String text() {
            StringBuilder sb = new StringBuilder();
            for (int k = 1; k < ids.size(); k++) {
                if (!deleted.get(k)) {
                    sb.append(chars.get(k).charValue());
                }
            }
            return sb.toString();
        }

        /** Where the element with this identity is, or -1 if it has not arrived here. */
        private int find(int identity) {
            for (int k = 0; k < ids.size(); k++) {
                if (ids.get(k) == identity) {
                    return k;
                }
            }
            return -1;
        }

        /** The element that is visible character number `position`, counting from 1; 0 is the start marker. */
        private int visible(int position) {
            int k = 0;
            int seen = 0;
            while (seen < position) {
                k++;
                if (!deleted.get(k)) {
                    seen++;
                }
            }
            return k;
        }

        /** Put a new element at index `at` of the list. */
        private void place(int at, int identity, char letter) {
            TracedNode node = nodes.create(identity / SITES, String.valueOf(letter));
            node.note(idName(identity));
            if (at < picture.size()) {
                node.setNext(picture.get(at));
            }
            picture.get(at - 1).setNext(node);
            ids.add(at, identity);
            chars.add(at, letter);
            deleted.add(at, false);
            picture.add(at, node);
        }

        /** The user of this replica types a character after visible character `position` (0: at the start). */
        Operation type(int position, char letter) {
            clock++;
            Operation operation = new Operation(true, clock * SITES + site, ids.get(visible(position)), letter);
            apply(operation);
            return operation;
        }

        /** The user of this replica deletes visible character number `position`, counting from 1. */
        Operation erase(int position) {
            Operation operation = new Operation(false, 0, ids.get(visible(position)), ' ');
            apply(operation);
            return operation;
        }

        /**
         * Apply an operation, local or from another replica. Return false, changing nothing, if the
         * character it refers to has not arrived here yet.
         */
        private boolean apply(Operation operation) {
            int at = find(operation.reference);
            if (at < 0) {
                return false;
            }
            if (!operation.insert) {
                deleted.set(at, true);
                picture.get(at).mark("rejected"); // a tombstone: hidden from readers, kept as an anchor
                return true;
            }
            clock = Math.max(clock, operation.identity / SITES);
            at++;
            // Others may have inserted after the same character. The larger identity goes first, on every
            // replica, so skip the elements here that outrank the new one.
            while (at < ids.size() && ids.get(at) > operation.identity) {
                at++;
            }
            place(at, operation.identity, operation.letter);
            picture.get(at).mark("done");
            return true;
        }

        /**
         * Take an operation from the network. Return the operations that could now be applied: this one
         * and any that were waiting for it, or none if it has to wait itself.
         */
        List<Operation> receive(Operation operation) {
            List<Operation> applied = new ArrayList<>();
            if (!apply(operation)) {
                waiting.add(operation);
                return applied;
            }
            applied.add(operation);
            boolean progress = true;
            while (progress) {
                progress = false;
                for (int k = 0; k < waiting.size(); k++) {
                    if (apply(waiting.get(k))) {
                        applied.add(waiting.remove(k));
                        progress = true;
                        break;
                    }
                }
            }
            return applied;
        }
    }

    /** Two replicas, the operations they have made, and a table of where each operation has got to. */
    static final class Session {
        private final Tracer t;
        final Replica[] replicas = new Replica[2];
        final List<Operation> operations = new ArrayList<>();
        private final List<boolean[]> delivered = new ArrayList<>(); // whether each replica has been sent each operation
        private final TracedGrid table;

        Session(String start, Tracer t) {
            this.t = t;
            replicas[0] = new Replica(1, start, t);
            replicas[1] = new Replica(2, start, t);
            table = t.table("operations", List.of(), List.of("at A", "at B"));
            showText();
        }

        private void showText() {
            for (Replica replica : replicas) {
                t.set(SITE_NAMES.charAt(replica.site) + " reads", replica.text());
            }
        }

        /** Record an operation that replica `by` has just made and applied to itself. */
        void made(Operation operation, int by) {
            int row = table.addRow(operation.describe());
            operation.number = row;
            operations.add(operation);
            delivered.add(new boolean[] {by == 0, by == 1});
            table.setText(row, by, "made");
            table.mark(row, by, "done");
            table.setText(row, 1 - by, "...");
            table.mark(row, 1 - by, "frontier");
            showText();
        }

        /** The network hands operation `number` to replica `to`. */
        void deliver(int number, int to) {
            if (delivered.get(number)[to]) {
                return;
            }
            delivered.get(number)[to] = true;
            List<Operation> applied = replicas[to].receive(operations.get(number));
            if (applied.isEmpty()) {
                table.setText(number, to, "wait");
                table.mark(number, to, "visited");
                t.note("Replica " + SITE_NAMES.charAt(to + 1) + " has not yet seen "
                        + idName(operations.get(number).reference)
                        + ", which this operation refers to: it is set aside until that character arrives");
            }
            for (Operation operation : applied) {
                table.setText(operation.number, to, "ok");
                table.mark(operation.number, to, "done");
            }
            showText();
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Deleted: a tombstone");
        t.legend("done", "Applied");
        t.legend("frontier", "On its way");
        t.legend("visited", "Waiting for its anchor");
        Session session = new Session(input.get("start").asString(), t);
        for (Json step : input.get("steps").asList()) {
            String action = step.get("do").asString();
            if (action.equals("deliver")) {
                session.deliver(step.get("operation").asInt() - 1, step.get("to").asString().equals("A") ? 0 : 1);
                continue;
            }
            int by = step.get("at").asString().equals("A") ? 0 : 1;
            int position = step.get("position").asInt();
            if (action.equals("insert")) {
                Operation typed = session.replicas[by].type(position, step.get("char").asString().charAt(0));
                session.made(typed, by);
            } else {
                Operation erased = session.replicas[by].erase(position);
                session.made(erased, by);
            }
        }
        for (int number = 0; number < session.operations.size(); number++) { // whatever is on its way arrives in the end
            for (int to = 0; to < 2; to++) {
                session.deliver(number, to);
            }
        }
        String a = session.replicas[0].text();
        String b = session.replicas[1].text();
        if (!a.equals(b)) {
            t.note("The replicas disagree: A reads " + a + " and B reads " + b);
        } else if (input.has("meant") && !a.equals(input.get("meant").asString())) {
            t.note("Both replicas read " + a + ". They agree, but each author meant " + input.get("meant").asString()
                    + ": the same text everywhere is all that is promised, not the text anyone wanted");
        } else {
            t.note("Both replicas read " + a + ": the same operations, applied in different orders, gave the same text");
        }
    }
}
