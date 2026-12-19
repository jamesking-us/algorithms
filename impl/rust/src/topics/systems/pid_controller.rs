//! A PID controller holding a room at a target temperature. Each tick it reads the thermometer, takes
//! the error (target minus reading) and sets the heater to the sum of three terms: proportional to the
//! error now, to the error summed over the past (integral), and to how fast the error is changing
//! (derivative). The room is a small simulation with lag: the heater warms up gradually, the room follows
//! the heater and leaks heat outside, and the thermometer reports the room as it was a few ticks ago.

use algoviz::prelude::*;

const DELAY: usize = 3; // ticks between the room reaching a temperature and the thermometer reporting it
const HEATER: f64 = 0.5; // how far the heater moves toward its setting each tick
const ROOM: f64 = 0.2; // how far the room moves toward the heater's temperature plus the outside's, each tick

/// A number to one decimal place.
fn tenths(value: f64) -> String {
    let scaled = (value.abs() * 10.0 + 0.5) as i64;
    let sign = if value < 0.0 && scaled > 0 { "-" } else { "" };
    format!("{sign}{}.{}", scaled / 10, scaled % 10)
}

pub fn run(input: &Json, t: &Tracer) {
    let kp = input["kp"].as_f64();
    let ki = input["ki"].as_f64();
    let kd = input["kd"].as_f64();
    let target = input["target"].as_f64();
    let ticks = input["ticks"].as_i64();
    let cap: Option<f64> = if input.contains("cap") { Some(input["cap"].as_f64()) } else { None }; // the most the heater can give, if it is limited
    let cold = input.contains("cold"); // [from tick, to tick, outside temperature]: a window left open
    let mut terms = vec!["output", "P"];
    if ki != 0.0 {
        terms.push("I");
    }
    if kd != 0.0 {
        terms.push("D");
    }
    let room_chart = t.plot_with(
        "room",
        &["thermometer", "outside"],
        "tick",
        "degrees",
        &PlotOptions { steps: &["outside"], ..Default::default() },
    );
    room_chart.reference("target", target);
    let chart = t.plot("controller", &terms, "tick", "heater setting");
    if let Some(cap) = cap {
        chart.reference("heater limit", cap);
    }
    let mut readings = vec![0.0; DELAY]; // what the thermometer will report over the next ticks
    let mut room = 0.0;
    let mut heater = 0.0;
    let mut outside = 0.0;
    let mut integral = 0.0;
    let mut previous = 0.0;
    let mut highest = 0.0;
    let mut at_limit = 0; // ticks in a row with the heater at its limit
    let mut explained = false;
    room_chart.add("outside", 0, outside);
    for tick in 0..ticks {
        let mut now = 0.0;
        if cold && input["cold"][0].as_i64() <= tick && tick < input["cold"][1].as_i64() {
            now = input["cold"][2].as_f64();
        }
        if now != outside {
            room_chart.add("outside", tick, outside);
            outside = now;
            room_chart.add("outside", tick, outside);
            t.note(if outside < 0.0 {
                format!("A window is opened: outside drops to {}", tenths(outside))
            } else {
                "The window is closed again".to_string()
            });
        }
        let measured = readings[0];
        let error = target - measured;
        let p = kp * error;
        integral += ki * error;
        let d = if tick == 0 { 0.0 } else { kd * (error - previous) };
        previous = error;
        let mut output = p + integral + d;
        match cap {
            Some(cap) if output >= cap => {
                output = cap;
                at_limit += 1;
                if at_limit == 5 && ki != 0.0 && !explained {
                    explained = true;
                    t.note(format!(
                        "The heater has been at its limit of {} for 5 ticks, but the integral term goes on adding up the error: it is winding up",
                        tenths(cap)
                    ));
                }
            }
            _ => at_limit = 0,
        }
        if output < 0.0 {
            output = 0.0;
        }
        heater += HEATER * (output - heater);
        room += ROOM * (heater - (room - outside));
        readings.remove(0);
        readings.push(room);
        room_chart.add("thermometer", tick, measured);
        chart.add("output", tick, output);
        chart.add("P", tick, p);
        if ki != 0.0 {
            chart.add("I", tick, integral);
        }
        if kd != 0.0 {
            chart.add("D", tick, d);
        }
        if measured > highest {
            highest = measured;
        }
    }
    room_chart.add("outside", ticks - 1, outside);
    t.note(format!(
        "Last reading {}, an error of {}; the highest reading was {}, against a target of {}",
        tenths(target - previous),
        tenths(previous),
        tenths(highest),
        tenths(target)
    ));
}
