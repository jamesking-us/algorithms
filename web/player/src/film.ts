// A film of the animation: a step range saved as an MP4 video, or a short one as a GIF, for slides
// and course pages. This file is loaded only when a reader asks for a film.
//
// The frames are drawn one at a time at the film's own pace, not the clock's, so a film is smooth
// and the same on any computer. The browser's own H.264 encoder makes the video. A browser without
// one records them being played once they are all drawn, which takes as long again as the film lasts.

import { GIFEncoder, applyPalette, quantize } from 'gifenc';
import { ArrayBufferTarget, Muxer } from 'mp4-muxer';

export type FilmFormat = 'mp4' | 'gif';

export interface FilmOptions {
  from: number;
  to: number;
  speed: number;
  /** The height of an MP4 in pixels; its width is 16 to 9 with it. */
  height: 720 | 1080;
  theme: 'stage' | 'projector';
  format: FilmFormat;
  /** Give an MP4 a sound track: the notes of each step. */
  sound: boolean;
  /** Hold each step for as long as its caption takes to say, for a lecturer who talks over the film. */
  paced: boolean;
}

/** A caption and the seconds of the film it is on screen for. */
export interface Caption {
  from: number;
  to: number;
  text: string;
}

function stamp(seconds: number): string {
  const ms = Math.max(0, Math.round(seconds * 1000));
  const part = (value: number, width = 2) => String(value).padStart(width, '0');
  return `${part(Math.floor(ms / 3600000))}:${part(Math.floor(ms / 60000) % 60)}:${part(Math.floor(ms / 1000) % 60)}.${part(ms % 1000, 3)}`;
}

/** The captions as a WebVTT file: subtitles a video player can show, or a script to read from. */
export function webvtt(lines: Caption[]): string {
  const cues = lines
    .filter((line) => line.to > line.from && line.text.trim() !== '')
    // A line that begins like a time or holds "-->" would be read as part of the format.
    .map((line, k) => `${k + 1}\n${stamp(line.from)} --> ${stamp(line.to)}\n${line.text.replace(/-->/g, '→').replace(/\s*\n\s*/g, ' ').trim()}`);
  return `WEBVTT\n\n${cues.join('\n\n')}\n`;
}

/** Frames a second of video. */
export const FPS = 30;
/** A GIF has fewer frames and fewer pixels, or it is far larger than the video it stands in for. */
export const GIF_FPS = 10;
export const GIF_WIDTH = 640;
/** The longest GIF, in seconds: beyond this an MP4 is a tenth of the size. */
export const GIF_LONGEST = 20;
/** The longest film, in seconds. */
export const LONGEST = 600;

/** Something that takes the frames of a film in order and gives the file at the end. */
export interface Sink {
  readonly type: string;
  readonly extension: string;
  /** The file is recorded by the clock once the frames are in, which takes as long as the film lasts. */
  readonly recorded?: boolean;
  add(frame: HTMLCanvasElement, index: number): Promise<void>;
  /** Give the film its sound, once the frames are in. Only a sink that was asked for sound has this. */
  sound?(track: AudioBuffer): Promise<void>;
  finish(progress?: (done: number, total: number) => void, signal?: AbortSignal): Promise<Blob>;
  cancel(): void;
}

/**
 * The baseline profile first: every player has it, and its frames are stored in the order they are
 * shown. With the others an encoder may store them out of order (Firefox's does), which the file's
 * index as written here has no room for.
 */
const H264 = ['avc1.42e028', 'avc1.42001f', 'avc1.4d0028', 'avc1.640028'];

/** An MP4 made with the browser's H.264 encoder, or null if this browser has none for this size. */
/** The sound of an MP4: AAC where the browser can encode it, as every player reads it, and Opus otherwise. */
const AUDIO: { codec: string; muxed: 'aac' | 'opus' }[] = [{ codec: 'mp4a.40.2', muxed: 'aac' }, { codec: 'opus', muxed: 'opus' }];
const SAMPLE_RATE = 48000;

