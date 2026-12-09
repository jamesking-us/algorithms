// Boyer-Moore majority vote: one candidate and one counter find the value held by more than half.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class BoyerMooreMajorityVote {
    private BoyerMooreMajorityVote() {}

    /** Return the value that fills more than half of a, or -1 if there is none. Values are &gt;= 0. */
    public static int majority(TracedArray a, Tracer t) {
        // Pass 1: each value votes for the candidate or against it; a new candidate starts at zero votes.
        int candidate = -1;
        int count = 0;
        int held = -1;
        for (int i = 0; i < a.size(); i++) {
            a.pointer("i", i);
            int value = a.get(i);
            if (count == 0) {
                if (held >= 0) {
                    a.mark(held, "idle");
                }
                candidate = value;
                held = i;
                a.mark(held, "pivot");
                t.set("candidate", candidate);
            }
            if (value == candidate) {
                count++;
            } else {
                count--;
            }
            t.set("count", count);
        }
        a.pointer("i", -1);

        // Pass 2: the survivor is the only possible majority. Count it to be sure.
        int occurrences = 0;
        for (int i = 0; i < a.size(); i++) {
            a.pointer("i", i);
            if (a.get(i) == candidate) {
                occurrences++;
                a.mark(i, "target");
                t.set("occurrences", occurrences);
            } else {
                a.mark(i, "rejected");
            }
        }
        a.pointer("i", -1);
        if (2 * occurrences > a.size()) {
            t.set("majority", candidate);
            return candidate;
        }
        t.note("The candidate fills only half or less: there is no majority");
        return -1;
    }

    public static void run(Json input, Tracer t) {
        majority(t.array("a", input.get("values")), t);
    }
}
