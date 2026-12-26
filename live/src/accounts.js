// Accounts, leaderboards and classes over HTTP: who may ask, signing in, and which method of the ledger
// answers. ACCOUNTS.md is the promise this keeps; ledger.js holds what is stored.

import { LARGEST, SESSION_MS } from './ledger.js';

const STATUS = { 'bad-request': 400, 'signed-out': 401, forbidden: 403, 'not-found': 404, 'too-large': 413, 'too-many': 429, broken: 500 };
const TOKEN = /^[0-9a-f]{64}$/;
const CODE = /^[A-HJ-NP-Z2-9]{6}$/;
const STATE_SECONDS = 600;
/** How long a provider has to answer each question. */
const PATIENCE_MS = 10_000;

/**
 * The ways of signing in. Each is asked for as little as it will give: Google for `openid`, GitHub for no
 * scope. `number` picks the account number out of the answer about the account; nothing else in it is read.
 */
const PROVIDERS = {
  google: {
    authorize: 'https://accounts.google.com/o/oauth2/v2/auth',
    token: 'https://oauth2.googleapis.com/token',
    account: 'https://openidconnect.googleapis.com/v1/userinfo',
    ask: { response_type: 'code', scope: 'openid', prompt: 'select_account' },
    number: (account) => (typeof account.sub === 'string' && account.sub ? account.sub : null),
  },
  github: {
    authorize: 'https://github.com/login/oauth/authorize',
    token: 'https://github.com/login/oauth/access_token',
    account: 'https://api.github.com/user',
    ask: {},
    number: (account) => (Number.isSafeInteger(account.id) && account.id > 0 ? String(account.id) : null),
  },
};

// -- who is asking --------------------------------------------------------------------------

function listed(origin, env) {
  const list = (env.ALLOWED_ORIGINS ?? '').split(',').map((entry) => entry.trim()).filter(Boolean);
  return list.includes('*') || list.includes(origin);
}

/** The page asking, if it is one that may. A request that names no page is not one. */
function page(request, env) {
  const origin = request.headers.get('Origin');
  return origin && listed(origin, env) ? origin : null;
}

/** Whether this is a copy under test on someone's own machine. */
function testing(url, env) {
  return env.DEV_SIGNIN === '1' && (url.hostname === '127.0.0.1' || url.hostname === 'localhost');
}

function cookie(request, name) {
  for (const part of (request.headers.get('Cookie') ?? '').split(';')) {
    const [key, ...value] = part.trim().split('=');
    if (key === name) return value.join('=');
  }
  return null;
}

function setCookie(url, name, value, seconds, path = '/') {
  return `${name}=${value}; HttpOnly; Path=${path}; SameSite=Lax; Max-Age=${seconds}${url.protocol === 'https:' ? '; Secure' : ''}`;
}

// -- hashes and secrets ---------------------------------------------------------------------

const hex = (bytes) => Array.from(new Uint8Array(bytes), (byte) => byte.toString(16).padStart(2, '0')).join('');
const bytes = (text) => new TextEncoder().encode(text);
const random = () => hex(crypto.getRandomValues(new Uint8Array(32)));
const sha256 = async (text) => hex(await crypto.subtle.digest('SHA-256', bytes(text)));

/**
 * How an account is known to the ledger. Account numbers are short enough to try them all, so a plain
 * hash of one could be undone; this cannot be without the secret.
 */
async function whoIs(provider, number, pepper) {
  const key = await crypto.subtle.importKey('raw', bytes(pepper), { name: 'HMAC', hash: 'SHA-256' }, false, ['sign']);
  return hex(await crypto.subtle.sign('HMAC', key, bytes(`${provider}:${number}`)));
}

/** The hash of the session token in the cookie, or null. The ledger never sees a token itself. */
async function session(request) {
  const token = cookie(request, 'va_session');
  return token && TOKEN.test(token) ? sha256(token) : null;
}

