import { computed, effect, signal } from '@preact/signals';

import { api } from './api/feeder.ts';
import { ApiError } from './api/request.ts';
import { describeReason } from './lib/format.ts';
import type { ClockInfo, FeedEventMessage, FeederStatus, History, Schedule } from './types.ts';

// ---------------------------------------------------------------------------
// Shared device state. Views read these signals; the functions below keep them
// fresh from polling and from /ws events.
// ---------------------------------------------------------------------------

export const status = signal<FeederStatus | null>(null);
export const schedule = signal<Schedule | null>(null);
export const history = signal<History | null>(null);
export const clock = signal<ClockInfo | null>(null);

/** Whether the last status request reached the device. */
export const online = signal(true);
/** Whether the WebSocket is connected (live events). */
export const live = signal(false);

export const isRunning = computed(() => (status.value ? status.value.state !== 'idle' : false));
export const settings = computed(() => status.value?.settings ?? null);

export type Tab = 'home' | 'schedule' | 'history' | 'setup';
const TAB_IDS: Tab[] = ['home', 'schedule', 'history', 'setup'];

// The tab follows the URL hash, so tabs can be linked to and the back button works.
function tabFromHash(): Tab {
  const id = location.hash.slice(1) as Tab;
  return TAB_IDS.includes(id) ? id : 'home';
}
export const tab = signal<Tab>(tabFromHash());
window.addEventListener('hashchange', () => (tab.value = tabFromHash()));
effect(() => {
  const hash = tab.value === 'home' ? '' : `#${tab.value}`;
  if (location.hash !== hash) window.history.pushState(null, '', hash || location.pathname);
});

// ---------------------------------------------------------------------------
// Toasts
// ---------------------------------------------------------------------------

export interface Toast {
  id: number;
  kind: 'info' | 'error';
  text: string;
}
export const toasts = signal<Toast[]>([]);
let toastId = 0;

export function notify(text: string, kind: Toast['kind'] = 'info'): void {
  const toast = { id: ++toastId, kind, text };
  toasts.value = [...toasts.value, toast];
  setTimeout(() => {
    toasts.value = toasts.value.filter((t) => t.id !== toast.id);
  }, kind === 'error' ? 6000 : 3500);
}

/** Human-readable message for a failed request. */
export function errorMessage(err: unknown): string {
  if (err instanceof ApiError) {
    return describeReason(err.reason) ?? err.message;
  }
  return err instanceof Error ? err.message : String(err);
}

/** Runs an action, reporting failures as an error toast. Returns false on failure. */
export async function attempt(action: () => Promise<unknown>, success?: string): Promise<boolean> {
  try {
    await action();
    if (success) notify(success);
    return true;
  } catch (err) {
    notify(errorMessage(err), 'error');
    return false;
  }
}

// ---------------------------------------------------------------------------
// Refreshing
// ---------------------------------------------------------------------------

export async function refreshStatus(): Promise<void> {
  try {
    status.value = await api.status();
    online.value = true;
  } catch {
    online.value = false;
  }
}

export async function refreshSchedule(): Promise<void> {
  try {
    schedule.value = await api.schedule();
  } catch (err) {
    notify(errorMessage(err), 'error');
  }
}

export async function refreshHistory(): Promise<void> {
  try {
    history.value = await api.history();
  } catch (err) {
    notify(errorMessage(err), 'error');
  }
}

export async function refreshClock(): Promise<void> {
  try {
    clock.value = await api.clock();
  } catch (err) {
    notify(errorMessage(err), 'error');
  }
}

// Fast while the motor runs (for the progress bar), slow otherwise.
const FAST_POLL_MS = 400;
const SLOW_POLL_MS = 5000;
let pollTimer: number | undefined;

async function pollStatus(): Promise<void> {
  if (document.visibilityState === 'visible') {
    await refreshStatus();
  }
  schedulePoll(isRunning.value ? FAST_POLL_MS : SLOW_POLL_MS);
}

function schedulePoll(delayMs: number): void {
  clearTimeout(pollTimer);
  pollTimer = window.setTimeout(pollStatus, delayMs);
}

// ---------------------------------------------------------------------------
// Live events
// ---------------------------------------------------------------------------

function handleEvent(message: FeedEventMessage): void {
  switch (message.event) {
    case 'feed_started':
      schedulePoll(0); // switch to fast polling straight away
      break;
    case 'feed_done':
      refreshStatus();
      refreshHistory();
      if (message.source === 'schedule') {
        refreshSchedule();
      }
      break;
    case 'feed_rejected':
      notify(`Feed refused: ${describeReason(message.reason) ?? message.reason}`, 'error');
      refreshHistory();
      break;
    case 'feed_missed':
      notify(`Scheduled meal skipped: ${describeReason(message.reason) ?? message.reason}`, 'error');
      refreshHistory();
      refreshSchedule();
      refreshStatus();
      break;
    case 'settings_updated':
      refreshStatus();
      break;
    case 'usage_reset':
      refreshStatus();
      refreshHistory();
      break;
  }
}

let reconnectDelayMs = 1000;

function connectSocket(): void {
  const protocol = location.protocol === 'https:' ? 'wss' : 'ws';
  const socket = new WebSocket(`${protocol}://${location.host}/ws`);

  socket.onopen = () => {
    live.value = true;
    reconnectDelayMs = 1000;
    // Catch up on anything missed while disconnected.
    refreshStatus();
    refreshHistory();
  };
  socket.onmessage = (msg) => {
    try {
      const data = JSON.parse(msg.data as string) as Partial<FeedEventMessage>;
      if (data.event) handleEvent(data as FeedEventMessage);
    } catch {
      // ignore non-JSON frames
    }
  };
  socket.onclose = () => {
    live.value = false;
    setTimeout(connectSocket, reconnectDelayMs);
    reconnectDelayMs = Math.min(reconnectDelayMs * 2, 30000);
  };
}

/** Starts polling and the WebSocket. Call once at startup. */
export function startSync(): void {
  pollStatus();
  refreshSchedule();
  refreshHistory();
  refreshClock();
  connectSocket();
  document.addEventListener('visibilitychange', () => {
    if (document.visibilityState === 'visible') schedulePoll(0);
  });
}