async function audioConfig(): Promise<{ config: AudioEncoderConfig; muxed: 'aac' | 'opus' } | null> {
  if (typeof AudioEncoder === 'undefined' || typeof AudioData === 'undefined') return null;
  for (const { codec, muxed } of AUDIO) {
    const config: AudioEncoderConfig = { codec, sampleRate: SAMPLE_RATE, numberOfChannels: 2, bitrate: 128000 };
    try {
      if ((await AudioEncoder.isConfigSupported(config)).supported) return { config, muxed };
    } catch { /* try the next */ }
  }
  return null;
}

export async function mp4Sink(width: number, height: number, fps: number, sound = false): Promise<Sink | null> {
  if (typeof VideoEncoder === 'undefined' || typeof VideoFrame === 'undefined') return null;
  const bitrate = height > 720 ? 8_000_000 : 4_500_000;
  let config: VideoEncoderConfig | null = null;
  for (const codec of H264) {
    const candidate: VideoEncoderConfig = { codec, width, height, bitrate, framerate: fps };
    try {
      if ((await VideoEncoder.isConfigSupported(candidate)).supported) {
        config = candidate;
        break;
      }
    } catch { /* try the next profile */ }
  }
  if (!config) return null;

  const audio = sound ? await audioConfig() : null;
  const target = new ArrayBufferTarget();
  const muxer = new Muxer({
    target,
    video: { codec: 'avc', width, height, frameRate: fps },
    ...(audio ? { audio: { codec: audio.muxed, numberOfChannels: 2, sampleRate: SAMPLE_RATE } } : {}),
    fastStart: 'in-memory',
  });
  let failed: Error | null = null;
  const encoder = new VideoEncoder({
    output: (chunk, meta) => {
      // Without this a frame the file cannot take would be left out of it without a word.
      try {
        muxer.addVideoChunk(chunk, meta);
      } catch (error) {
        failed ??= error as Error;
      }
    },
    error: (error) => { failed = error; },
  });
  encoder.configure(config);

  return {
    type: 'video/mp4',
    extension: 'mp4',
    async add(canvas, index) {
      if (failed) throw failed;
      const frame = new VideoFrame(canvas, { timestamp: Math.round((index * 1e6) / fps), duration: Math.round(1e6 / fps) });
      // A key frame every two seconds lets a player seek, and a slide start the video anywhere.
      encoder.encode(frame, { keyFrame: index % (fps * 2) === 0 });
      frame.close();
      // Drawing is faster than encoding on some computers: wait rather than queue the whole film in memory.
      while (encoder.encodeQueueSize > 4) await new Promise((resolve) => setTimeout(resolve, 4));
    },
    ...(audio ? {
      async sound(track: AudioBuffer) {
        const voice = new AudioEncoder({
          output: (chunk, meta) => {
            try {
              muxer.addAudioChunk(chunk, meta);
            } catch (error) {
              failed ??= error as Error;
            }
          },
          error: (error) => { failed = error; },
        });
        voice.configure(audio.config);
        const left = track.getChannelData(0);
        const right = track.numberOfChannels > 1 ? track.getChannelData(1) : left;
        // A second at a time: one piece holding a whole film would be hundreds of megabytes.
        for (let start = 0; start < track.length; start += SAMPLE_RATE) {
          const frames = Math.min(SAMPLE_RATE, track.length - start);
          const data = new Float32Array(frames * 2);
          data.set(left.subarray(start, start + frames), 0);
          data.set(right.subarray(start, start + frames), frames);
          const piece = new AudioData({
            format: 'f32-planar', sampleRate: SAMPLE_RATE, numberOfFrames: frames, numberOfChannels: 2,
            timestamp: Math.round((start * 1e6) / SAMPLE_RATE), data,
          });
          voice.encode(piece);
          piece.close();
        }
        await voice.flush();
        voice.close();
        if (failed) throw failed;
      },
    } : {}),
    async finish() {
      await encoder.flush();
      if (failed) throw failed;
      encoder.close();
      muxer.finalize();
      return new Blob([target.buffer], { type: 'video/mp4' });
    },
    cancel() {
      if (encoder.state !== 'closed') encoder.close();
    },
  };
}