/** Whether a request carries the key of the site's owner. Hashes are compared, since they are of one length whatever was sent. */
async function holdsKey(request, key) {
  const [, given = ''] = /^Bearer (.+)$/.exec(request.headers.get('Authorization') ?? '') ?? [];
  const [one, two] = await Promise.all([given, key].map((text) => crypto.subtle.digest('SHA-256', bytes(text))));
  return crypto.subtle.timingSafeEqual(one, two);
}

// -- signing in -----------------------------------------------------------------------------

/** A way of signing in with its two values, or null if it is not set up here. */
function provider(name, url, env) {
  const about = Object.hasOwn(PROVIDERS, name) ? PROVIDERS[name] : null;
  const id = env[`${name.toUpperCase()}_CLIENT_ID`];
  const secret = env[`${name.toUpperCase()}_CLIENT_SECRET`];
  if (!about || !id || !secret || !env.ACCOUNT_PEPPER) return null;
  // The tests stand in for the provider. Anywhere but under test, the addresses are the ones above.
  if (testing(url, env) && env.DEV_PROVIDER) {
    const base = `${env.DEV_PROVIDER}/${name}`;
    return { ...about, id, secret, authorize: `${base}/authorize`, token: `${base}/token`, account: `${base}/account` };
  }
  return { ...about, id, secret };
}

/** Where to send a reader back to, if it is a page of the site. Compared as an address, since text that begins alike can lead elsewhere. */
function wayBack(text, env) {
  try {
    const back = new URL(text);
    // It has to fit in a cookie.
    if (back.href.length > 1000) return null;
    return /^https?:$/.test(back.protocol) && listed(back.origin, env) ? back : null;
  } catch {
    return null;
  }
}

/** Open a session for an account, and give the cookie that carries it. */
async function open(request, url, env, name, number) {
  const token = random();
  const who = await whoIs(name, number, env.ACCOUNT_PEPPER || 'under test');
  await ledger(env).signIn(who, await sha256(token), await session(request));
  return setCookie(url, 'va_session', token, SESSION_MS / 1000);
}

function redirect(to, cookies) {
  const headers = new Headers({ Location: String(to), 'Cache-Control': 'no-store', 'Referrer-Policy': 'no-referrer' });
  for (const one of cookies) headers.append('Set-Cookie', one);
  return new Response(null, { status: 302, headers });
}

function start(name, url, env) {
  const with_ = provider(name, url, env);
  if (!with_) return { error: 'not-found' };
  const back = wayBack(url.searchParams.get('return'), env);
  if (!back) return { error: 'bad-request' };
  const state = random();
  const to = new URL(with_.authorize);
  to.search = new URLSearchParams({ client_id: with_.id, redirect_uri: `${url.origin}/auth/${name}/callback`, ...with_.ask, state });
  return redirect(to, [setCookie(url, 'va_state', `${name}.${state}.${encodeURIComponent(back.href)}`, STATE_SECONDS, '/auth')]);
}

async function askProvider(address, init) {
  const answer = await fetch(address, { ...init, signal: AbortSignal.timeout(PATIENCE_MS) });
  if (!answer.ok) throw new Error(`the provider answered ${answer.status}`);
  return answer.json();
}

/** The account number of whoever the provider sent back with this code. */
async function accountNumber(with_, name, url) {
  const code = url.searchParams.get('code');
  if (!code) throw new Error('the reader did not agree, or no code came');
  const headers = { Accept: 'application/json', 'User-Agent': 'visualalgorithms-live' };
  const { access_token: access } = await askProvider(with_.token, {
    method: 'POST',
    headers,
    body: new URLSearchParams({
      grant_type: 'authorization_code', client_id: with_.id, client_secret: with_.secret, code, redirect_uri: `${url.origin}/auth/${name}/callback`,
    }),
  });
  if (typeof access !== 'string' || !access) throw new Error('the provider gave no token');
  const number = with_.number(await askProvider(with_.account, { headers: { ...headers, Authorization: `Bearer ${access}` } }));
  if (!number) throw new Error('the provider gave no account number');
  return number;
}

