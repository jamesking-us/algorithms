// Weight quantization: store each real weight as a small whole number (a code) with one shared scale and zero
// point, and see what the rounding costs.
import type { GridSpec, Tracer } from '#algoviz';

const FLOAT_BITS = 32; // the size of one weight before quantization

/** The scale (the real distance between neighbouring codes) and the zero point (the code that stands for 0.0).
 *
 * The codes 0 to 2^bits - 1 are spread evenly from the smallest weight to the largest. The range
 * is stretched to include 0.0 first, so that zero keeps an exact code. */
function calibrate(weights: number[], bits: number): [number, number] {
  const levels = 2 ** bits - 1;
  let low = 0.0;
  let high = 0.0;
  for (const w of weights) {
    if (w < low) {
      low = w;
    }
    if (w > high) {
      high = w;
    }
  }
  let scale = (high - low) / levels;
  if (scale === 0.0) {
    scale = 1.0; // every weight is 0: any scale will do
  }
  const zeroPoint = Math.floor(-low / scale + 0.5);
  return [scale, zeroPoint];
}

/** The code nearest to the weight, kept inside the range of codes. */
function quantize(w: number, scale: number, zeroPoint: number, bits: number): number {
  const levels = 2 ** bits - 1;
  const code = Math.floor(w / scale + 0.5) + zeroPoint;
  return Math.max(0, Math.min(levels, code));
}

/** The real number a code stands for. */
function dequantize(code: number, scale: number, zeroPoint: number): number {
  return (code - zeroPoint) * scale;
}

/** A linear model with one output: the weighted sum of the inputs. */
function output(weights: number[], x: number[]): number {
  let total = 0.0;
  for (let i = 0; i < weights.length; i++) {
    total += weights[i] * x[i];
  }
  return total;
}

interface Input {
  weights: GridSpec;
  inputs: number[][];
  bits: number[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('pivot', 'Sign of the output flipped');
  const table = t.grid('weights', input.weights);
  const n = table.cols();
  const weights = Array.from({ length: n }, (_, i) => table.realValue(0, i));
  const inputs = input.inputs;
  const widths = input.bits;
  const outputs = t.table(
    'outputs',
    inputs.map((_, j) => 'x' + String(j + 1)),
    ['float', ...widths.map((bits) => String(bits) + '-bit')],
  );
  const chart = t.plot('rounding error', widths.map((bits) => String(bits) + '-bit'), 'weight', 'absolute error');

  t.set('memory (bits)', FLOAT_BITS * n);
  const exact = inputs.map((x) => output(weights, x));
  for (let j = 0; j < inputs.length; j++) {
    outputs.setReal(j, 0, exact[j]);
  }

  for (let k = 0; k < widths.length; k++) {
    const bits = widths[k];
    const [scale, zeroPoint] = calibrate(weights, bits);
    t.set('bits', bits);
    t.set('scale', scale);
    t.set('zero point', zeroPoint);
    const codes = table.addRow(String(bits) + '-bit code');
    const values = table.addRow(String(bits) + '-bit value');
    const restored: number[] = [];
    let worst = 0.0;
    for (let i = 0; i < n; i++) {
      const code = quantize(weights[i], scale, zeroPoint, bits);
      table.set(codes, i, code);
      const value = dequantize(code, scale, zeroPoint);
      table.setReal(values, i, value);
      chart.add(String(bits) + '-bit', i + 1, Math.abs(value - weights[i]));
      restored.push(value);
      worst = Math.max(worst, Math.abs(value - weights[i]));
    }
    t.set('memory (bits)', bits * n);
    t.set('largest error', worst);
    // The same model with the restored weights: how far do its outputs move?
    for (let j = 0; j < inputs.length; j++) {
      const y = output(restored, inputs[j]);
      outputs.setReal(j, k + 1, y);
      if ((y >= 0.0) !== (exact[j] >= 0.0)) {
        outputs.mark(j, k + 1, 'pivot');
      }
    }
  }
}