/** An animated GIF. Each frame gets its own 256 colours. */
export function gifSink(width: number, height: number, fps: number): Sink {
  const gif = GIFEncoder();
  const small = document.createElement('canvas');
  small.width = width;
  small.height = height;
  const context = small.getContext('2d', { willReadFrequently: true })!;
  return {
    type: 'image/gif',
    extension: 'gif',
    async add(canvas) {
      context.drawImage(canvas, 0, 0, width, height);
      const { data } = context.getImageData(0, 0, width, height);
      const palette = quantize(data, 256);
      gif.writeFrame(applyPalette(data, palette), width, height, { palette, delay: Math.round(1000 / fps) });
      // Give the page a turn, so the progress on screen moves.
      await new Promise((resolve) => setTimeout(resolve, 0));
    },
    async finish() {
      gif.finish();
      return new Blob([gif.bytes()], { type: 'image/gif' });
    },
    cancel() {},
  };
}

/** The kinds of file a browser may be able to record, the most widely played first. */
const RECORDED = ['video/mp4;codecs=avc1.640028', 'video/mp4;codecs=avc1.42E01E', 'video/webm;codecs=vp9', 'video/webm;codecs=vp8', 'video/webm', 'video/mp4'];

/**
 * A recording of a canvas on which the finished frames are played, for a browser that cannot encode
 * frame by frame. A recording runs by the clock, and drawing a frame can take longer than the frame
 * lasts, so the frames are all drawn first and kept as pictures. Null if the browser cannot record.
 */
export function recorderSink(width: number, height: number, fps: number): Sink | null {
  if (typeof MediaRecorder === 'undefined') return null;
  const type = RECORDED.find((candidate) => MediaRecorder.isTypeSupported(candidate));
  if (!type) return null;
  const canvas = document.createElement('canvas');
  canvas.width = width;
  canvas.height = height;
  if (!('captureStream' in canvas)) return null;
  const context = canvas.getContext('2d')!;
  const frames: Blob[] = [];
  return {
    type,
    extension: type.startsWith('video/mp4') ? 'mp4' : 'webm',
    recorded: true,
    async add(frame) {
      context.drawImage(frame, 0, 0, width, height);
      frames.push(await new Promise<Blob>((resolve, reject) => {
        canvas.toBlob((blob) => (blob ? resolve(blob) : reject(new Error('a frame could not be kept'))), 'image/jpeg', 0.95);
      }));
    },
    async finish(progress, signal) {
      // A second of frames is unpacked ahead of the one on show.
      const ahead: Promise<ImageBitmap>[] = [];
      let unpacked = 0;
      const unpack = () => {
        while (unpacked < frames.length && ahead.length < fps) ahead.push(createImageBitmap(frames[unpacked++]));
      };
      unpack();
      await Promise.all(ahead);
      const recorder = new MediaRecorder(canvas.captureStream(fps), { mimeType: type, videoBitsPerSecond: height > 720 ? 8_000_000 : 4_500_000 });
      const parts: Blob[] = [];
      recorder.ondataavailable = (event) => parts.push(event.data);
      const stopped = new Promise<void>((resolve, reject) => {
        recorder.onstop = () => resolve();
        recorder.onerror = () => reject(new Error('the recording failed'));
      });
      const show = async () => {
        const bitmap = await ahead.shift()!;
        context.drawImage(bitmap, 0, 0, width, height);
        bitmap.close();
        unpack();
      };
      await show();
      recorder.start();
      const started = performance.now();
      let shown = 1;
      while (shown < frames.length && !signal?.aborted) {
        const wait = started + (shown * 1000) / fps - performance.now();
        if (wait > 0) await new Promise((resolve) => setTimeout(resolve, wait));
        // Late frames are passed over, so that the film keeps its length.
        const due = Math.min(frames.length - 1, Math.floor(((performance.now() - started) * fps) / 1000));
        while (shown < due) {
          (await ahead.shift()!).close();
          unpack();
          shown++;
        }
        await show();
        shown++;
        progress?.(shown, frames.length);
      }
      await new Promise((resolve) => setTimeout(resolve, 1000 / fps));
      recorder.stop();
      await stopped;
      return new Blob(parts, { type: type.split(';')[0] });
    },
    cancel() {
      frames.length = 0;
    },
  };
}

