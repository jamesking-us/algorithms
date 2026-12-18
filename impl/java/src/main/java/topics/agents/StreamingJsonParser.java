// Parsing streamed tool arguments: the JSON object of a tool call arrives in fragments that cut it
// anywhere, even inside a string escape or a number. An incremental parser reads one character at a time,
// keeping a state and a stack of the containers still open, so that after every fragment it can say which
// top-level fields are complete and usable, which is still arriving, and, if the stream stops or breaks,
// exactly where.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedSymbolStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class StreamingJsonParser {
    private StreamingJsonParser() {}

    private static final int STATUS = 0, CHARS = 1; // the columns of the fields table

    public enum State {
        START, FIRST_KEY, KEY, COLON, VALUE, FIRST_ITEM, AFTER_VALUE, STRING, ESCAPE, UNICODE, LITERAL,
        MINUS, ZERO, INTEGER, POINT, FRACTION, EXPONENT, EXPONENT_SIGN, EXPONENT_DIGITS, END
    }

    private static boolean isDigit(char ch) {
        return ch >= '0' && ch <= '9';
    }

    private static boolean inNumber(State state) {
        return state.compareTo(State.MINUS) >= 0 && state.compareTo(State.EXPONENT_DIGITS) <= 0;
    }

    /** The states in which a number may stop. */
    private static boolean endedNumber(State state) {
        return state == State.ZERO || state == State.INTEGER || state == State.FRACTION
                || state == State.EXPONENT_DIGITS;
    }

    /**
     * A JSON parser that can be fed one character at a time. Its whole memory is the state, the stack of
     * open containers and a few counters, so it can stop after any character and go on with the next.
     */
    public static final class StreamParser {
        private final TracedSymbolStack stack; // "{" or "[" for every container still open, innermost on top
        private final TracedGrid fields;
        final List<String> names; // the top-level fields: the rows of the table
        final List<String> values = new ArrayList<>(); // the text of each complete value, "" until then
        State state = State.START;
        final StringBuilder text = new StringBuilder(); // everything received so far
        String error = ""; // what was expected where the input went wrong
        private boolean isKey; // the string being read is a key, not a value
        private int keyStart;
        private String literal = ""; // the rest of true, false or null still to come
        private int hexLeft; // hexadecimal digits of a unicode escape still to come
        private int keyRow = -1; // the row of the top-level key read last
        int field = -1; // the row of the top-level field whose value is arriving, -1 between values
        int valueStart;
        int numberStart;

        public StreamParser(TracedSymbolStack stack, TracedGrid fields, List<String> names) {
            this.stack = stack;
            this.fields = fields;
            this.names = new ArrayList<>(names);
            for (int row = 0; row < names.size(); row++) {
                values.add("");
            }
        }

        /** Consume one character. False if no JSON object can continue this way. */
        public boolean feed(char ch) {
            int pos = text.length();
            text.append(ch);
            if (inNumber(state)) {
                if (number(ch)) {
                    return true;
                }
                if (!endedNumber(state)) {
                    return fail("a digit");
                }
                endValue(pos); // the number ended before this character, which is still to be dealt with
            }
            State state = this.state;
            if (state == State.STRING) {
                if (ch == '"') {
                    if (isKey) {
                        endKey(pos);
                    } else {
                        endValue(pos + 1);
                    }
                } else if (ch == '\\') {
                    this.state = State.ESCAPE;
                } else if (ch < ' ') {
                    return fail("no control character inside a string");
                }
                return true;
            }
            if (state == State.ESCAPE) {
                if (ch == 'u') {
                    this.state = State.UNICODE;
                    hexLeft = 4;
                } else if ("\"\\/bfnrt".indexOf(ch) >= 0) {
                    this.state = State.STRING;
                } else {
                    return fail("one of \" \\ / b f n r t u after a backslash");
                }
                return true;
            }
            if (state == State.UNICODE) {
                if ("0123456789abcdefABCDEF".indexOf(ch) < 0) {
                    return fail("a hexadecimal digit");
                }
                hexLeft--;
                if (hexLeft == 0) {
                    this.state = State.STRING;
                }
                return true;
            }
            if (state == State.LITERAL) {
                if (ch != literal.charAt(0)) {
                    return fail("\"" + literal.charAt(0) + "\"");
                }
                literal = literal.substring(1);
                if (literal.isEmpty()) {
                    endValue(pos + 1);
                }
                return true;
            }
            if (" \t\n\r".indexOf(ch) >= 0) { // between tokens, white space means nothing
                return true;
            }
            if (state == State.START) {
                if (ch != '{') {
                    return fail("{ to open the arguments");
                }
                stack.push("{");
                this.state = State.FIRST_KEY;
            } else if (state == State.FIRST_KEY || state == State.KEY) {
                if (ch == '"') {
                    isKey = true;
                    keyStart = pos + 1;
                    this.state = State.STRING;
                } else if (ch == '}' && state == State.FIRST_KEY) {
                    close(pos);
                } else {
                    return fail("a key in double quotes" + (state == State.FIRST_KEY ? " or }" : ""));
                }
            } else if (state == State.COLON) {
                if (ch != ':') {
                    return fail(":");
                }
                this.state = State.VALUE;
            } else if (state == State.VALUE || state == State.FIRST_ITEM) {
                if (ch == ']' && state == State.FIRST_ITEM) {
                    close(pos);
                } else {
                    return beginValue(ch, pos);
                }
            } else if (state == State.AFTER_VALUE) {
                boolean inObject = stack.top().equals("{");
                if (ch == ',') {
                    this.state = inObject ? State.KEY : State.VALUE;
                } else if ((ch == '}' && inObject) || (ch == ']' && !inObject)) {
                    close(pos);
                } else {
                    return fail(inObject ? ", or }" : ", or ]");
                }
            } else { // State.END
                return fail("nothing after the closing }");
            }
            return true;
        }

        private boolean beginValue(char ch, int pos) {
            if (stack.size() == 1) { // directly inside the arguments object: a field's value starts here
                field = keyRow;
                valueStart = pos;
                values.set(field, "");
                fields.setText(field, STATUS, "part");
                fields.mark(field, STATUS, "active");
            }
            if (ch == '"') {
                isKey = false;
                state = State.STRING;
            } else if (ch == '{') {
                stack.push("{");
                state = State.FIRST_KEY;
            } else if (ch == '[') {
                stack.push("[");
                state = State.FIRST_ITEM;
            } else if (ch == '-' || isDigit(ch)) {
                numberStart = pos;
                state = ch == '-' ? State.MINUS : ch == '0' ? State.ZERO : State.INTEGER;
            } else if (ch == 't') {
                state = State.LITERAL;
                literal = "rue";
            } else if (ch == 'f') {
                state = State.LITERAL;
                literal = "alse";
            } else if (ch == 'n') {
                state = State.LITERAL;
                literal = "ull";
            } else {
                return fail("a value");
            }
            return true;
        }

        /**
         * Take the next character of a number if it can be one. A number is an optional minus, then 0 or
         * digits that do not start with 0, then optionally a point and digits, then optionally an exponent.
         */
        private boolean number(char ch) {
            State state = this.state;
            boolean digit = isDigit(ch);
            if (state == State.MINUS) {
                if (!digit) {
                    return false;
                }
                this.state = ch == '0' ? State.ZERO : State.INTEGER;
            } else if (state == State.ZERO || state == State.INTEGER || state == State.FRACTION) {
                if (digit && state != State.ZERO) {
                    return true;
                }
                if (ch == '.' && state != State.FRACTION) {
                    this.state = State.POINT;
                } else if (ch == 'e' || ch == 'E') {
                    this.state = State.EXPONENT;
                } else {
                    return false;
                }
            } else if (state == State.POINT) {
                if (!digit) {
                    return false;
                }
                this.state = State.FRACTION;
            } else if (state == State.EXPONENT && (ch == '+' || ch == '-')) {
                this.state = State.EXPONENT_SIGN;
            } else { // after the e, after its sign, or among the exponent's digits
                if (!digit) {
                    return false;
                }
                this.state = State.EXPONENT_DIGITS;
            }
            return true;
        }

        private void endKey(int pos) {
            state = State.COLON;
            if (stack.size() != 1) {
                return;
            }
            String name = text.substring(keyStart, pos);
            keyRow = -1;
            for (int row = 0; row < names.size(); row++) {
                if (names.get(row).equals(name)) {
                    keyRow = row;
                }
            }
            if (keyRow < 0) { // a field nobody announced
                keyRow = fields.addRow(name);
                names.add(name);
                values.add("");
            }
        }

        /** A value is complete; `end` is the position just after its last character. */
        private void endValue(int end) {
            state = State.AFTER_VALUE;
            if (stack.size() == 1) {
                values.set(field, text.substring(valueStart, end));
                fields.setText(field, STATUS, "done");
                fields.mark(field, STATUS, "done");
                fields.set(field, CHARS, end - valueStart);
                field = -1;
            }
        }

        private void close(int pos) {
            stack.pop();
            if (stack.isEmpty()) {
                state = State.END;
            } else {
                endValue(pos + 1);
            }
        }

        private boolean fail(String expected) {
            error = expected;
            return false;
        }
    }

    /**
     * How a stream ended ("complete", "cut off" or "malformed"), the names of the fields, their values
     * ("" for a field that is not complete), and the position of the character that was rejected (-1 if
     * none was).
     */
    public record Parsed(String outcome, List<String> names, List<String> values, int bad) {}

    /** Feed the fragments to a parser and report how it ended. */
    public static Parsed parseStream(List<String> fragments, List<String> names, Tracer t) {
        int width = 1;
        for (String fragment : fragments) {
            width = Math.max(width, fragment.length());
        }
        List<String> columns = new ArrayList<>();
        for (int c = 0; c < width; c++) {
            columns.add(String.valueOf(c + 1));
        }
        TracedGrid stream = t.table("stream", List.of(), columns);
        TracedSymbolStack stack = t.symbolStack("open containers");
        TracedGrid fields = t.table("fields", names, List.of("status", "chars"));
        for (int row = 0; row < names.size(); row++) {
            fields.setText(row, STATUS, "-");
        }
        StreamParser parser = new StreamParser(stack, fields, names);
        boolean warned = false;
        for (int k = 0; k < fragments.size(); k++) {
            String fragment = fragments.get(k);
            int row = stream.addRow("fragment " + (k + 1));
            for (int c = 0; c < fragment.length(); c++) {
                stream.setText(row, c, String.valueOf(fragment.charAt(c)));
            }
            for (int c = 0; c < fragment.length(); c++) {
                char ch = fragment.charAt(c);
                if (!parser.feed(ch)) {
                    stream.mark(row, c, "rejected");
                    int bad = parser.text.length() - 1;
                    if (parser.field >= 0) {
                        fields.setText(parser.field, STATUS, "bad");
                        fields.mark(parser.field, STATUS, "rejected");
                    }
                    t.note("Malformed at character " + (bad + 1) + ": \"" + ch + "\" where the parser expected "
                            + parser.error + ". The call is rejected");
                    return new Parsed("malformed", parser.names, parser.values, bad);
                }
                stream.mark(row, c, "visited");
            }
            int complete = 0;
            for (String value : parser.values) {
                if (!value.isEmpty()) {
                    complete++;
                }
            }
            t.set("complete fields", complete);
            if (parser.field >= 0) {
                fields.set(parser.field, CHARS, parser.text.length() - parser.valueStart);
            }
            if (endedNumber(parser.state) && k + 1 < fragments.size() && !warned) {
                warned = true;
                t.note("The fragment ends with the number " + parser.text.substring(parser.numberStart)
                        + ", but more digits may follow: a number is complete only when the character after it arrives");
            }
        }
        if (parser.state == State.END) {
            t.note("The closing } arrived: every field is complete and the call can run");
            return new Parsed("complete", parser.names, parser.values, -1);
        }
        if (parser.field >= 0) {
            fields.setText(parser.field, STATUS, "cut");
            fields.mark(parser.field, STATUS, "rejected");
        }
        List<String> usable = new ArrayList<>();
        for (int row = 0; row < parser.names.size(); row++) {
            if (!parser.values.get(row).isEmpty()) {
                usable.add(parser.names.get(row));
            }
        }
        String cut = parser.field >= 0
                ? "\"" + parser.names.get(parser.field) + "\" was cut short and must be discarded"
                : "it ends between fields";
        t.note("The stream stopped with " + stack.size() + (stack.size() == 1 ? " container" : " containers")
                + " open: " + cut + ". Complete: " + (usable.isEmpty() ? "nothing" : String.join(", ", usable)));
        return new Parsed("cut off", parser.names, parser.values, -1);
    }

    private static List<String> strings(Json list) {
        List<String> out = new ArrayList<>();
        for (Json item : list.asList()) {
            out.add(item.asString());
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "Read");
        t.legend("active", "Arriving");
        t.legend("done", "Complete");
        t.legend("rejected", "Rejected");
        parseStream(strings(input.get("fragments")), strings(input.get("fields")), t);
    }
}
