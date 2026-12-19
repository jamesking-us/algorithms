//! Tomasulo's algorithm: instructions are issued in program order into reservation stations, and each
//! starts executing as soon as its operands are ready, whatever came before it. A station waiting for an
//! operand records which station will produce it (a tag) instead of a register name, and the register
//! status table says which station will write each register: this renaming removes the false
//! write-after-read and write-after-write hazards, so only true data dependences make an instruction wait.
//! Finished results are broadcast on a common data bus, one a cycle, to every station and register waiting
//! for that tag.

use std::collections::BTreeSet;

use algoviz::prelude::*;

// columns of the instructions table
const ISSUE: usize = 0;
const EXECUTE: usize = 1;
const WRITE: usize = 2;
// columns of the stations table
const OP: usize = 0;
const VJ: usize = 1;
const VK: usize = 2;
const QJ: usize = 3;
const QK: usize = 4;
const LEFT: usize = 5;
// rows of the registers table
const VALUE: usize = 0;
const WAITING: usize = 1;
const REGISTERS: usize = 8;

/// Cycles of execution.
fn latency(op: &str) -> i64 {
    if op == "ADD" || op == "SUB" {
        return 2;
    }
    if op == "MUL" { 4 } else { 8 }
}

fn compute(op: &str, a: i64, b: i64) -> i64 {
    if op == "ADD" {
        return a + b;
    }
    if op == "SUB" {
        return a - b;
    }
    if op == "MUL" {
        return a * b;
    }
    if b == 0 {
        return 0; // this toy machine defines x / 0 as 0
    }
    a / b // division truncates toward zero
}

struct Instruction {
    op: String,
    dest: usize, // register numbers
    left: usize,
    right: usize,
}

/// A reservation station: the instruction it holds, and for each operand a value or the tag of the station
/// that will produce it.
struct Station {
    name: String,
    adds: bool, // ADD and SUB go to add stations, MUL and DIV to multiply stations
    busy: bool,
    instruction: usize,
    op: String,
    source_j: usize, // the registers it reads, to explain renaming
    source_k: usize,
    vj: i64,
    vk: i64,
    qj: String, // empty when the value is present
    qk: String,
    ready_at: i64, // the cycle its last operand arrived; it may start the cycle after
    started: i64,  // 0 until execution starts
    left: i64,
    finished: i64, // the cycle execution finished, 0 until then
    result: i64,
}

impl Station {
    fn new(name: String, adds: bool) -> Station {
        Station {
            name,
            adds,
            busy: false,
            instruction: 0,
            op: String::new(),
            source_j: 0,
            source_k: 0,
            vj: 0,
            vk: 0,
            qj: String::new(),
            qk: String::new(),
            ready_at: 0,
            started: 0,
            left: 0,
            finished: 0,
            result: 0,
        }
    }
}

struct Machine {
    t: Tracer,
    program: Vec<Instruction>,
    instructions: TracedGrid,
    stations: Vec<Station>,
    table: TracedGrid,
    registers: TracedGrid,
    value: Vec<i64>,
    status: Vec<String>, // the tag of the station that will write each register
    issued: usize,
    written: usize,
    explained: BTreeSet<String>,
    broadcasting: bool, // the common data bus variable is showing a result
}

fn labels(program: &[Instruction]) -> Vec<String> {
    program
        .iter()
        .enumerate()
        .map(|(i, ins)| format!("{} {} F{},F{},F{}", i + 1, ins.op, ins.dest, ins.left, ins.right))
        .collect()
}

fn make_stations(adders: usize, multipliers: usize) -> Vec<Station> {
    let mut stations = Vec::new();
    for k in 0..adders {
        stations.push(Station::new(format!("Add{}", k + 1), true));
    }
    for k in 0..multipliers {
        stations.push(Station::new(format!("Mult{}", k + 1), false));
    }
    stations
}

fn register_names() -> Vec<String> {
    (0..REGISTERS).map(|r| format!("F{r}")).collect()
}

