// Autoencoder: a network trained to copy its input to its output through a narrow middle layer, so it must invent a short code.
import { Prng, fmath, type TracedNet, type TracedPlane, type Tracer } from '#algoviz';

/** An encoder from n inputs to a code of 2 sigmoid neurons and a decoder from the code back to n sigmoid outputs. */
class Autoencoder {
  // encoder[j][i] connects input i to code neuron j; decoder[k][j] connects code neuron j to output k.
  readonly encoder: number[][] = [];
  readonly encoderBiases: number[] = [];
  readonly decoder: number[][] = [];
  readonly decoderBiases: number[] = [];

  constructor(size: number, code: number, prng: Prng) {
    // Small random weights between -1 and 1: equal weights would stay equal for ever.
    for (let j = 0; j < code; j++) {
      const row: number[] = [];
      for (let i = 0; i < size; i++) {
        row.push(prng.nextDouble() * 2.0 - 1.0);
      }
      this.encoder.push(row);
      this.encoderBiases.push(prng.nextDouble() * 2.0 - 1.0);
    }
    for (let k = 0; k < size; k++) {
      const row: number[] = [];
      for (let j = 0; j < code; j++) {
        row.push(prng.nextDouble() * 2.0 - 1.0);
      }
      this.decoder.push(row);
      this.decoderBiases.push(prng.nextDouble() * 2.0 - 1.0);
    }
  }

  /** The code: each middle neuron outputs the sigmoid of its weighted sum. */
  encode(pattern: number[]): number[] {
    const code: number[] = [];
    for (let j = 0; j < this.encoder.length; j++) {
      let total = this.encoderBiases[j];
      for (let i = 0; i < pattern.length; i++) {
        total += this.encoder[j][i] * pattern[i];
      }
      code.push(fmath.sigmoid(total));
    }
    return code;
  }

  /** The reconstruction: each output neuron's guess, between 0 and 1, that its bit is on. */
  decode(code: number[]): number[] {
    const output: number[] = [];
    for (let k = 0; k < this.decoder.length; k++) {
      let total = this.decoderBiases[k];
      for (let j = 0; j < code.length; j++) {
        total += this.decoder[k][j] * code[j];
      }
      output.push(fmath.sigmoid(total));
    }
    return output;
  }

  /** One step of gradient descent on one pattern: the pattern is both the input and the target. */
  train(pattern: number[], rate: number, view: TracedNet): void {
    view.clear();
    view.activate(0, pattern);
    const code = this.encode(pattern);
    view.activate(1, code);
    const output = this.decode(code);
    view.activate(2, output);

    // With sigmoid outputs and cross-entropy loss, each output's error is just output minus target.
    const outputErrors: number[] = [];
    for (let k = 0; k < pattern.length; k++) {
      outputErrors.push(output[k] - pattern[k]);
    }
    view.error(2, outputErrors);
    // Each code neuron is blamed by every output it feeds, scaled by the slope of its sigmoid.
    const codeErrors: number[] = [];
    for (let j = 0; j < code.length; j++) {
      let blame = 0.0;
      for (let k = 0; k < output.length; k++) {
        blame += outputErrors[k] * this.decoder[k][j];
      }
      codeErrors.push(blame * code[j] * (1.0 - code[j]));
    }
    view.error(1, codeErrors);

    // Update: move every weight against its share of the error.
    for (let k = 0; k < output.length; k++) {
      for (let j = 0; j < code.length; j++) {
        this.decoder[k][j] -= rate * outputErrors[k] * code[j];
      }
      this.decoderBiases[k] -= rate * outputErrors[k];
    }
    for (let j = 0; j < code.length; j++) {
      for (let i = 0; i < pattern.length; i++) {
        this.encoder[j][i] -= rate * codeErrors[j] * pattern[i];
      }
      this.encoderBiases[j] -= rate * codeErrors[j];
    }
    view.setWeights(2, this.decoder, this.decoderBiases);
    view.setWeights(1, this.encoder, this.encoderBiases);
  }
}

