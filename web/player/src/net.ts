// State for a layered neural network, and the events that change it.

import type { TraceEvent } from './trace';

export interface NetState {
  kind: 'net';
  id: string;
  /** Neurons per layer; layer 0 is the inputs. */
  layers: number[];
  inputs: string[] | null;
  outputs: string[] | null;
  /** weights[l][j][i] connects neuron i of layer l-1 to neuron j of layer l. Entry 0 is unused. */
  weights: (number[][] | null)[];
  biases: (number[] | null)[];
  activations: (number[] | null)[];
  errors: (number[] | null)[];
  /** The largest weight and error magnitudes so far, so the drawing scale never jumps. */
  extent: { weight: number; error: number };
}

export function emptyNet(e: TraceEvent): NetState {
  const layers: number[] = e.layers;
  const nothing = () => layers.map(() => null);
  return {
    kind: 'net',
    id: e.id,
    layers,
    inputs: e.inputs ?? null,
    outputs: e.outputs ?? null,
    weights: nothing(),
    biases: nothing(),
    activations: nothing(),
    errors: nothing(),
    extent: { weight: 0, error: 0 },
  };
}

function largest(values: number[]): number {
  let max = 0;
  for (const v of values) max = Math.max(max, Math.abs(v));
  return max;
}

/** Apply a `net.*` event. Arrays are replaced, never changed in place, so cloned states stay as they were. */
export function applyNet(s: NetState, e: TraceEvent): void {
  switch (e.op) {
    case 'net.weights':
      s.weights[e.layer] = e.weights;
      s.biases[e.layer] = e.biases;
      s.extent.weight = Math.max(s.extent.weight, ...(e.weights as number[][]).map(largest));
      break;
    case 'net.activate':
      s.activations[e.layer] = e.values;
      break;
    case 'net.error':
      s.errors[e.layer] = e.values;
      s.extent.error = Math.max(s.extent.error, largest(e.values));
      break;
    case 'net.clear':
      s.activations = s.layers.map(() => null);
      s.errors = s.layers.map(() => null);
      break;
  }
}

/** What to call a layer in a caption. */
export function layerName(s: NetState, layer: number): string {
  if (layer === 0) return 'the input layer';
  if (layer === s.layers.length - 1) return 'the output layer';
  return s.layers.length === 3 ? 'the hidden layer' : `hidden layer ${layer}`;
}
