// UI ⇄ core bridge (docs/PROTOCOL.md). The UI talks to the core only through
// this module. A Backend carries JSON-shaped commands to the core (or shell)
// and delivers event batches back; the web glue installs the WASM backend with
// setBackend(). The desktop builds have their own JUCE interface
// (plugins/VSX-7/source/ui), which speaks the same messages.
import type { Command, Vsx7Event } from './protocol';
import { store, type Vsx7Store } from './store.svelte';

export type BackendKind = 'wasm' | 'test';

export interface Backend {
  /** Which transport this is. */
  readonly kind: BackendKind;
  /** Sends one command (UI → core / shell). Must not throw. */
  send(cmd: Command): void;
  /** Registers the single event consumer; `cb` receives each batch in order. */
  onEvents(cb: (events: Vsx7Event[]) => void): void;
}

let backend: Backend | null = null;
const queued: Command[] = [];
let target: Vsx7Store = store;

/** The connected backend, or null before setBackend(). */
export function currentBackend(): Backend | null {
  return backend;
}

/**
 * Connects a backend: events go to the store, `{t:'snapshot'}` is sent first
 * (R-S5), then every command queued before the connection.
 */
export function setBackend(b: Backend, s: Vsx7Store = store): void {
  backend = b;
  target = s;
  b.onEvents((events) => target.apply(events));
  b.send({ t: 'snapshot' });
  for (const cmd of queued.splice(0)) b.send(cmd);
}

/** Test hook: forget the backend and pending commands. */
export function resetBridge(): void {
  backend = null;
  queued.length = 0;
  pending.clear();
  frameRequested = false;
  target = store;
}

/** Sends a command now (after flushing any coalesced value for the same key). */
export function send(cmd: Command): void {
  const key = coalesceKey(cmd);
  if (key) pending.delete(key);
  target.applyLocal(cmd);
  deliver(cmd);
}

function deliver(cmd: Command): void {
  if (backend) backend.send(cmd);
  else queued.push(cmd);
}

// ---- Coalescing (≤ 1 message per animation frame per parameter) ---------
const pending = new Map<string, Command>();
let frameRequested = false;

export function coalesceKey(cmd: Command): string | null {
  switch (cmd.t) {
    case 'setParam':
    case 'setFunc':
      return `${cmd.t}:${cmd.i}`;
    case 'setGlobal':
    case 'setSetting':
      return `${cmd.t}:${cmd.id}`;
    case 'cc':
      return `cc:${cmd.cc}`;
    case 'bend':
    case 'dataEntry':
      return cmd.t;
  }
  return null;
}

const requestFrame: (cb: () => void) => void =
  typeof requestAnimationFrame === 'function'
    ? (cb) => requestAnimationFrame(() => cb())
    : (cb) => setTimeout(cb, 16);

/** Queues a continuous change (drag, wheel); the latest value per key goes out on the next frame. */
export function sendSoon(cmd: Command): void {
  const key = coalesceKey(cmd);
  if (!key) {
    send(cmd);
    return;
  }
  target.applyLocal(cmd);
  pending.delete(key);
  pending.set(key, cmd);
  if (!frameRequested) {
    frameRequested = true;
    requestFrame(flush);
  }
}

/** Sends every pending coalesced command now (end of a drag). */
export function flush(): void {
  frameRequested = false;
  if (pending.size === 0) return;
  const cmds = [...pending.values()];
  pending.clear();
  for (const cmd of cmds) deliver(cmd);
}