async function callback(name, request, url, env) {
  const with_ = provider(name, url, env);
  if (!with_) return { error: 'not-found' };
  const [, from, state, address = ''] = /^([a-z]+)\.([0-9a-f]{64})\.(.*)$/.exec(cookie(request, 'va_state') ?? '') ?? [];
  let back = null;
  try {
    back = wayBack(decodeURIComponent(address), env);
  } catch { /* not a cookie of ours */ }
  // With no cookie there is no telling which page they came from: the site's front page will do.
  back ??= wayBack((env.ALLOWED_ORIGINS ?? '').split(',')[0].trim(), env);
  if (!back) return { error: 'bad-request' };
  // Whatever happens, a state is good for one try.
  const cookies = [setCookie(url, 'va_state', '', 0, '/auth')];
  try {
    if (from !== name || url.searchParams.get('state') !== state) throw new Error('the state is not the one given out');
    cookies.push(await open(request, url, env, name, await accountNumber(with_, name, url)));
    back.hash = 'signed-in';
  } catch (error) {
    console.error(`sign-in with ${name} failed: ${error.message}`);
    back.hash = 'sign-in-failed';
  }
  return redirect(back, cookies);
}

// -- answering --------------------------------------------------------------------------------

// The name carries the number of the storage's layout. A layout that changes takes the next number and
// begins empty, in place of code that would rewrite what is stored. (1 was never open to readers.)
const ledger = (env) => env.LEDGER.get(env.LEDGER.idFromName('ledger-2'));

/** The JSON object in a request, or what is wrong with it. Reading stops at the limit, whatever length was declared. */
async function body(request) {
  const parts = [];
  let size = 0;
  for await (const part of request.body ?? []) {
    size += part.byteLength;
    if (size > LARGEST) return { error: 'too-large' };
    parts.push(part);
  }
  try {
    const value = JSON.parse(await new Blob(parts).text());
    return value && typeof value === 'object' && !Array.isArray(value) ? { value } : { error: 'bad-request' };
  } catch {
    return { error: 'bad-request' };
  }
}

/** The name of a class, or null. Marks that turn the direction of text go too, since they would spill over what stands beside it. */
function className(value) {
  if (typeof value !== 'string') return null;
  const name = value.toWellFormed().replace(/[\p{Cc}\u2028-\u202e\u2066-\u2069]/gu, '').trim();
  const length = [...name].length;
  return length >= 1 && length <= 60 ? name : null;
}

/** The handle in a request's body, or what is wrong with it. */
async function named(request) {
  const { error, value } = await body(request);
  if (error) return { error };
  return typeof value.handle === 'string' && value.handle ? { handle: value.handle } : { error: 'bad-request' };
}

const ADMIN = /^\/admin\/(hide|show)$/;

/** What the site's owner asks for with their key, from a terminal and not from a page. */
async function admin(request, url, env) {
  if (request.method !== 'POST' || !env.ADMIN_KEY) return { error: 'not-found' };
  if (!(await holdsKey(request, env.ADMIN_KEY))) return { error: 'forbidden' };
  const { error, handle } = await named(request);
  return error ? { error } : ledger(env).hide(handle, url.pathname === '/admin/hide');
}

