// A stack: last in, first out. Built on an array of fixed capacity.
package topics.linear;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Stack {
    private final Tracer t;
    private final TracedArray items;
    private int top = -1; // index of the newest value; -1 when the stack is empty

    public Stack(Tracer t, int capacity) {
        this.t = t;
        items = t.array("items", new int[capacity]);
    }

    /** Put a value on top. Refused when every slot is in use. */
    public boolean push(int value) {
        if (top == items.size() - 1) {
            t.note("The stack is full: push refused");
            return false;
        }
        top++;
        items.pointer("top", top);
        items.set(top, value);
        items.range("in use", 0, top);
        return true;
    }

    /** Take the top value off and return it, or null if the stack is empty. */
    public Integer pop() {
        if (top == -1) {
            t.note("The stack is empty: pop refused");
            return null;
        }
        int value = items.get(top);
        top--; // the value stays in its slot, but the slot is no longer in use
        items.pointer("top", top);
        items.range("in use", 0, top);
        return value;
    }

    /** Return the top value without removing it, or null if the stack is empty. */
    public Integer peek() {
        if (top == -1) {
            t.note("The stack is empty: nothing to peek at");
            return null;
        }
        return items.get(top);
    }

    /** The values from bottom to top, untraced. */
    public List<Integer> toList() {
        int[] slots = items.toArray();
        List<Integer> values = new ArrayList<>();
        for (int i = 0; i <= top; i++) {
            values.add(slots[i]);
        }
        return values;
    }

    private static void apply(Stack stack, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "push" -> stack.push(operation.get(1).asInt());
            case "pop" -> stack.pop();
            case "peek" -> stack.peek();
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        Stack stack = new Stack(t, input.get("capacity").asInt());
        for (Json operation : input.get("operations").asList()) {
            apply(stack, operation);
        }
    }
}
