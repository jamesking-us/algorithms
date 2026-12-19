"""A PID controller holding a room at a target temperature. Each tick it reads the thermometer, takes
the error (target minus reading) and sets the heater to the sum of three terms: proportional to the
error now, to the error summed over the past (integral), and to how fast the error is changing
(derivative). The room is a small simulation with lag: the heater warms up gradually, the room follows
the heater and leaks heat outside, and the thermometer reports the room as it was a few ticks ago."""

from algoviz import Tracer

DELAY = 3  # ticks between the room reaching a temperature and the thermometer reporting it
HEATER = 0.5  # how far the heater moves toward its setting each tick
ROOM = 0.2  # how far the room moves toward the heater's temperature plus the outside's, each tick


def tenths(value: float) -> str:
    """A number to one decimal place."""
    scaled = int(abs(value) * 10.0 + 0.5)
    sign = "-" if value < 0.0 and scaled > 0 else ""
    return f"{sign}{scaled // 10}.{scaled % 10}"


def control(input: dict, t: Tracer) -> tuple[list[float], list[float]]:
    """Run the room and the controller for input["ticks"] ticks. Returns the readings and the heater settings."""
    kp, ki, kd = input["kp"], input["ki"], input["kd"]
    target = input["target"]
    cap = input.get("cap")  # the most the heater can give, if it is limited
    cold = input.get("cold")  # [from tick, to tick, outside temperature]: a window left open
    terms = ["output", "P"] + (["I"] if ki != 0 else []) + (["D"] if kd != 0 else [])
    room_chart = t.plot("room", ["thermometer", "outside"], "tick", "degrees", steps=["outside"])
    room_chart.reference("target", target)
    chart = t.plot("controller", terms, "tick", "heater setting")
    if cap is not None:
        chart.reference("heater limit", cap)
    readings = [0.0] * DELAY  # what the thermometer will report over the next ticks
    room = 0.0
    heater = 0.0
    outside = 0.0
    integral = 0.0
    previous = 0.0
    highest = 0.0
    measurements: list[float] = []
    outputs: list[float] = []
    at_limit = 0  # ticks in a row with the heater at its limit
    explained = False
    room_chart.add("outside", 0, outside)
    for tick in range(input["ticks"]):
        now = cold[2] if cold is not None and cold[0] <= tick < cold[1] else 0.0
        if now != outside:
            room_chart.add("outside", tick, outside)
            outside = now
            room_chart.add("outside", tick, outside)
            t.note(f"A window is opened: outside drops to {tenths(outside)}" if outside < 0.0
                   else "The window is closed again")
        measured = readings[0]
        error = target - measured
        p = kp * error
        integral = integral + ki * error
        d = 0.0 if tick == 0 else kd * (error - previous)
        previous = error
        output = p + integral + d
        if cap is not None and output >= cap:
            output = cap
            at_limit += 1
            if at_limit == 5 and ki != 0 and not explained:
                explained = True
                t.note(f"The heater has been at its limit of {tenths(cap)} for 5 ticks, but the integral term "
                       f"goes on adding up the error: it is winding up")
        else:
            at_limit = 0
        if output < 0.0:
            output = 0.0
        heater = heater + HEATER * (output - heater)
        room = room + ROOM * (heater - (room - outside))
        readings = readings[1:] + [room]
        measurements.append(measured)
        outputs.append(output)
        room_chart.add("thermometer", tick, measured)
        chart.add("output", tick, output)
        chart.add("P", tick, p)
        if ki != 0:
            chart.add("I", tick, integral)
        if kd != 0:
            chart.add("D", tick, d)
        if measured > highest:
            highest = measured
    room_chart.add("outside", input["ticks"] - 1, outside)
    t.note(f"Last reading {tenths(target - previous)}, an error of {tenths(previous)}; "
           f"the highest reading was {tenths(highest)}, against a target of {tenths(target)}")
    return measurements, outputs


def run(input: dict, t: Tracer) -> None:
    control(input, t)