async function answer(request, url, env) {
  const { method } = request;
  const path = url.pathname;
  const is = (wanted, at) => method === wanted && path === at;

  if (is('GET', '/accounts')) return { providers: Object.keys(PROVIDERS).filter((name) => provider(name, url, env)), dev: testing(url, env) };

  const signing = /^\/auth\/([a-z]+)\/(start|callback)$/.exec(path);
  if (signing && method === 'GET') return signing[2] === 'start' ? start(signing[1], url, env) : callback(signing[1], request, url, env);
  if (is('POST', '/auth/dev')) {
    if (!testing(url, env)) return { error: 'not-found' };
    const { error, value } = await body(request);
    if (error) return { error };
    if (typeof value.as !== 'string' || !value.as || value.as.length > 100) return { error: 'bad-request' };
    return [{ signedIn: true }, await open(request, url, env, 'dev', value.as)];
  }

  if (is('POST', '/dev/clock')) {
    if (!testing(url, env)) return { error: 'not-found' };
    const { error, value } = await body(request);
    if (error) return { error };
    return Number.isSafeInteger(value.ahead) ? ledger(env).setClock(value.ahead) : { error: 'bad-request' };
  }

  const token = await session(request);
  const book = ledger(env);
  const signedOut = setCookie(url, 'va_session', '', 0);
  if (is('POST', '/auth/signout')) {
    if (token) await book.signOut(token);
    return [{ signedIn: false }, signedOut];
  }

  if (is('GET', '/me')) return token ? book.me(token) : { signedIn: false };
  const span = url.searchParams.get('span');
  const spanned = span === 'week' || span === 'all';
  if (is('GET', '/board')) return spanned ? book.board(token, span) : { error: 'bad-request' };

  // Everything below is for someone signed in. The ledger has the last word on that; this saves asking it.
  if (!token) return { error: 'signed-out' };
  if (is('PUT', '/me/progress')) {
    const { error, value } = await body(request);
    return error ? { error } : book.save(token, value);
  }
  if (is('POST', '/me/handle')) return book.rename(token);
  if (is('DELETE', '/me')) {
    const gone = await book.forget(token);
    return gone.error ? gone : [gone, signedOut];
  }
  if (is('POST', '/classes')) {
    const { error, value } = await body(request);
    if (error) return { error };
    const name = className(value.name);
    return name ? book.startClass(token, name) : { error: 'bad-request' };
  }
  const [, code, action] = /^\/classes\/([^/]+)(?:\/(join|leave|remove|board))?$/.exec(path) ?? [];
  if (!code || !CODE.test(code)) return { error: 'not-found' };
  if (method === 'GET' && !action) return book.lookUp(token, code);
  if (method === 'DELETE' && !action) return book.endClass(token, code);
  if (method === 'POST' && action === 'join') return book.join(token, code);
  if (method === 'POST' && action === 'leave') return book.leave(token, code);
  if (method === 'POST' && action === 'remove') {
    const { error, handle } = await named(request);
    return error ? { error } : book.remove(token, code, handle);
  }
  if (method === 'GET' && action === 'board') return spanned ? book.classBoard(token, code, span) : { error: 'bad-request' };
  return { error: 'not-found' };
}

/** Whether a path is one of these, and not of the lecture rooms. */
export function forAccounts(path) {
  return /^\/(accounts|me|me\/progress|me\/handle|board|classes|classes\/[^/]+(\/(join|leave|remove|board))?|admin\/(hide|show)|dev\/clock|auth\/(signout|dev)|auth\/[a-z]+\/(start|callback))$/.test(path);
}

export async function accounts(request, url, env) {
  const origin = page(request, env);
  const headers = new Headers({ 'Cache-Control': 'no-store', Vary: 'Origin' });
  if (origin) {
    headers.set('Access-Control-Allow-Origin', origin);
    headers.set('Access-Control-Allow-Credentials', 'true');
  }
  if (request.method === 'OPTIONS') {
    if (origin) {
      headers.set('Access-Control-Allow-Methods', 'GET, POST, PUT, DELETE');
      headers.set('Access-Control-Allow-Headers', 'Content-Type');
      headers.set('Access-Control-Max-Age', '86400');
    }
    return new Response(null, { status: origin ? 204 : 403, headers });
  }

  let out;
  try {
    // A browser says which page a change comes from. Another site cannot make one in a reader's name.
    // The site's owner proves who they are with a key instead, which no page has.
    if (ADMIN.test(url.pathname)) out = await admin(request, url, env);
    else out = request.method !== 'GET' && !origin ? { error: 'forbidden' } : await answer(request, url, env);
  } catch (error) {
    console.error(error);
    out = { error: 'broken' };
  }
  if (out instanceof Response) return out;
  const [said, set] = Array.isArray(out) ? out : [out];
  if (set) headers.append('Set-Cookie', set);
  return Response.json(said, { status: said.error ? STATUS[said.error] : 200, headers });
}