impl Machine {
    fn new(program: Vec<Instruction>, values: &[i64], adders: usize, multipliers: usize, t: &Tracer) -> Machine {
        let instructions = t.table("instructions", &labels(&program), &["issue", "execute", "write"]);
        let stations = make_stations(adders, multipliers);
        let names: Vec<&str> = stations.iter().map(|s| s.name.as_str()).collect();
        let table = t.table("stations", &names, &["op", "Vj", "Vk", "Qj", "Qk", "left"]);
        let mut registers = t.table("registers", &["value", "waiting for"], &register_names());
        for r in 0..REGISTERS {
            registers.set(VALUE, r, values[r]);
        }
        Machine {
            t: t.clone(),
            program,
            instructions,
            stations,
            table,
            registers,
            value: values.to_vec(),
            status: vec![String::new(); REGISTERS],
            issued: 0,
            written: 0,
            explained: BTreeSet::new(),
            broadcasting: false,
        }
    }

    /// Cycle until every instruction has written its result. Returns the number of cycles.
    fn run(&mut self) -> i64 {
        let mut cycle = 0;
        while self.written < self.program.len() {
            cycle += 1;
            self.t.set("cycle", cycle);
            self.write_result(cycle);
            self.execute(cycle);
            self.issue(cycle);
        }
        cycle
    }

    fn explain(&mut self, key: &str, text: &str) {
        if self.explained.insert(key.to_string()) {
            self.t.note(text);
        }
    }

    /// The oldest finished instruction broadcasts its result on the common data bus.
    fn write_result(&mut self, cycle: i64) {
        let mut best: Option<usize> = None;
        for k in 0..self.stations.len() {
            let s = &self.stations[k];
            if s.busy
                && s.finished > 0
                && s.finished < cycle
                && best.is_none_or(|b| s.instruction < self.stations[b].instruction)
            {
                best = Some(k);
            }
        }
        let Some(best) = best else {
            if self.broadcasting {
                self.broadcasting = false;
                self.t.set("common data bus", Json::Null);
            }
            return;
        };
        let (name, result, instruction) = {
            let done = &self.stations[best];
            (done.name.clone(), done.result, done.instruction)
        };
        self.instructions.set(instruction, WRITE, cycle);
        self.instructions.mark(instruction, WRITE, "done");
        self.broadcasting = true;
        self.t.set("common data bus", format!("{name} = {result}"));
        for k in 0..self.stations.len() {
            let s = &mut self.stations[k];
            if s.busy && s.qj == name {
                s.vj = result;
                s.qj.clear();
                s.ready_at = cycle;
                self.table.clear(k, QJ);
                self.table.set(k, VJ, result);
            }
            if s.busy && s.qk == name {
                s.vk = result;
                s.qk.clear();
                s.ready_at = cycle;
                self.table.clear(k, QK);
                self.table.set(k, VK, result);
            }
        }
        let target = self.program[instruction].dest;
        if self.status[target] == name {
            self.status[target].clear();
            self.value[target] = result;
            self.registers.set(VALUE, target, result);
            self.registers.clear(WAITING, target);
        } else {
            let f = format!("F{target}");
            self.explain(
                "waw",
                &format!(
                    "A later instruction has taken over {f} since {name} issued, so this result goes only to the stations waiting for {name}, never into {f}: the write-after-write hazard is gone"
                ),
            );
        }
        for column in 0..6 {
            self.table.clear(best, column);
        }
        self.table.mark(best, OP, "idle");
        self.stations[best].busy = false;
        self.written += 1;
    }

    /// Every station whose operands are all present counts down its latency.
    fn execute(&mut self, cycle: i64) {
        for k in 0..self.stations.len() {
            let s = &mut self.stations[k];
            if !s.busy || s.finished > 0 || !s.qj.is_empty() || !s.qk.is_empty() || s.ready_at >= cycle {
                continue;
            }
            if s.started == 0 {
                s.started = cycle;
                s.left = latency(&s.op);
                self.instructions.set_text(s.instruction, EXECUTE, &format!("{cycle}-"));
                self.instructions.mark(s.instruction, EXECUTE, "active");
                self.table.mark(k, OP, "active");
            }
            s.left -= 1;
            self.table.set(k, LEFT, s.left);
            if s.left == 0 {
                s.finished = cycle;
                s.result = compute(&s.op, s.vj, s.vk);
                self.instructions.set_text(s.instruction, EXECUTE, &format!("{}-{cycle}", s.started));
                self.instructions.mark(s.instruction, EXECUTE, "idle");
                self.table.mark(k, OP, "target");
            }
        }
    }

