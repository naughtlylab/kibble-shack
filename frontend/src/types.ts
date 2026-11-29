// Types for the firmware's JSON API. Keep these in step with src/pageHandlers/*.cpp
// and the "Feeder API" section of CLAUDE.md.

export type FeederState = 'idle' | 'dispensing' | 'reversing';
export type FeedSource = 'manual' | 'schedule' | 'jog' | 'calibration';

/** Reasons the firmware gives for refusing or skipping a feed. */
export type FeedReason =
  | 'invalid_request'
  | 'not_calibrated'
  | 'exceeds_max_run'
  | 'daily_limit'
  | 'too_soon'
  | 'busy'
  | 'queue_full'
  | 'late';

export interface FeederSettings {
  stopPulseUs: number;
  feedSpeed: number;
  pulseForwardMs: number;
  pulseReverseMs: number;
  gramsPerSecond: number;
  mealGrams: number;
  snackGrams: number;
  maxRunMs: number;
  dailyMaxMs: number;
  minIntervalMs: number;
}

export interface NextMeal {
  slotId: number;
  time: string; // "HH:MM"
  grams: number;
  tomorrow: boolean;
}

export interface Calibration {
  calibrated: boolean;
  gramsPerSecond: number;
  lastRunMs: number;
}

/** GET /api/feeder/status */
export interface FeederStatus {
  state: FeederState;
  source: FeedSource;
  slotId?: number;
  targetMs: number;
  dispensedMs: number;
  dispensedGrams?: number;
  last24hMs: number;
  last24hGrams?: number;
  feedsSinceBoot: number;
  msSinceLastFeed: number | null;
  clockSynced: boolean;
  nextMeal: NextMeal | null;
  calibration: Calibration;
  settings: FeederSettings;
}

export interface Accepted {
  status: 'accepted';
}

export interface ScheduleSlot {
  id: number;
  time: string; // "HH:MM"
  grams: number;
  enabled: boolean;
  lastRunDate: string | null; // "YYYY-MM-DD"
}

/** GET /api/schedule */
export interface Schedule {
  clockSynced: boolean;
  slots: ScheduleSlot[];
}

/** GET /api/clock */
export interface ClockInfo {
  synced: boolean;
  epoch: number | null;
  localTime: string | null; // "YYYY-MM-DDTHH:MM:SS"
  timeZone: string;
}

export interface HistoryEntry {
  seq: number;
  type: 'fed' | 'rejected' | 'missed' | 'usage_reset';
  time: string | null;
  uptimeMs: number;
  source: FeedSource;
  slotId?: number;
  slotTime?: string;
  targetMs: number;
  dispensedMs: number;
  grams?: number;
  stoppedEarly: boolean;
  reason?: FeedReason;
}

/** GET /api/history */
export interface History {
  capacity: number;
  entries: HistoryEntry[];
}

/** Messages pushed on /ws. */
export type FeedEventName =
  | 'feed_started'
  | 'feed_done'
  | 'feed_rejected'
  | 'feed_missed'
  | 'settings_updated'
  | 'usage_reset';

export interface FeedEventMessage {
  event: FeedEventName;
  source?: FeedSource;
  slotId?: number;
  reason?: FeedReason;
  dispensedGrams?: number;
  stoppedEarly?: boolean;
}
