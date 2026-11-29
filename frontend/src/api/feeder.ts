import { request } from './request.ts';
import type {
  Accepted,
  ClockInfo,
  FeederSettings,
  FeederStatus,
  History,
  Schedule,
  ScheduleSlot,
} from '../types.ts';

export const api = {
  status: () => request.get<FeederStatus>('/api/feeder/status'),

  meal: () => request.post<Accepted>('/api/feeder/meal'),
  snack: () => request.post<Accepted>('/api/feeder/snack'),
  dispense: (grams: number) => request.post<Accepted>('/api/feeder/dispense', { grams }),
  stop: () => request.post<Accepted>('/api/feeder/stop'),
  resetUsage: () => request.post<Accepted>('/api/feeder/usage/reset'),
  jog: (speed: number, durationMs: number) =>
    request.post<Accepted>('/api/feeder/jog', { speed, durationMs }),

  updateSettings: (settings: Partial<FeederSettings>) =>
    request.post<Accepted & { settings: FeederSettings }>('/api/feeder/settings', settings),

  calibrationRun: (durationMs: number) =>
    request.post<Accepted>('/api/feeder/calibration/run', { durationMs }),
  calibrationResult: (grams: number) =>
    request.post<Accepted & { gramsPerSecond: number }>('/api/feeder/calibration/result', { grams }),

  schedule: () => request.get<Schedule>('/api/schedule'),
  addSlot: (slot: { time: string; grams: number; enabled?: boolean }) =>
    request.post<ScheduleSlot>('/api/schedule', slot),
  updateSlot: (slot: Partial<ScheduleSlot> & { id: number }) =>
    request.put<ScheduleSlot>('/api/schedule', slot),
  deleteSlot: (id: number) => request.delete<{ status: string }>(`/api/schedule?id=${id}`),

  clock: () => request.get<ClockInfo>('/api/clock'),
  setTimeZone: (timeZone: string) =>
    request.post<Accepted & { timeZone: string }>('/api/clock', { timeZone }),

  history: (limit?: number) =>
    request.get<History>(limit ? `/api/history?limit=${limit}` : '/api/history'),
};
