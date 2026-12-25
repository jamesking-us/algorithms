// The captions read aloud by the browser's own voice, for a lecture hall, a reader who would rather
// listen, or a first watch with eyes on the picture. Nothing is sent anywhere: the voice is the
// device's.

/** How symbols in a caption are said. A voice left to itself skips most of them or spells them out. */
const SAID: [RegExp, string][] = [
  [/→|->/g, ' to '],
  [/←/g, ' from '],
  [/≤/g, ' at most '],
  [/≥/g, ' at least '],
  [/≠|!=/g, ' is not '],
  [/≈/g, ' about '],
  [/∞/g, ' infinity '],
  [/×/g, ' times '],
  [/÷/g, ' divided by '],
  [/√/g, ' the square root of '],
  [/²/g, ' squared'],
  [/³/g, ' cubed'],
  [/\b([A-Za-z_]\w*)\[([^\][]+)\]/g, '$1 at $2'],
  [/\s*·\s*/g, ', '],
  [/\s*…/g, ', and so on'],
  [/\s+/g, ' '],
];

/** A caption as it should be spoken. */
export function sayable(caption: string): string {
  let text = caption;
  for (const [symbol, words] of SAID) text = text.replace(symbol, words);
  return text.trim();
}

/** How fast the voice speaks at a speed of the run. It quickens with the run, but stays a voice. */
export function voiceRate(speed: number): number {
  return Math.max(0.7, Math.min(2, 1 + 0.33 * Math.log2(Math.max(0.01, speed))));
}

/** About how long a caption takes to say, in milliseconds: a film uses this to leave room for a voice. */
export function sayingTime(caption: string, rate = 1): number {
  const words = sayable(caption).split(' ').filter(Boolean).length;
  // An unhurried lecturer manages about 160 words a minute, and takes a breath between sentences.
  return Math.round((300 + words * 375) / Math.max(0.1, rate));
}

export class Narrator {
  /** The number of the caption being said: an older one's ending is not the present one's. */
  private turn = 0;
  private speaking = false;
  private giveUp = 0;

  static get possible(): boolean {
    return typeof speechSynthesis !== 'undefined' && typeof SpeechSynthesisUtterance !== 'undefined';
  }

  /** True from `say` until the voice has finished the caption. */
  get busy(): boolean {
    return this.speaking;
  }

  say(caption: string, speed: number): void {
    if (!Narrator.possible) return;
    const turn = ++this.turn;
    window.clearTimeout(this.giveUp);
    speechSynthesis.cancel();
    const text = sayable(caption);
    if (!text) {
      this.speaking = false;
      return;
    }
    const rate = voiceRate(speed);
    const utterance = new SpeechSynthesisUtterance(text);
    utterance.lang = document.documentElement.lang || 'en';
    utterance.rate = rate;
    const done = () => {
      if (turn !== this.turn) return;
      window.clearTimeout(this.giveUp);
      this.speaking = false;
    };
    utterance.onend = done;
    utterance.onerror = done;
    this.speaking = true;
    // Some browsers never say that they have finished: the run must not wait for ever.
    this.giveUp = window.setTimeout(done, sayingTime(caption, rate) * 2 + 1500);
    speechSynthesis.speak(utterance);
  }

  stop(): void {
    this.turn++;
    window.clearTimeout(this.giveUp);
    this.speaking = false;
    if (Narrator.possible) speechSynthesis.cancel();
  }
}
