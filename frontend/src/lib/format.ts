import type { FeedSource } from '../types.ts';

const REASONS: Record<string, string> = {
  invalid_request: 'invalid request',
  not_calibrated: 'the feeder isn’t calibrated yet',
  exceeds_max_run: 'that’s more than one feed may dispense',
  daily_limit: 'the daily limit has been reached',
  too_soon: 'too soon after the last feed',
  busy: 'the feeder is busy',
  queue_full: 'the feeder is busy, try again',
  late: 'the feeder was off or offline at meal time',
};

/** Friendly text for a firmware reason code, or undefined if it isn't one. */
export function describeReason(reason: string | undefined): string | undefined {
  return reason ? REASONS[reason] : undefined;
}

const SOURCES: Record<FeedSource, string> = {
  manual: 'Manual',
  schedule: 'Scheduled',
  jog: 'Jog',
  calibration: 'Calibration',
};

export function describeSource(source: FeedSource): string {
  return SOURCES[source] ?? source;
}

export function formatGrams(grams: number | undefined | null): string {
  if (grams === undefined || grams === null || Number.isNaN(grams)) return '–';
  return `${grams < 10 ? grams.toFixed(1) : Math.round(grams)} g`;
}

export function formatSeconds(ms: number): string {
  const s = ms / 1000;
  return `${s < 10 ? s.toFixed(1) : Math.round(s)} s`;
}

/** "just now", "5 min ago", "2 h 10 min ago". */
export function formatAgo(ms: number): string {
  const minutes = Math.floor(ms / 60000);
  if (minutes < 1) return 'just now';
  if (minutes < 60) return `${minutes} min ago`;
  const hours = Math.floor(minutes / 60);
  const rest = minutes % 60;
  if (hours < 24) return rest ? `${hours} h ${rest} min ago` : `${hours} h ago`;
  const days = Math.floor(hours / 24);
  return `${days} d ago`;
}

/** "2026-11-27T07:30:05" → "07:30" (today) or "Nov 27, 07:30". */
export function formatDeviceTime(iso: string, today: string | null): string {
  const [date, time] = iso.split('T');
  const hhmm = time.slice(0, 5);
  if (today && date === today) return hhmm;
  const d = new Date(`${date}T00:00:00`);
  const day = d.toLocaleDateString(undefined, { month: 'short', day: 'numeric' });
  return `${day}, ${hhmm}`;
}
