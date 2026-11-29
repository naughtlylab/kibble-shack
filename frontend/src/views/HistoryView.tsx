import { useEffect } from 'preact/hooks';

import { Card } from '../components/index.ts';
import { describeReason, describeSource, formatDeviceTime, formatGrams, formatSeconds } from '../lib/format.ts';
import { clock, history, refreshClock, refreshHistory } from '../state.ts';
import type { HistoryEntry } from '../types.ts';

export function HistoryView() {
  useEffect(() => {
    refreshHistory();
    refreshClock();
  }, []);

  const data = history.value;
  const today = clock.value?.localTime?.slice(0, 10) ?? null;

  return (
    <Card
      title="History"
      subtitle={data ? `The last ${data.capacity} feeds since the feeder started. Cleared on restart.` : undefined}
    >
      {!data ? (
        <p className="text-zinc-400">Loading…</p>
      ) : data.entries.length === 0 ? (
        <p className="text-zinc-400">Nothing yet.</p>
      ) : (
        <ul className="divide-y divide-zinc-800">
          {data.entries.map((entry) => (
            <HistoryRow key={entry.seq} entry={entry} today={today} />
          ))}
        </ul>
      )}
    </Card>
  );
}

const DOTS = { fed: 'bg-emerald-500', rejected: 'bg-red-500', missed: 'bg-amber-500', usage_reset: 'bg-sky-500' };

function HistoryRow({ entry, today }: { entry: HistoryEntry; today: string | null }) {
  const when = entry.time ? formatDeviceTime(entry.time, today) : `${Math.round(entry.uptimeMs / 60000)} min after start`;

  let title: string;
  let detail: string;
  if (entry.type === 'fed') {
    title = `${describeSource(entry.source)} · ${entry.grams !== undefined ? formatGrams(entry.grams) : formatSeconds(entry.dispensedMs)}`;
    detail = entry.stoppedEarly ? 'Stopped early' : entry.source === 'calibration' ? 'Into the measuring cup' : 'Done';
  } else if (entry.type === 'usage_reset') {
    title = 'Last 24 hours reset';
    const cleared = entry.grams !== undefined ? formatGrams(entry.grams) : formatSeconds(entry.dispensedMs);
    detail = `Cleared ${cleared} from the daily limit`;
  } else if (entry.type === 'missed') {
    title = `Skipped ${entry.slotTime ?? ''} meal · ${formatGrams(entry.grams)}`;
    detail = describeReason(entry.reason) ?? entry.reason ?? '';
  } else {
    title = `${describeSource(entry.source)} feed refused`;
    detail = describeReason(entry.reason) ?? entry.reason ?? '';
  }

  return (
    <li className="flex items-start gap-3 py-3">
      <span className={`mt-1.5 h-2.5 w-2.5 shrink-0 rounded-full ${DOTS[entry.type]}`} />
      <div className="min-w-0 flex-1">
        <p className="font-medium text-zinc-100">{title}</p>
        <p className="text-sm text-zinc-500">{detail}</p>
      </div>
      <span className="shrink-0 text-sm tabular-nums text-zinc-400">{when}</span>
    </li>
  );
}
