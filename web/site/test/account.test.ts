import { describe, expect, it } from 'vitest';

import { cleanBoard, cleanClass, cleanMe, cleanRank, cleanStanding, cleanWays, forgetInvite, invite, place, readClassCode, signInAddress, trouble } from '../src/lib/account';

const standing = { points: 120, week: 40, watched: 4, passed: 2, level: 2, waiting: 0 };
const me = { signedIn: true, handle: 'Patient Heap 4821', since: 1_800_000_000_000, standing, rank: { all: 7, week: 2 }, classes: [{ code: 'ABCDEF', name: 'Algorithms 101', owner: true, members: 31 }] };

describe('the code of a class link', () => {
  const tab = () => {
    const held = new Map<string, string>();
    return { getItem: (key: string) => held.get(key) ?? null, setItem: (key: string, value: string) => void held.set(key, value), removeItem: (key: string) => void held.delete(key) };
  };

  it('is read from the address, and waits through a sign-in that loses the end of the address', () => {
    const kept = tab();
    expect(invite('#join=abc def', kept)).toBe('ABCDEF');
    expect(invite('', kept)).toBe('ABCDEF');
    expect(invite('#leaderboards', kept)).toBe('ABCDEF');
    forgetInvite(kept);
    expect(invite('', kept)).toBeNull();
  });

  it('is nothing when it is not a code, and works with no storage at all', () => {
    expect(invite('#join=<b>', tab())).toBeNull();
    expect(invite('#join=ABC234', null)).toBe('ABC234');
    expect(invite('', null)).toBeNull();
    const refuses = { getItem: () => { throw new Error('no'); }, setItem: () => { throw new Error('no'); }, removeItem: () => { throw new Error('no'); } };
    expect(invite('#join=ABC234', refuses)).toBe('ABC234');
    expect(() => forgetInvite(refuses)).not.toThrow();
  });
});