/** The sink for a format at a size, and the size it wants its frames at. */
export async function sinkFor(format: FilmFormat, height: number, sound = false): Promise<{ sink: Sink; width: number; height: number; fps: number } | null> {
  if (format === 'gif') {
    const size = { width: GIF_WIDTH, height: Math.round((GIF_WIDTH * 9) / 16) };
    return { sink: gifSink(size.width, size.height, GIF_FPS), ...size, fps: GIF_FPS };
  }
  const width = Math.round((height * 16) / 9);
  const sink = (await mp4Sink(width, height, FPS, sound)) ?? recorderSink(width, height, FPS);
  return sink ? { sink, width, height, fps: FPS } : null;
}

// -- the dialog -------------------------------------------------------------------------

export interface FilmHost {
  /** The player element, which the dialog is added to. */
  element: HTMLElement;
  /** The number of steps in the run on the stage, and the step it is at. */
  length: number;
  step: number;
  /** A name for the file, without its extension. */
  name: string;
  theme: 'stage' | 'projector';
  /** How long a film of steps `from`..`to` lasts at a speed, in seconds; `paced` leaves room to say each caption. */
  seconds(from: number, to: number, speed: number, paced: boolean): number;
  /** Draw the film and give it to the sink. Resolves to the file, or null if `signal` stopped it. */
  record(
    options: FilmOptions,
    made: { sink: Sink; width: number; height: number; fps: number; captions?: (lines: Caption[]) => void },
    progress: (done: number, total: number, frame: HTMLCanvasElement) => void,
    signal: AbortSignal,
    recording: (done: number, total: number) => void,
  ): Promise<Blob | null>;
}

const SPEEDS = [0.5, 1, 2, 4, 8];

function clock(seconds: number): string {
  const whole = Math.round(seconds);
  return whole < 60 ? `${whole} seconds` : `${Math.floor(whole / 60)} min ${String(whole % 60).padStart(2, '0')} s`;
}