    /// The next instruction in program order goes to a free station of its kind, if there is one.
    fn issue(&mut self, cycle: i64) {
        if self.issued == self.program.len() {
            return;
        }
        let (op, d, left, right) = {
            let ins = &self.program[self.issued];
            (ins.op.clone(), ins.dest, ins.left, ins.right)
        };
        let adds = op == "ADD" || op == "SUB";
        let free = self.stations.iter().position(|s| s.adds == adds && !s.busy);
        let number = (self.issued + 1).to_string();
        let Some(free) = free else {
            self.explain(
                "stall",
                &format!(
                    "No {} station is free: instruction {number} cannot issue, and the ones behind it wait too, since issue is in order",
                    if adds { "add" } else { "multiply" }
                ),
            );
            return;
        };
        let f = format!("F{d}");
        for k in 0..self.stations.len() {
            // does a waiting instruction still need the old value of dest?
            let other = &self.stations[k];
            if other.busy && other.started == 0 && (other.source_j == d || other.source_k == d) {
                let tag = if other.source_j == d { &other.qj } else { &other.qk };
                let held = if tag.is_empty() { format!("the value of {f}") } else { format!("the tag {tag}") };
                let text = format!(
                    "{} has not started and reads {f}, which instruction {number} is about to overwrite. It already holds {held}, so the overwrite may go ahead: the write-after-read hazard is gone",
                    other.name
                );
                self.explain("war", &text);
            }
        }
        let s = &mut self.stations[free];
        s.busy = true;
        s.instruction = self.issued;
        s.op = op.clone();
        s.source_j = left;
        s.source_k = right;
        s.started = 0;
        s.finished = 0;
        s.ready_at = cycle;
        self.instructions.set(self.issued, ISSUE, cycle);
        self.table.set_text(free, OP, &format!("{number} {op}"));
        self.table.mark(free, OP, "frontier");
        if !self.status[left].is_empty() {
            s.qj = self.status[left].clone();
            self.table.set_text(free, QJ, &s.qj);
        } else {
            s.qj.clear();
            s.vj = self.registers.get(VALUE, left);
            self.table.set(free, VJ, s.vj);
        }
        if !self.status[right].is_empty() {
            s.qk = self.status[right].clone();
            self.table.set_text(free, QK, &s.qk);
        } else {
            s.qk.clear();
            s.vk = self.registers.get(VALUE, right);
            self.table.set(free, VK, s.vk);
        }
        self.status[d] = s.name.clone();
        self.registers.set_text(WAITING, d, &s.name);
        self.issued += 1;
    }
}

/// The number after the register name's first letter, as C's atoi reads it.
fn register_number(name: &Json) -> usize {
    let digits: String = name.as_str()[1..].chars().take_while(|c| c.is_ascii_digit()).collect();
    digits.parse().unwrap_or(0)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Waiting for an operand");
    t.legend("active", "Executing");
    t.legend("target", "Result waiting for the bus");
    t.legend("done", "Result written");
    let mut program = Vec::new();
    let mut serial = 0;
    for op in input["program"].as_array() {
        program.push(Instruction {
            op: op[0].as_str().to_string(),
            dest: register_number(&op[1]),
            left: register_number(&op[2]),
            right: register_number(&op[3]),
        });
        serial += latency(op[0].as_str()) + 2;
    }
    let count = program.len();
    let mut machine = Machine::new(
        program,
        &input["registers"].as_i64_vec(),
        input["adders"].as_usize(),
        input["multipliers"].as_usize(),
        t,
    );
    let cycles = machine.run();
    t.note(format!(
        "{count} instructions in {cycles} cycles; one at a time, issue, execute and write would take {serial}"
    ));
}
