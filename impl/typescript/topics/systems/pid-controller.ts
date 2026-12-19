// A PID controller holding a room at a target temperature. Each tick it reads the thermometer, takes
// the error (target minus reading) and sets the heater to the sum of three terms: proportional to the
// error now, to the error summed over the past (integral), and to how fast the error is changing
// (derivative). The room is a small simulation with lag: the heater warms up gradually, the room follows
// the heater and leaks heat outside, and the thermometer reports the room as it was a few ticks ago.
import type { Tracer } from '#algoviz';

const DELAY = 3; // ticks between the room reaching a temperature and the thermometer reporting it
const HEATER = 0.5; // how far the heater moves toward its setting each tick
const ROOM = 0.2; // how far the room moves toward the heater's temperature plus the outside's, each tick

/** A number to one decimal place. */
function tenths(value: number): string {
  const scaled = Math.trunc(Math.abs(value) * 10.0 + 0.5);
  const sign = value < 0.0 && scaled > 0 ? '-' : '';
  return `${sign}${Math.floor(scaled / 10)}.${scaled % 10}`;
}

interface Input {
  kp: number;
  ki: number;
  kd: number;
  target: number;
  ticks: number;
  cap?: number | null; // the most the heater can give, if it is limited
  cold?: [number, number, number] | null; // [from tick, to tick, outside temperature]: a window left open
}

/** Run the room and the controller for input.ticks ticks. Returns the readings and the heater settings. */
function control(input: Input, t: Tracer): [number[], number[]] {
  const kp = input.kp;
  const ki = input.ki;
  const kd = input.kd;
  const target = input.target;
  const cap = input.cap ?? null;
  const cold = input.cold ?? null;
  const terms = ['output', 'P', ...(ki !== 0 ? ['I'] : []), ...(kd !== 0 ? ['D'] : [])];
  const roomChart = t.plot('room', ['thermometer', 'outside'], 'tick', 'degrees', { steps: ['outside'] });
  roomChart.reference('target', target);
  const chart = t.plot('controller', terms, 'tick', 'heater setting');
  if (cap !== null) {
    chart.reference('heater limit', cap);
  }
  let readings: number[] = new Array<number>(DELAY).fill(0.0); // what the thermometer will report over the next ticks
  let room = 0.0;
  let heater = 0.0;
  let outside = 0.0;
  let integral = 0.0;
  let previous = 0.0;
  let highest = 0.0;
  const measurements: number[] = [];
  const outputs: number[] = [];
  let atLimit = 0; // ticks in a row with the heater at its limit
  let explained = false;
  roomChart.add('outside', 0, outside);
  for (let tick = 0; tick < input.ticks; tick++) {
    const now = cold !== null && cold[0] <= tick && tick < cold[1] ? cold[2] : 0.0;
    if (now !== outside) {
      roomChart.add('outside', tick, outside);
      outside = now;
      roomChart.add('outside', tick, outside);
      t.note(outside < 0.0 ? `A window is opened: outside drops to ${tenths(outside)}` : 'The window is closed again');
    }
    const measured = readings[0];
    const error = target - measured;
    const p = kp * error;
    integral = integral + ki * error;
    const d = tick === 0 ? 0.0 : kd * (error - previous);
    previous = error;
    let output = p + integral + d;
    if (cap !== null && output >= cap) {
      output = cap;
      atLimit += 1;
      if (atLimit === 5 && ki !== 0 && !explained) {
        explained = true;
        t.note(
          `The heater has been at its limit of ${tenths(cap)} for 5 ticks, but the integral term ` +
            'goes on adding up the error: it is winding up',
        );
      }
    } else {
      atLimit = 0;
    }
    if (output < 0.0) {
      output = 0.0;
    }
    heater = heater + HEATER * (output - heater);
    room = room + ROOM * (heater - (room - outside));
    readings = [...readings.slice(1), room];
    measurements.push(measured);
    outputs.push(output);
    roomChart.add('thermometer', tick, measured);
    chart.add('output', tick, output);
    chart.add('P', tick, p);
    if (ki !== 0) {
      chart.add('I', tick, integral);
    }
    if (kd !== 0) {
      chart.add('D', tick, d);
    }
    if (measured > highest) {
      highest = measured;
    }
  }
  roomChart.add('outside', input.ticks - 1, outside);
  t.note(
    `Last reading ${tenths(target - previous)}, an error of ${tenths(previous)}; ` +
      `the highest reading was ${tenths(highest)}, against a target of ${tenths(target)}`,
  );
  return [measurements, outputs];
}

export function run(input: Input, t: Tracer): void {
  control(input, t);
}