describe('what the account service says, checked before it is used', () => {
  it('takes an account as it should be', () => {
    expect(cleanMe(me)).toEqual({ handle: 'Patient Heap 4821', since: 1_800_000_000_000, standing, rank: { all: 7, week: 2 }, classes: [{ code: 'ABCDEF', name: 'Algorithms 101', owner: true, members: 31 }] });
    expect(cleanMe({ signedIn: false })).toBeNull();
    expect(cleanMe(null)).toBeNull();
    expect(cleanMe('signed in')).toBeNull();
    expect(cleanMe({ ...me, signedIn: 'yes' })).toBeNull();
  });

  it('refuses a handle that is not words and a number', () => {
    for (const handle of ['<img src=x onerror=alert(1)>', 'Patient  Heap', ' Heap', 'Heap\n4821', 'a'.repeat(41), '', 7, null, 'Heap; DROP', 'Héap 1']) {
      expect(cleanMe({ ...me, handle }), String(handle)).toBeNull();
    }
    expect(cleanMe({ ...me, handle: 'Heap' })?.handle).toBe('Heap');
  });

  it('refuses a standing that cannot be', () => {
    expect(cleanStanding(standing)).toEqual(standing);
    // A service that says nothing of points that wait has none waiting.
    expect(cleanStanding({ points: 120, week: 40, watched: 4, passed: 2, level: 2 })).toEqual(standing);
    expect(cleanStanding({ ...standing, waiting: 300 })?.waiting).toBe(300);
    expect(cleanStanding({ ...standing, waiting: -5 })?.waiting).toBe(0);
    for (const bad of [{ ...standing, points: -1 }, { ...standing, week: 121 }, { ...standing, level: 0 }, { ...standing, passed: 1.5 }, { ...standing, watched: '4' }, {}, null, []]) {
      expect(cleanStanding(bad), JSON.stringify(bad)).toBeNull();
    }
    expect(cleanMe({ ...me, standing: { ...standing, points: 'many' } })).toBeNull();
  });

  it('keeps the classes that are well formed, with a name cut to one plain line', () => {
    expect(cleanClass({ code: 'ABCDEF', name: '  Algorithms\n101\u0000  ', owner: 1, members: -4 })).toEqual({ code: 'ABCDEF', name: 'Algorithms 101', owner: false, members: 0 });
    expect(cleanClass({ code: 'ABCDEF', name: 'x'.repeat(200) })?.name).toHaveLength(60);
    expect(cleanClass({ code: 'abcdef', name: 'A class' })).toBeNull();
    expect(cleanClass({ code: 'ABCDE1', name: 'A class' })).toBeNull();
    expect(cleanClass({ code: 'ABCDEF', name: '   ' })).toBeNull();
    expect(cleanMe({ ...me, classes: [{ code: 'nope', name: 'x' }, me.classes[0], 'junk'] })?.classes).toHaveLength(1);
    expect(cleanMe({ ...me, classes: 'none' })?.classes).toEqual([]);
  });

  it('reads a rank, and nothing else, as a rank', () => {
    expect(cleanRank({ all: 3, week: null })).toEqual({ all: 3, week: null });
    expect(cleanRank({ all: 0, week: -2 })).toEqual({ all: null, week: null });
    expect(cleanRank(undefined)).toEqual({ all: null, week: null });
  });

  it('takes a board row by row, dropping any that is not one', () => {
    const row = { rank: 1, handle: 'Calm Trie 12', points: 300, passed: 9, level: 4 };
    const board = cleanBoard({ span: 'week', weekStart: 1_800_000_000_000, players: 42, top: [row, { ...row, rank: 2, handle: '<b>x</b>' }, { ...row, rank: 2, handle: 'Quick Graph 7', you: true }, 'junk'], you: { rank: 2, points: 300 } });
    expect(board).toEqual({
      span: 'week', weekStart: 1_800_000_000_000, players: 42,
      top: [{ ...row, you: false }, { ...row, rank: 2, handle: 'Quick Graph 7', you: true }],
      you: { rank: 2, points: 300 },
    });
    expect(cleanBoard({ span: 'month', top: [] })).toBeNull();
    expect(cleanBoard({ span: 'all' })).toBeNull();
    expect(cleanBoard({ span: 'all', top: [], you: { rank: 'first' } })).toEqual({ span: 'all', weekStart: 0, players: 0, top: [], you: null });
    expect(cleanBoard({ span: 'all', top: Array.from({ length: 900 }, (_, k) => ({ ...row, rank: k + 1 })) })?.top).toHaveLength(500);
  });

  it('offers only the ways of signing in that this site knows', () => {
    expect(cleanWays({ providers: ['github', 'google', 'somewhere-else'], dev: false })).toEqual({ providers: ['google', 'github'], dev: false });
    expect(cleanWays({ providers: 'google' })).toEqual({ providers: [], dev: false });
    expect(cleanWays({ providers: [], dev: true })).toEqual({ providers: [], dev: true });
    expect(cleanWays(null)).toEqual({ providers: [], dev: false });
  });

  it('reads a class code as typed, and writes a place in words', () => {
    expect(readClassCode('abc def')).toBe('ABCDEF');
    expect(readClassCode(' qrs-tuv ')).toBe('QRSTUV');
    expect(readClassCode('abc de')).toBeNull();
    expect(readClassCode('abcdo1')).toBeNull();
    expect([1, 2, 3, 4, 11, 12, 13, 21, 22, 103, 111, 1001].map(place)).toEqual(['1st', '2nd', '3rd', '4th', '11th', '12th', '13th', '21st', '22nd', '103rd', '111th', '1,001st']);
  });

  it('sends the browser to sign in and back to the page it was on, without what follows the #', () => {
    const address = new URL(signInAddress('github', 'https://visualalgorithms.org/me/#signed-in'));
    expect(address.origin + address.pathname).toBe('https://live.visualalgorithms.org/auth/github/start');
    expect(address.searchParams.get('return')).toBe('https://visualalgorithms.org/me/');
  });

  it('puts every refusal into words', () => {
    for (const status of [0, 400, 401, 403, 404, 413, 429, 500]) expect(trouble(status)).toMatch(/\.$/);
    expect(trouble(0)).toContain('still kept in this browser');
  });
});
