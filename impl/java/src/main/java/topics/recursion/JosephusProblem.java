// Josephus problem: n people stand in a circle and every k-th one leaves. Who is left?
//
// First by simulation on a circular linked list, then by the recurrence J(n) = (J(n - 1) + k) mod n.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedList;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class JosephusProblem {
    private JosephusProblem() {}

    /** Seat people 0 to n - 1 in a ring, then go round removing every k-th. Return the survivor's seat. */
    public static int simulate(TracedNodes people, int n, int k, TracedList removed) {
        TracedNode tail = people.create(0);
        tail.setNext(tail); // one person alone is a ring
        people.pointer("tail", tail);
        for (int seat = 1; seat < n; seat++) {
            TracedNode person = people.create(seat);
            person.setNext(tail.next());
            tail.setNext(person);
            tail = person;
            people.pointer("tail", tail);
        }

        TracedNode prev = tail; // counting starts at the person after prev
        people.pointer("prev", prev);
        for (int round = 0; round < n - 1; round++) {
            for (int step = 0; step < k - 1; step++) {
                prev = prev.next(); // these people count and stay
                people.pointer("prev", prev);
            }
            TracedNode victim = prev.next(); // the k-th person leaves
            victim.mark("rejected");
            int seat = victim.value();
            removed.append(seat);
            prev.setNext(victim.next());
            if (victim == tail) {
                tail = prev;
                people.pointer("tail", tail);
            }
            people.free(victim);
        }
        people.drop("prev");
        tail.mark("done");
        return tail.value();
    }

    /** The survivor's seat in a circle of n, counting seats from where the counting starts. */
    public static int josephus(TracedGrid survivor, Tracer t, int n, int k) {
        t.enter("josephus", "n", n, "k", k);
        int position = 0; // with n == 1 the only person survives
        if (n > 1) {
            // The first to leave is seat (k - 1) mod n. Counting then starts again k seats on,
            // in a circle of n - 1: the answer for n - 1, shifted by k.
            position = (josephus(survivor, t, n - 1, k) + k) % n;
        }
        survivor.set(0, n - 1, position);
        t.exit();
        return position;
    }

    public static void run(Json input, Tracer t) {
        int n = input.get("n").asInt();
        int k = input.get("k").asInt();
        t.legend("rejected", "Leaving");
        t.legend("done", "Survivor");
        TracedNodes people = t.nodes("circle", "list");
        TracedList removed = t.list("removed");
        int seat = simulate(people, n, k, removed);
        t.set("simulation", seat);

        List<String> columns = new ArrayList<>();
        for (int m = 1; m <= n; m++) {
            columns.add(String.valueOf(m));
        }
        TracedGrid survivor = t.table("J", List.of("J(n)"), columns);
        int position = josephus(survivor, t, n, k);
        survivor.mark(0, n - 1, "done");
        t.set("recurrence", position);
    }
}
