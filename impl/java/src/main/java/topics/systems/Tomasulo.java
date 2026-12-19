// Tomasulo's algorithm: instructions are issued in program order into reservation stations, and each
// starts executing as soon as its operands are ready, whatever came before it. A station waiting for an
// operand records which station will produce it (a tag) instead of a register name, and the register
// status table says which station will write each register: this renaming removes the false
// write-after-read and write-after-write hazards, so only true data dependences make an instruction wait.
// Finished results are broadcast on a common data bus, one a cycle, to every station and register waiting
// for that tag.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

public final class Tomasulo {
    private static final int ISSUE = 0, EXECUTE = 1, WRITE = 2; // columns of the instructions table
    private static final int OP = 0, VJ = 1, VK = 2, QJ = 3, QK = 4, LEFT = 5; // columns of the stations table
    private static final int VALUE = 0, WAITING = 1; // rows of the registers table
    private static final int REGISTERS = 8;

    /** Cycles of execution. */
    public static int latency(String op) {
        switch (op) {
            case "ADD":
            case "SUB":
                return 2;
            case "MUL":
                return 4;
            default:
                return 8;
        }
    }

    public static int compute(String op, int a, int b) {
        switch (op) {
            case "ADD":
                return a + b;
            case "SUB":
                return a - b;
            case "MUL":
                return a * b;
            default:
                return b == 0 ? 0 : a / b; // this toy machine defines x / 0 as 0; division truncates toward zero
        }
    }

    private record Instruction(String op, int dest, int left, int right) {}

    /** A reservation station: the instruction it holds, and for each operand a value or the tag of its producer. */
    private static final class Station {
        final String name;
        final boolean adds; // ADD and SUB go to add stations, MUL and DIV to multiply stations
        boolean busy;
        int instruction = -1;
        String op = "";
        int sourceJ, sourceK; // the registers it reads, to explain renaming
        int vj, vk;
        String qj = "", qk = ""; // "" when the value is present
        int readyAt; // the cycle its last operand arrived; it may start the cycle after
        int started; // 0 until execution starts
        int left;
        int finished; // the cycle execution finished, 0 until then
        int result;

        Station(String name, boolean adds) {
            this.name = name;
            this.adds = adds;
        }
    }

    private final Tracer t;
    private final List<Instruction> program;
    private final TracedGrid instructions;
    private final List<Station> stations = new ArrayList<>();
    private final TracedGrid table;
    private final TracedGrid registers;
    private final int[] value;
    private final String[] status = new String[REGISTERS]; // the tag of the station that will write each register
    private final Set<String> explained = new HashSet<>();
    private int issued;
    private boolean broadcasting; // the common data bus variable is showing a result
    private int written;

    private Tomasulo(List<Instruction> program, int[] values, int adders, int multipliers, Tracer t) {
        this.t = t;
        this.program = program;
        List<String> labels = new ArrayList<>();
        for (int i = 0; i < program.size(); i++) {
            Instruction in = program.get(i);
            labels.add((i + 1) + " " + in.op() + " F" + in.dest() + ",F" + in.left() + ",F" + in.right());
        }
        instructions = t.table("instructions", labels, List.of("issue", "execute", "write"));
        for (int k = 0; k < adders; k++) {
            stations.add(new Station("Add" + (k + 1), true));
        }
        for (int k = 0; k < multipliers; k++) {
            stations.add(new Station("Mult" + (k + 1), false));
        }
        List<String> names = new ArrayList<>();
        for (Station s : stations) {
            names.add(s.name);
        }
        table = t.table("stations", names, List.of("op", "Vj", "Vk", "Qj", "Qk", "left"));
        List<String> columns = new ArrayList<>();
        for (int r = 0; r < REGISTERS; r++) {
            columns.add("F" + r);
        }
        registers = t.table("registers", List.of("value", "waiting for"), columns);
        value = values.clone();
        Arrays.fill(status, "");
        for (int r = 0; r < REGISTERS; r++) {
            registers.set(VALUE, r, values[r]);
        }
    }

    private void explain(String key, String text) {
        if (explained.add(key)) {
            t.note(text);
        }
    }

    /** The oldest finished instruction broadcasts its result on the common data bus. */
    private void writeResult(int cycle) {
        int best = -1;
        for (int k = 0; k < stations.size(); k++) {
            Station s = stations.get(k);
            if (s.busy && s.finished > 0 && s.finished < cycle
                    && (best < 0 || s.instruction < stations.get(best).instruction)) {
                best = k;
            }
        }
        if (best < 0) {
            if (broadcasting) {
                broadcasting = false;
                t.set("common data bus", null);
            }
            return;
        }
        Station done = stations.get(best);
        instructions.set(done.instruction, WRITE, cycle);
        instructions.mark(done.instruction, WRITE, "done");
        broadcasting = true;
        t.set("common data bus", done.name + " = " + done.result);
        for (int k = 0; k < stations.size(); k++) {
            Station s = stations.get(k);
            if (s.busy && s.qj.equals(done.name)) {
                s.vj = done.result;
                s.qj = "";
                s.readyAt = cycle;
                table.clear(k, QJ);
                table.set(k, VJ, done.result);
            }
            if (s.busy && s.qk.equals(done.name)) {
                s.vk = done.result;
                s.qk = "";
                s.readyAt = cycle;
                table.clear(k, QK);
                table.set(k, VK, done.result);
            }
        }
        int target = program.get(done.instruction).dest();
        if (status[target].equals(done.name)) {
            status[target] = "";
            value[target] = done.result;
            registers.set(VALUE, target, done.result);
            registers.clear(WAITING, target);
        } else {
            explain("waw", "A later instruction has taken over F" + target + " since " + done.name + " issued, so this "
                    + "result goes only to the stations waiting for " + done.name + ", never into F" + target
                    + ": the write-after-write hazard is gone");
        }
        for (int column = 0; column < 6; column++) {
            table.clear(best, column);
        }
        table.mark(best, OP, "idle");
        done.busy = false;
        written++;
    }

