// Gap buffer: the text of an editor in one array with a gap of free slots at the cursor. Typing
// fills the gap, deleting widens it, and moving the cursor carries characters across it.
package topics.linear;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Characters in slots[0..gapStart-1] come before the cursor, those in slots[gapEnd..] after it.
 *
 * <p>The slots between are the gap, free for typing. Each slot holds one character, stored as its
 * character code and shown as the character.
 */
public final class GapBuffer {
    private final Tracer t;
    private final TracedBuckets slots;
    private int gapStart; // the cursor: the first free slot
    private int gapEnd; // one past the last free slot

    public GapBuffer(Tracer t, int capacity, String text) {
        this.t = t;
        this.slots = t.buckets("buffer", capacity);
        this.gapStart = text.length();
        this.gapEnd = capacity;
        for (int i = 0; i < text.length(); i++) {
            slots.put(i, text.charAt(i), String.valueOf(text.charAt(i)));
        }
        for (int i = gapStart; i < gapEnd; i++) {
            slots.mark(i, "frontier");
        }
        show();
    }

    /** Type one character at the cursor: it fills the first slot of the gap. */
    public void insert(char ch) {
        if (gapStart == gapEnd) {
            grow();
        }
        slots.put(gapStart, ch, String.valueOf(ch));
        slots.mark(gapStart, "idle");
        gapStart++;
    }

    /** Delete the character before the cursor: its slot joins the gap. Nothing is moved. */
    public void backspace() {
        if (gapStart == 0) {
            return;
        }
        gapStart--;
        slots.remove(gapStart, 0);
        slots.mark(gapStart, "frontier");
    }

    /** Put the cursor before character {@code position}, carrying each character it passes across the gap. */
    public void moveTo(int position) {
        while (gapStart > position) {
            // Left: the character before the gap moves to the far end of the gap.
            gapStart--;
            gapEnd--;
            int code = slots.peekKey(gapStart, 0);
            slots.remove(gapStart, 0);
            slots.put(gapEnd, code, String.valueOf((char) code));
            slots.mark(gapEnd, "idle");
            slots.mark(gapStart, "frontier");
        }
        while (gapStart < position) {
            // Right: the character after the gap moves to its near end.
            int code = slots.peekKey(gapEnd, 0);
            slots.remove(gapEnd, 0);
            slots.put(gapStart, code, String.valueOf((char) code));
            slots.mark(gapStart, "idle");
            slots.mark(gapEnd, "frontier");
            gapStart++;
            gapEnd++;
        }
    }

    /** The gap is used up: move to an array twice the size, with the new gap at the cursor. */
    private void grow() {
        int capacity = slots.count();
        List<Integer> before = new ArrayList<>();
        List<Integer> after = new ArrayList<>();
        for (int i = 0; i < gapStart; i++) {
            before.add(slots.peekKey(i, 0));
        }
        for (int i = gapEnd; i < capacity; i++) {
            after.add(slots.peekKey(i, 0));
        }
        t.note("The gap is used up: copy the text into " + 2 * capacity + " slots");
        capacity *= 2;
        slots.resize(capacity);
        for (int i = 0; i < before.size(); i++) {
            int code = before.get(i);
            slots.put(i, code, String.valueOf((char) code));
        }
        gapEnd = capacity - after.size();
        for (int i = 0; i < after.size(); i++) {
            int code = after.get(i);
            slots.put(gapEnd + i, code, String.valueOf((char) code));
        }
        for (int i = gapStart; i < gapEnd; i++) {
            slots.mark(i, "frontier");
        }
    }

    /** The number of characters in the text. */
    public int length() {
        return slots.count() - (gapEnd - gapStart);
    }

    /** The text, untraced. */
    @Override
    public String toString() {
        StringBuilder text = new StringBuilder();
        for (int i = 0; i < gapStart; i++) {
            text.append((char) slots.peekKey(i, 0));
        }
        for (int i = gapEnd; i < slots.count(); i++) {
            text.append((char) slots.peekKey(i, 0));
        }
        return text.toString();
    }

    /** Show the text with a bar at the cursor, and where the gap is. */
    public void show() {
        String text = toString();
        t.set("text", text.substring(0, gapStart) + "|" + text.substring(gapStart));
        t.set("gap", gapStart < gapEnd ? gapStart + ".." + (gapEnd - 1) : "none");
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Gap");
        GapBuffer buffer = new GapBuffer(t, input.get("capacity").asInt(), input.get("text").asString());
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            if (name.equals("insert")) {
                for (char ch : operation.get(1).asString().toCharArray()) {
                    buffer.insert(ch);
                }
            } else if (name.equals("backspace")) {
                for (int k = 0; k < operation.get(1).asInt(); k++) {
                    buffer.backspace();
                }
            } else if (name.equals("move")) {
                buffer.moveTo(Math.min(operation.get(1).asInt(), buffer.length()));
            }
            buffer.show();
        }
    }
}
