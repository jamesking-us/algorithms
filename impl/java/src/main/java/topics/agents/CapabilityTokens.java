// Capability tokens with caveats, in the style of macaroons. A token is an identifier, a list of
// caveats and one signature. The service signs the identifier with a root key only it knows, and each
// caveat added after that is signed with the previous signature as the key. Anyone holding a token can
// add a caveat (attenuate it), since that needs only the current signature, but cannot remove one: that
// would need the signature from before it, which the token no longer carries. To check a request the
// service recomputes the chain from its root key, compares the result with the token's signature, and
// then requires every caveat to hold.
//
// The signature here is a stand-in for HMAC built from the 32-bit FNV-1a hash, which is not a secure
// message authentication code: the chaining is the real mechanism, the hash is not.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class CapabilityTokens {
    private CapabilityTokens() {}

    private static final int CHAIN = 0, SERVICE = 1, CHECK = 2; // the columns of the token table

    /** A request; drop is the caveat the holder removes before presenting the token, or -1. */
    public record Request(String op, String path, int time, int drop) {}

    /** The 32-bit FNV-1a hash, as an int holding the unsigned bits. */
    public static int fnv1a(String text) {
        int h = 0x811C9DC5;
        for (int i = 0; i < text.length(); i++) {
            h ^= text.charAt(i);
            h *= 16777619;
        }
        return h;
    }

    /** The stand-in for HMAC(key, message). */
    public static int mac(int key, String message) {
        return fnv1a(String.format("%08x", Integer.toUnsignedLong(key)) + ":" + message);
    }

    /** A signature folded to four hex digits for display. */
    public static String shortForm(int signature) {
        return String.format("%04x", (signature >>> 16) ^ (signature & 0xFFFF));
    }

    /** Does the request satisfy the caveat? A caveat the service does not understand fails. */
    public static boolean holds(String caveat, Request request) {
        int space = caveat.indexOf(' ');
        String kind = space < 0 ? caveat : caveat.substring(0, space);
        String value = space < 0 ? "" : caveat.substring(space + 1);
        return switch (kind) {
            case "path" -> request.path().startsWith(value);
            case "op" -> request.op().equals(value);
            case "expires" -> request.time() < Integer.parseInt(value);
            default -> false;
        };
    }

    public static final class Token {
        private final TracedGrid table;
        private final String identifier;
        private final List<String> caveats = new ArrayList<>();
        private int signature;

        /**
         * The service mints a token: the identifier, signed with the root key. Row 0 of the table is the
         * identifier and row k + 1 caveat k.
         */
        public Token(TracedGrid table, int rootKey, String identifier, Tracer t) {
            this.table = table;
            this.identifier = identifier;
            this.signature = mac(rootKey, identifier);
            int row = table.addRow("id " + identifier);
            table.setText(row, CHAIN, shortForm(signature));
            t.note("The service signs the identifier " + identifier + " with its root key");
        }

        /** Add a caveat, signed with the current signature as the key. No root key is needed. */
        public void attenuate(String caveat) {
            signature = mac(signature, caveat);
            caveats.add(caveat);
            int row = table.addRow(caveat);
            table.setText(row, CHAIN, shortForm(signature));
        }
    }

    /**
     * The service recomputes the chain over the caveats presented (all but the dropped one) and compares it with
     * the signature, then checks each caveat against the request.
     */
    public static boolean verify(Token token, int rootKey, Request request, Tracer t) {
        TracedGrid table = token.table;
        int n = token.caveats.size();
        int expected = mac(rootKey, token.identifier);
        table.setText(0, SERVICE, shortForm(expected));
        int last = 0;
        for (int k = 0; k < n; k++) {
            if (k == request.drop()) {
                table.clear(k + 1, SERVICE);
                table.setText(k + 1, CHECK, "removed");
                table.mark(k + 1, CHECK, "rejected");
                continue;
            }
            expected = mac(expected, token.caveats.get(k));
            table.setText(k + 1, SERVICE, shortForm(expected));
            last = k + 1;
        }
        if (expected != token.signature) {
            table.mark(last, SERVICE, "rejected");
            for (int k = 0; k < n; k++) {
                if (k != request.drop()) { // no caveat is looked at
                    table.clear(k + 1, CHECK);
                    table.mark(k + 1, CHECK, "idle");
                }
            }
            t.note("The service's chain ends in " + shortForm(expected) + " but the token carries " + shortForm(token.signature)
                    + ": the caveats have been altered, so the request is denied");
            return false;
        }
        table.mark(last, SERVICE, "done");
        List<String> failed = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            String caveat = token.caveats.get(k);
            if (holds(caveat, request)) {
                table.setText(k + 1, CHECK, "holds");
                table.mark(k + 1, CHECK, "done");
            } else {
                table.setText(k + 1, CHECK, "fails");
                table.mark(k + 1, CHECK, "rejected");
                failed.add("'" + caveat + "'");
            }
        }
        if (failed.isEmpty()) {
            t.note("The signature matches and every caveat holds: allowed");
        } else {
            t.note("The signature matches, but " + String.join(" and ", failed) + (failed.size() == 1 ? " fails" : " fail") + ": denied");
        }
        return failed.isEmpty();
    }

    /**
     * Mint a token, attenuate it with the caveats in order, and check each request. A request may present the token
     * with one caveat removed. Return whether each was allowed.
     */
    public static List<Boolean> capability(int rootKey, String identifier, List<String> caveats, List<String> addedBy,
            List<Request> requests, Tracer t) {
        TracedGrid table = t.table("token", List.of(), List.of("chain", "service", "check"));
        Token token = new Token(table, rootKey, identifier, t);
        String holder = "service";
        for (int k = 0; k < caveats.size(); k++) {
            if (!addedBy.get(k).equals(holder)) {
                holder = addedBy.get(k);
                t.note("The token passes to the " + holder + ", which can add caveats with the signature alone");
            }
            token.attenuate(caveats.get(k));
        }
        t.set("signature", shortForm(token.signature));
        List<Boolean> results = new ArrayList<>();
        for (Request request : requests) {
            t.set("request", request.op() + " " + request.path() + " at " + request.time());
            if (request.drop() >= 0) {
                t.note("The holder deletes the caveat '" + caveats.get(request.drop()) + "' and presents the rest with the same signature");
            }
            results.add(verify(token, rootKey, request, t));
        }
        return results;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Holds");
        t.legend("rejected", "Fails");
        List<String> caveats = new ArrayList<>();
        List<String> addedBy = new ArrayList<>();
        for (Json c : input.get("caveats").asList()) {
            caveats.add(c.get("caveat").asString());
            addedBy.add(c.get("by").asString());
        }
        List<Request> requests = new ArrayList<>();
        for (Json r : input.get("requests").asList()) {
            requests.add(new Request(r.get("op").asString(), r.get("path").asString(), r.get("time").asInt(),
                    r.has("drop") ? r.get("drop").asInt() : -1));
        }
        capability(input.get("root_key").asInt(), input.get("id").asString(), caveats, addedBy, requests, t);
    }
}