    /** Every station whose operands are all present counts down its latency. */
    private void execute(int cycle) {
        for (int k = 0; k < stations.size(); k++) {
            Station s = stations.get(k);
            if (!s.busy || s.finished > 0 || !s.qj.isEmpty() || !s.qk.isEmpty() || s.readyAt >= cycle) {
                continue;
            }
            if (s.started == 0) {
                s.started = cycle;
                s.left = latency(s.op);
                instructions.setText(s.instruction, EXECUTE, cycle + "-");
                instructions.mark(s.instruction, EXECUTE, "active");
                table.mark(k, OP, "active");
            }
            s.left--;
            table.set(k, LEFT, s.left);
            if (s.left == 0) {
                s.finished = cycle;
                s.result = compute(s.op, s.vj, s.vk);
                instructions.setText(s.instruction, EXECUTE, s.started + "-" + cycle);
                instructions.mark(s.instruction, EXECUTE, "idle");
                table.mark(k, OP, "target");
            }
        }
    }

    /** The next instruction in program order goes to a free station of its kind, if there is one. */
    private void issue(int cycle) {
        if (issued == program.size()) {
            return;
        }
        Instruction next = program.get(issued);
        boolean adds = next.op().equals("ADD") || next.op().equals("SUB");
        int free = -1;
        for (int k = 0; k < stations.size(); k++) {
            if (stations.get(k).adds == adds && !stations.get(k).busy) {
                free = k;
                break;
            }
        }
        if (free < 0) {
            explain("stall", "No " + (adds ? "add" : "multiply") + " station is free: instruction " + (issued + 1)
                    + " cannot issue, and the ones behind it wait too, since issue is in order");
            return;
        }
        int d = next.dest();
        for (Station other : stations) { // does a waiting instruction still need the old value of dest?
            if (other.busy && other.started == 0 && (other.sourceJ == d || other.sourceK == d)) {
                String tag = other.sourceJ == d ? other.qj : other.qk;
                String held = tag.isEmpty() ? "the value of F" + d : "the tag " + tag;
                explain("war", other.name + " has not started and reads F" + d + ", which instruction " + (issued + 1)
                        + " is about to overwrite. It already holds " + held
                        + ", so the overwrite may go ahead: the write-after-read hazard is gone");
            }
        }
        Station s = stations.get(free);
        s.busy = true;
        s.instruction = issued;
        s.op = next.op();
        s.sourceJ = next.left();
        s.sourceK = next.right();
        s.started = 0;
        s.finished = 0;
        s.readyAt = cycle;
        instructions.set(issued, ISSUE, cycle);
        table.setText(free, OP, (issued + 1) + " " + next.op());
        table.mark(free, OP, "frontier");
        if (!status[next.left()].isEmpty()) {
            s.qj = status[next.left()];
            table.setText(free, QJ, s.qj);
        } else {
            s.qj = "";
            s.vj = registers.get(VALUE, next.left());
            table.set(free, VJ, s.vj);
        }
        if (!status[next.right()].isEmpty()) {
            s.qk = status[next.right()];
            table.setText(free, QK, s.qk);
        } else {
            s.qk = "";
            s.vk = registers.get(VALUE, next.right());
            table.set(free, VK, s.vk);
        }
        status[d] = s.name;
        registers.setText(WAITING, d, s.name);
        issued++;
    }

    /** Cycle until every instruction has written its result. Returns the number of cycles. */
    private int runAll() {
        int cycle = 0;
        while (written < program.size()) {
            cycle++;
            t.set("cycle", cycle);
            writeResult(cycle);
            execute(cycle);
            issue(cycle);
        }
        return cycle;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Waiting for an operand");
        t.legend("active", "Executing");
        t.legend("target", "Result waiting for the bus");
        t.legend("done", "Result written");
        List<Instruction> program = new ArrayList<>();
        int serial = 0;
        for (Json op : input.get("program").asList()) {
            String name = op.get(0).asString();
            program.add(new Instruction(name, Integer.parseInt(op.get(1).asString().substring(1)),
                    Integer.parseInt(op.get(2).asString().substring(1)), Integer.parseInt(op.get(3).asString().substring(1))));
            serial += latency(name) + 2;
        }
        Tomasulo machine = new Tomasulo(program, input.get("registers").asIntArray(), input.get("adders").asInt(),
                input.get("multipliers").asInt(), t);
        int cycles = machine.runAll();
        t.note(program.size() + " instructions in " + cycles + " cycles; one at a time, issue, execute and write would take "
                + serial);
    }
}