/** Mean cross-entropy per bit between each pattern and its reconstruction. */
function loss(network: Autoencoder, patterns: number[][]): number {
  let total = 0.0;
  for (const pattern of patterns) {
    const output = network.decode(network.encode(pattern));
    for (let k = 0; k < pattern.length; k++) {
      const guess = Math.min(Math.max(output[k], 1e-12), 1.0 - 1e-12); // keep the logarithm finite when the network is certain
      if (pattern[k] === 1.0) {
        total -= fmath.log(guess);
      } else {
        total -= fmath.log(1.0 - guess);
      }
    }
  }
  return total / (patterns.length * patterns[0].length);
}

/** Move each pattern's point to its code: where the two middle neurons put it. */
function showCodes(network: Autoencoder, patterns: number[][], codes: TracedPlane, points: number[]): void {
  for (let p = 0; p < patterns.length; p++) {
    const code = network.encode(patterns[p]);
    codes.move(points[p], code[0], code[1]);
  }
}

/** A pattern written as its bits, "0110". */
function bitString(pattern: number[]): string {
  return pattern.map((bit) => String(Math.trunc(bit))).join('');
}

interface Input {
  patterns: number[][];
  seed: number;
  epochs: number;
  every: number;
  rate: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Reconstructed');
  t.legend('rejected', 'Not reconstructed');
  const patterns = input.patterns;
  const size = patterns[0].length;
  const network = new Autoencoder(size, 2, new Prng(input.seed));
  const bits: string[] = [];
  for (let i = 0; i < size; i++) {
    bits.push('bit ' + String(i + 1));
  }
  const view = t.net('network', [size, 2, size], bits, bits);
  view.setWeights(1, network.encoder, network.encoderBiases);
  view.setWeights(2, network.decoder, network.decoderBiases);

  // The code space: one point per pattern, at the outputs of the two middle neurons.
  const codes = t.plane('codes', { x_min: 0, x_max: 1, y_min: 0, y_max: 1, x_label: 'code 1', y_label: 'code 2' });
  const points: number[] = [];
  for (let p = 0; p < patterns.length; p++) {
    const code = network.encode(patterns[p]);
    const point = codes.add(code[0], code[1], bitString(patterns[p]));
    codes.group(point, p);
    points.push(point);
  }
  const chart = t.plot('loss', ['loss'], 'epoch', 'cross-entropy per bit');
  chart.add('loss', 0, loss(network, patterns));

  const epochs = input.epochs;
  const every = input.every;
  const rate = input.rate;
  for (let epoch = 1; epoch <= epochs; epoch++) {
    for (const pattern of patterns) {
      network.train(pattern, rate, view);
    }
    if (epoch === 1) {
      t.note('Later epochs repeat exactly these steps. From here on only the codes, the weights and the loss are shown');
      view.clear();
      t.pause(); // training goes on, but its steps are no longer recorded
    }
    if (epoch % every === 0 || epoch === epochs) {
      t.resume();
      t.set('epoch', epoch);
      view.setWeights(1, network.encoder, network.encoderBiases);
      view.setWeights(2, network.decoder, network.decoderBiases);
      showCodes(network, patterns, codes, points);
      chart.add('loss', epoch, loss(network, patterns));
      t.pause();
    }
  }
  t.resume();

  // Push each pattern through the trained network: is every bit of the copy on the right side of 1/2?
  const reconstruction = t.table('reconstruction', patterns.map(bitString), bits);
  for (let p = 0; p < patterns.length; p++) {
    view.clear();
    view.activate(0, patterns[p]);
    const code = network.encode(patterns[p]);
    view.activate(1, code);
    const output = network.decode(code);
    view.activate(2, output);
    let right = true;
    for (let k = 0; k < size; k++) {
      reconstruction.setReal(p, k, output[k]);
      if ((output[k] >= 0.5) !== (patterns[p][k] === 1.0)) {
        right = false;
      }
    }
    codes.mark(points[p], right ? 'done' : 'rejected');
  }
}
