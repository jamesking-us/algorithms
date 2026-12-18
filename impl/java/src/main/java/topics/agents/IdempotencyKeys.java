// Idempotency keys: a client that gets no reply cannot tell whether its request was lost or only the
// answer, so it sends the request again. A server that keeps a table of keys looks the key up first: a
// key it has seen is answered from the stored result, and the side effect is not repeated. A key that is
// still being worked on makes the duplicate wait, a key reused with other arguments is refused, and a key
// that has expired is a new request again. The client and its lost replies are a script.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class IdempotencyKeys {
    private IdempotencyKeys() {}

    private static final int TIME = 0, KEY = 1, SERVER = 2, REPLY = 3; // the columns of the client's attempts
    private static final int AMOUNT = 0, RECEIPT = 1, EXPIRES = 2; // the columns of the server's key table
    private static final int PAID = 0, AT = 1, NUMBER = 2; // the columns of the ledger

    /** What the server did ("act", "same", "wait" or "clash"), the receipt (0 if refused) and the time of the reply. */
    public record Handled(String did, int receipt, int replyTime) {}

    /** A payment service: every charge it performs is a row of the ledger. */
    public static final class Server {
        private final TracedGrid keys;
        private final TracedGrid ledger;
        private final Tracer t;
        private final int work; // how long a charge takes
        private final int ttl; // how long a key is remembered after its charge is finished
        private final List<String> names = new ArrayList<>(); // one entry per row of the key table
        private final List<Integer> amounts = new ArrayList<>();
        private final List<Integer> receipts = new ArrayList<>();
        private final List<Integer> finished = new ArrayList<>(); // when the charge is done and its result stored
        private final List<Boolean> live = new ArrayList<>(); // false once the key has expired
        final List<Integer> charges = new ArrayList<>(); // the operation behind each row of the ledger
        private int charged;

        public Server(TracedGrid keys, TracedGrid ledger, Tracer t, int work, int ttl) {
            this.keys = keys;
            this.ledger = ledger;
            this.t = t;
            this.work = work;
            this.ttl = ttl;
        }

        /** The row of a key that is still remembered, or -1. Keys past their time are forgotten first. */
        private int find(String key, int now) {
            int found = -1;
            for (int row = 0; row < names.size(); row++) {
                if (!live.get(row)) {
                    continue;
                }
                if (finished.get(row) + ttl <= now) {
                    live.set(row, false);
                    keys.setText(row, EXPIRES, "gone");
                } else if (names.get(row).equals(key)) {
                    found = row;
                }
            }
            return found;
        }

        /** The side effect: take the money and write it in the ledger. Return the receipt number. */
        private int charge(int now, int op, int amount) {
            int receipt = 101 + charges.size();
            int row = ledger.addRow("op " + op);
            ledger.set(row, PAID, amount);
            ledger.set(row, AT, now);
            ledger.set(row, NUMBER, receipt);
            boolean repeated = charges.contains(op);
            charges.add(op);
            charged += amount;
            t.set("charged in total", charged);
            if (repeated) {
                for (int column = 0; column <= NUMBER; column++) {
                    ledger.mark(row, column, "rejected");
                }
                t.note("Operation " + op
                        + " has been charged a second time: the server could not know this request was a retry");
            }
            return receipt;
        }

        /** Serve one request. */
        public Handled handle(int now, int op, String key, int amount) {
            if (key.isEmpty()) { // no key: every request is new
                return new Handled("act", charge(now, op, amount), now + work);
            }
            int row = find(key, now);
            if (row < 0) {
                int receipt = charge(now, op, amount);
                row = keys.addRow(key);
                names.add(key);
                amounts.add(amount);
                receipts.add(receipt);
                finished.add(now + work);
                live.add(true);
                keys.set(row, AMOUNT, amount);
                keys.set(row, RECEIPT, receipt);
                keys.set(row, EXPIRES, now + work + ttl);
                return new Handled("act", receipt, now + work);
            }
            keys.get(row, AMOUNT);
            if (amounts.get(row) != amount) { // the same key for a different request: a client bug
                t.note("Key " + key + " was first used to pay " + amounts.get(row) + ", not " + amount
                        + ": the server refuses a key reused for a different request");
                return new Handled("clash", 0, now);
            }
            keys.get(row, RECEIPT);
            if (now < finished.get(row)) { // the first request is still running
                t.note("Key " + key + " is still being worked on: the duplicate waits until time " + finished.get(row)
                        + " and gets the first request's result");
                return new Handled("wait", receipts.get(row), finished.get(row));
            }
            return new Handled("same", receipts.get(row), now);
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Charged");
        t.legend("visited", "Answered from the key table");
        t.legend("frontier", "Reply lost");
        t.legend("target", "Refused");
        t.legend("rejected", "Charged twice");
        TracedGrid attempts = t.table("attempts", List.of(), List.of("time", "key", "server", "reply"));
        TracedGrid keys = t.table("key table", List.of(), List.of("amount", "receipt", "expires"));
        TracedGrid ledger = t.table("ledger", List.of(), List.of("amount", "time", "receipt"));
        Server server = new Server(keys, ledger, t, input.get("work").asInt(), input.get("ttl").asInt());
        t.set("charged in total", 0);
        for (Json attempt : input.get("attempts").asList()) {
            int now = attempt.get("time").asInt();
            int op = attempt.get("op").asInt();
            int amount = attempt.get("amount").asInt();
            String key = attempt.get("key").asString();
            t.set("time", now);
            int row = attempts.addRow("op " + op + ": pay " + amount);
            attempts.set(row, TIME, now);
            attempts.setText(row, KEY, key.isEmpty() ? "-" : key);
            Handled handled = server.handle(now, op, key, amount);
            String did = handled.did();
            attempts.setText(row, SERVER, did);
            attempts.mark(row, SERVER, did.equals("act") ? "done" : did.equals("clash") ? "target" : "visited");
            if (did.equals("clash")) {
                attempts.setText(row, REPLY, "err");
                attempts.mark(row, REPLY, "target");
            } else if (attempt.get("lost").asBoolean()) {
                attempts.setText(row, REPLY, "lost");
                attempts.mark(row, REPLY, "frontier");
            } else {
                attempts.set(row, REPLY, handled.receipt());
            }
        }
        List<Integer> ops = new ArrayList<>();
        List<Integer> twice = new ArrayList<>();
        for (int op : server.charges) {
            if (!ops.contains(op)) {
                ops.add(op);
            } else if (!twice.contains(op)) {
                twice.add(op);
            }
        }
        String summary = server.charges.size() + " charges for " + ops.size()
                + (ops.size() == 1 ? " operation" : " operations");
        if (twice.isEmpty()) {
            t.note(summary + ": every operation was paid exactly once");
            return;
        }
        List<String> names = new ArrayList<>();
        for (int op : twice) {
            names.add("op " + op);
        }
        t.note(summary + ": " + String.join(", ", names) + " paid more than once");
    }
}
