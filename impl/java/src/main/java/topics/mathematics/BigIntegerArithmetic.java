// Big integer arithmetic: add and multiply numbers of any length, one decimal digit at a time, carrying as on paper.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class BigIntegerArithmetic {
    private BigIntegerArithmetic() {}

    private static final int CARRY = 0, ADDEND_X = 1, ADDEND_Y = 2, SUM = 3; // the rows of the addition table
    private static final int FACTOR_X = 0, FACTOR_Y = 1, PRODUCT = 2; // the rows of the multiplication table

    private static String quoted(List<String> items) {
        List<String> out = new ArrayList<>();
        for (String item : items) {
            out.add("\"" + item + "\"");
        }
        return "[" + String.join(", ", out) + "]";
    }

    /**
     * A table with a column for each decimal place, the units on the right. The column headed k is worth 10^k.
     * numbers[r] fills row r, written from the right; the other rows start blank.
     */
    public static TracedGrid digitTable(List<String> rows, List<String> numbers, int width, Tracer t) {
        List<String> values = new ArrayList<>();
        for (int r = 0; r < rows.size(); r++) {
            String number = r < numbers.size() ? numbers.get(r) : "";
            int blank = width - number.length();
            List<String> row = new ArrayList<>();
            for (int c = 0; c < width; c++) {
                row.add(c < blank ? "null" : String.valueOf(number.charAt(c - blank) - '0'));
            }
            values.add("[" + String.join(", ", row) + "]");
        }
        List<String> places = new ArrayList<>();
        for (int k = width - 1; k >= 0; k--) {
            places.add(String.valueOf(k));
        }
        return t.grid("digits", Json.parse("{\"values\": [" + String.join(", ", values) + "], \"row_labels\": "
                + quoted(rows) + ", \"col_labels\": " + quoted(places) + "}"));
    }

    /** The number in a row of the table, without leading zeros or blanks. */
    public static String readRow(TracedGrid digits, int row) {
        StringBuilder text = new StringBuilder();
        for (int c = 0; c < digits.cols(); c++) {
            if (text.length() > 0 || digits.value(row, c) != 0) {
                text.append((char) ('0' + digits.value(row, c)));
            }
        }
        return text.length() > 0 ? text.toString() : "0";
    }

    /** Return x + y. Both are strings of decimal digits. */
    public static String add(String x, String y, Tracer t) {
        int width = Math.max(x.length(), y.length()) + 1; // one more place for a final carry
        TracedGrid digits = digitTable(List.of("carry", "x", "y", "x + y"), List.of("", x, y), width, t);
        int carry = 0;
        for (int k = 0; k < width - 1; k++) { // place k, from the units up; its column is width - 1 - k
            int column = width - 1 - k;
            int total = carry;
            if (k < x.length()) {
                total += digits.get(ADDEND_X, column);
            }
            if (k < y.length()) {
                total += digits.get(ADDEND_Y, column);
            }
            digits.set(SUM, column, total % 10);
            carry = total / 10; // at most 9 + 9 + 1 = 19, so the carry is 0 or 1
            if (carry > 0) {
                digits.set(CARRY, column - 1, carry); // written above the next place, as on paper
            }
        }
        if (carry > 0) {
            digits.set(SUM, 0, carry);
        }
        return readRow(digits, SUM);
    }

    /** Return x × y by long multiplication: each digit of y times all of x, added into the product at its place. */
    public static String multiply(String x, String y, Tracer t) {
        int m = x.length(), n = y.length();
        int width = m + n; // a product of an m-digit and an n-digit number has at most m + n digits
        TracedGrid digits = digitTable(List.of("x", "y", "x × y"), List.of(x, y), width, t);
        for (int j = 0; j < n; j++) { // digit j of y, from the units up
            digits.mark(FACTOR_Y, width - 1 - j, "active");
            int multiplier = digits.get(FACTOR_Y, width - 1 - j);
            int carry = 0;
            for (int i = 0; i < m; i++) { // digit i of x times digit j of y belongs at place i + j
                int column = width - 1 - (i + j);
                int digit = digits.get(FACTOR_X, width - 1 - i);
                int current = digits.get(PRODUCT, column);
                int total = current + digit * multiplier + carry; // at most 9 + 81 + 9 = 99
                digits.set(PRODUCT, column, total % 10);
                carry = total / 10;
                t.set("carry", carry);
            }
            digits.set(PRODUCT, width - 1 - (j + m), carry); // place j + m has not been written yet: no addition needed
            digits.mark(FACTOR_Y, width - 1 - j, "idle");
        }
        t.set("carry", null);
        return readRow(digits, PRODUCT);
    }

    public static void run(Json input, Tracer t) {
        String x = input.get("x").asString();
        String y = input.get("y").asString();
        if (input.get("operation").asString().equals("add")) {
            String result = add(x, y, t);
            t.note(x + " + " + y + " = " + result);
        } else {
            String result = multiply(x, y, t);
            t.note(x + " × " + y + " = " + result);
        }
    }
}
