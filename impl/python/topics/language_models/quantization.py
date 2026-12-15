"""Weight quantization: store each real weight as a small whole number (a code) with one shared scale and zero point, and see what the rounding costs."""

import math

from algoviz import TracedGrid, TracedPlot, Tracer

FLOAT_BITS = 32  # the size of one weight before quantization


def calibrate(weights: list[float], bits: int) -> tuple[float, int]:
    """The scale (the real distance between neighbouring codes) and the zero point (the code that stands for 0.0).

    The codes 0 to 2^bits - 1 are spread evenly from the smallest weight to the largest. The range
    is stretched to include 0.0 first, so that zero keeps an exact code.
    """
    levels = (1 << bits) - 1
    low = 0.0
    high = 0.0
    for w in weights:
        if w < low:
            low = w
        if w > high:
            high = w
    scale = (high - low) / levels
    if scale == 0.0:
        scale = 1.0  # every weight is 0: any scale will do
    zero_point = math.floor(-low / scale + 0.5)
    return scale, zero_point


def quantize(w: float, scale: float, zero_point: int, bits: int) -> int:
    """The code nearest to the weight, kept inside the range of codes."""
    levels = (1 << bits) - 1
    code = math.floor(w / scale + 0.5) + zero_point
    return max(0, min(levels, code))


def dequantize(code: int, scale: float, zero_point: int) -> float:
    """The real number a code stands for."""
    return (code - zero_point) * scale


def output(weights: list[float], x: list[float]) -> float:
    """A linear model with one output: the weighted sum of the inputs."""
    total = 0.0
    for i in range(len(weights)):
        total += weights[i] * x[i]
    return total


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Sign of the output flipped")
    table = t.grid("weights", input["weights"])
    n = table.cols()
    weights = [table.real_value(0, i) for i in range(n)]
    inputs = input["inputs"]
    widths = input["bits"]
    outputs = t.table("outputs", ["x" + str(j + 1) for j in range(len(inputs))],
                      ["float"] + [str(bits) + "-bit" for bits in widths])
    chart = t.plot("rounding error", [str(bits) + "-bit" for bits in widths], "weight", "absolute error")

    t.set("memory (bits)", FLOAT_BITS * n)
    exact = [output(weights, x) for x in inputs]
    for j in range(len(inputs)):
        outputs.set_real(j, 0, exact[j])

    for k in range(len(widths)):
        bits = widths[k]
        scale, zero_point = calibrate(weights, bits)
        t.set("bits", bits)
        t.set("scale", scale)
        t.set("zero point", zero_point)
        codes = table.add_row(str(bits) + "-bit code")
        values = table.add_row(str(bits) + "-bit value")
        restored = []
        worst = 0.0
        for i in range(n):
            code = quantize(weights[i], scale, zero_point, bits)
            table.set(codes, i, code)
            value = dequantize(code, scale, zero_point)
            table.set_real(values, i, value)
            chart.add(str(bits) + "-bit", i + 1, abs(value - weights[i]))
            restored.append(value)
            worst = max(worst, abs(value - weights[i]))
        t.set("memory (bits)", bits * n)
        t.set("largest error", worst)
        # The same model with the restored weights: how far do its outputs move?
        for j in range(len(inputs)):
            y = output(restored, inputs[j])
            outputs.set_real(j, k + 1, y)
            if (y >= 0.0) != (exact[j] >= 0.0):
                outputs.mark(j, k + 1, "pivot")