/** Open the dialog that asks what film to make, makes it, and saves it. */
export function openFilmDialog(host: FilmHost): void {
  const dialog = document.createElement('dialog');
  dialog.className = 'ap-film';
  dialog.innerHTML = `
    <form method="dialog">
      <h2>Save a video of this run</h2>
      <p class="ap-film-about">The steps you choose are drawn frame by frame and saved as a file on this device, for slides or a course page. Nothing is uploaded.</p>
      <div class="ap-film-fields">
        <label>From step <input type="number" name="from" min="0" step="1"></label>
        <label>to step <input type="number" name="to" min="1" step="1"></label>
        <label>Speed <select name="speed">${SPEEDS.map((s) => `<option value="${s}"${s === 1 ? ' selected' : ''}>${s}×</option>`).join('')}</select></label>
        <label>Format <select name="format">
          <option value="mp4">MP4 video</option>
          <option value="gif">GIF, for a short clip</option>
        </select></label>
        <label>Size <select name="height"><option value="720">1280 × 720</option><option value="1080">1920 × 1080</option></select></label>
        <label>Colours <select name="theme"><option value="stage">Stage (dark)</option><option value="projector">Projector (light)</option></select></label>
      </div>
      <div class="ap-film-extras">
        <label><input type="checkbox" name="sound"> Sound: each step as a note</label>
        <label><input type="checkbox" name="paced"> Leave time to say each caption aloud</label>
      </div>
      <p class="ap-film-estimate" role="status"></p>
      <canvas class="ap-film-preview" width="640" height="360" hidden></canvas>
      <progress class="ap-film-progress" max="1" value="0" hidden></progress>
      <div class="ap-film-buttons">
        <button type="button" class="ap-film-make">Make the video</button>
        <button type="button" class="ap-film-captions" hidden title="The captions with their times, as a WebVTT file: subtitles for the video, or a script to read from">Save the captions too</button>
        <button type="button" class="ap-film-close">Close</button>
      </div>
    </form>`;
  host.element.append(dialog);

  const field = <T extends HTMLElement>(name: string) => dialog.querySelector<T>(`[name=${name}]`)!;
  const from = field<HTMLInputElement>('from');
  const to = field<HTMLInputElement>('to');
  const speed = field<HTMLSelectElement>('speed');
  const format = field<HTMLSelectElement>('format');
  const height = field<HTMLSelectElement>('height');
  const theme = field<HTMLSelectElement>('theme');
  const sound = field<HTMLInputElement>('sound');
  const paced = field<HTMLInputElement>('paced');
  const captionsButton = dialog.querySelector<HTMLButtonElement>('.ap-film-captions')!;
  /** The captions of the film last made, and the name of its file. */
  let script: { lines: Caption[]; name: string } | null = null;
  const estimate = dialog.querySelector<HTMLElement>('.ap-film-estimate')!;
  const preview = dialog.querySelector<HTMLCanvasElement>('.ap-film-preview')!;
  const progress = dialog.querySelector<HTMLProgressElement>('.ap-film-progress')!;
  const make = dialog.querySelector<HTMLButtonElement>('.ap-film-make')!;
  const close = dialog.querySelector<HTMLButtonElement>('.ap-film-close')!;

  from.max = String(Math.max(0, host.length - 1));
  to.max = String(host.length);
  from.value = '0';
  to.value = String(host.length);
  theme.value = host.theme;

  let working: AbortController | null = null;

  const chosen = (): FilmOptions => {
    const first = Math.max(0, Math.min(host.length - 1, Math.round(Number(from.value) || 0)));
    const last = Math.max(first + 1, Math.min(host.length, Math.round(Number(to.value) || host.length)));
    return {
      from: first,
      to: last,
      speed: Number(speed.value) || 1,
      height: height.value === '1080' ? 1080 : 720,
      theme: theme.value === 'projector' ? 'projector' : 'stage',
      format: format.value === 'gif' ? 'gif' : 'mp4',
      sound: sound.checked && format.value !== 'gif',
      paced: paced.checked,
    };
  };

  /** Say how long the film will be, and whether it can be made. */
  const size = (): boolean => {
    const options = chosen();
    const seconds = host.seconds(options.from, options.to, options.speed, options.paced) + 1.7;
    height.disabled = options.format === 'gif';
    sound.disabled = options.format === 'gif';
    let problem = '';
    if (options.format === 'gif' && seconds > GIF_LONGEST) {
      problem = ` A GIF can be at most ${GIF_LONGEST} seconds: choose fewer steps or a higher speed, or save an MP4.`;
    } else if (seconds > LONGEST) {
      problem = ` A video can be at most ${LONGEST / 60} minutes: choose fewer steps or a higher speed.`;
    }
    estimate.textContent = `Steps ${options.from} to ${options.to}: about ${clock(seconds)} of ${options.format === 'gif' ? 'animation' : 'video'}.${problem}`;
    estimate.classList.toggle('ap-failed', problem !== '');
    make.disabled = problem !== '';
    return problem === '';
  };
  for (const control of [from, to, speed, format, height, theme, sound, paced]) control.addEventListener('input', size);
  size();

  const busy = (on: boolean) => {
    for (const control of [from, to, speed, format, height, theme, sound, paced]) control.disabled = on;
    if (!on) height.disabled = sound.disabled = format.value === 'gif';
    make.hidden = on;
    close.textContent = on ? 'Stop' : 'Close';
    progress.hidden = !on;
    preview.hidden = !on && preview.hidden;
  };

  make.addEventListener('click', async () => {
    if (!size()) return;
    const options = chosen();
    const made = await sinkFor(options.format, options.height, options.sound);
    if (!made) {
      estimate.textContent = 'This browser can neither encode nor record video. A GIF may still work.';
      estimate.classList.add('ap-failed');
      return;
    }
    script = null;
    captionsButton.hidden = true;
    let lines: Caption[] = [];
    const film = { ...made, captions: (found: Caption[]) => { lines = found; } };
    working = new AbortController();
    busy(true);
    preview.hidden = false;
    progress.value = 0;
    const paint = preview.getContext('2d')!;
    const began = performance.now();
    estimate.classList.remove('ap-failed');
    estimate.textContent = 'Drawing the frames…';
    try {
      const blob = await host.record(options, film, (done, total, frame) => {
        progress.value = done / Math.max(1, total);
        if (done % 3 === 0) paint.drawImage(frame, 0, 0, preview.width, preview.height);
        if (done % 15 === 0) {
          const left = ((performance.now() - began) / Math.max(1, done)) * (total - done);
          estimate.textContent = `Drawing frame ${done} of ${total}. About ${clock(left / 1000)} left.`;
        }
      }, working.signal, (done, total) => {
        progress.value = done / total;
        if (done % 15 === 0) estimate.textContent = `Recording the film as it plays, about ${clock((total - done) / FPS)} left. Keep this page in view.`;
      });
      if (blob) {
        const link = document.createElement('a');
        link.href = URL.createObjectURL(blob);
        link.download = `${host.name}-steps-${options.from}-${options.to}.${made.sink.extension}`;
        document.body.append(link);
        link.click();
        link.remove();
        window.setTimeout(() => URL.revokeObjectURL(link.href), 60000);
        const megabytes = blob.size / 1e6;
        // A film that was asked for sound and has none should say so, not leave the lecturer to find out in class.
        const silent = options.sound && !made.sink.sound ? ' This browser cannot put sound in a video, so the film is silent.' : '';
        estimate.textContent = `Saved ${link.download} (${megabytes < 10 ? megabytes.toFixed(1) : Math.round(megabytes)} MB).${silent}`;
        dialog.dataset.saved = String(blob.size);
        dialog.dataset.sound = String(options.sound && !!made.sink.sound);
        if (lines.length) {
          script = { lines, name: link.download.replace(/\.[a-z0-9]+$/, '.vtt') };
          captionsButton.hidden = false;
        }
      } else {
        estimate.textContent = 'Stopped. Nothing was saved.';
      }
    } catch (error) {
      estimate.textContent = `The video could not be made (${(error as Error).message}).`;
      estimate.classList.add('ap-failed');
    }
    working = null;
    busy(false);
  });

  captionsButton.addEventListener('click', () => {
    if (!script) return;
    const link = document.createElement('a');
    link.href = URL.createObjectURL(new Blob([webvtt(script.lines)], { type: 'text/vtt' }));
    link.download = script.name;
    document.body.append(link);
    link.click();
    link.remove();
    window.setTimeout(() => URL.revokeObjectURL(link.href), 60000);
    dialog.dataset.captions = String(script.lines.length);
  });

  close.addEventListener('click', () => {
    if (working) working.abort();
    else dialog.close();
  });
  dialog.addEventListener('cancel', (event) => {
    // Escape stops a film that is being made before it closes the dialog.
    if (working) {
      event.preventDefault();
      working.abort();
    }
  });
  dialog.addEventListener('close', () => dialog.remove());
  dialog.showModal();
}
