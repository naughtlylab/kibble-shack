import { useSignal } from '@preact/signals';

import { api } from '../api/feeder.ts';
import { Button, Card, Field, Notice, NumberInput, ProgressBar } from '../components/index.ts';
import { describeSource, formatAgo, formatDeviceTime, formatGrams, formatSeconds } from '../lib/format.ts';
import { useAction } from '../lib/useAction.ts';
import { history, isRunning, online, refreshStatus, status, tab } from '../state.ts';
import type { FeederStatus } from '../types.ts';

export function HomeView() {
  const s = status.value;
  if (!s) {
    return <Card>{online.value ? 'Loading…' : 'Can’t reach the feeder.'}</Card>;
  }

  return (
    <div className="space-y-4">
      <Warnings status={s} />
      <NowCard status={s} />
      <FeedCard status={s} />
      <TodayCard status={s} />
    </div>
  );
}

function Warnings({ status: s }: { status: FeederStatus }) {
  return (
    <>
      {!online.value && <Notice>Can’t reach the feeder. Showing the last known state.</Notice>}
      {!s.calibration.calibrated && (
        <Notice>
          The feeder isn’t calibrated yet, so it can’t dispense by weight.{' '}
          <button className="font-semibold underline" onClick={() => (tab.value = 'setup')}>
            Calibrate now
          </button>
        </Notice>
      )}
      {!s.clockSynced && (
        <Notice tone="info">The clock hasn’t synced yet. Scheduled meals wait until it has.</Notice>
      )}
    </>
  );
}

function NowCard({ status: s }: { status: FeederStatus }) {
  const [stop, stopping] = useAction(async () => {
    await api.stop();
    await refreshStatus();
  });

  if (s.state === 'idle') {
    return (
      <Card title="Feeder">
        <p className="text-2xl font-bold text-zinc-100">Ready</p>
        <p className="mt-1 text-sm text-zinc-400">
          {s.msSinceLastFeed !== null ? `Last fed ${formatAgo(s.msSinceLastFeed)}` : 'No feeds since the feeder started'}
        </p>
      </Card>
    );
  }

  const gps = s.calibration.gramsPerSecond;
  const progress = s.targetMs > 0 ? s.dispensedMs / s.targetMs : 0;
  const label = gps > 0 && s.source !== 'jog'
    ? `${formatGrams((s.dispensedMs * gps) / 1000)} of ${formatGrams((s.targetMs * gps) / 1000)}`
    : `${formatSeconds(s.dispensedMs)} of ${formatSeconds(s.targetMs)}`;

  return (
    <Card title="Feeder" actions={<Button variant="danger" busy={stopping.value} onClick={stop}>Stop</Button>}>
      <p className="text-2xl font-bold text-amber-400">
        {s.state === 'reversing' ? 'Clearing auger…' : 'Dispensing…'}
      </p>
      <p className="mt-1 mb-3 text-sm text-zinc-400">
        {describeSource(s.source)} · {label}
      </p>
      <ProgressBar value={progress} />
    </Card>
  );
}

function FeedCard({ status: s }: { status: FeederStatus }) {
  const grams = useSignal(10);
  const disabled = isRunning.value || !s.calibration.calibrated;

  const afterFeed = async () => {
    await refreshStatus();
  };
  const [meal, mealBusy] = useAction(async () => { await api.meal(); await afterFeed(); });
  const [snack, snackBusy] = useAction(async () => { await api.snack(); await afterFeed(); });
  const [custom, customBusy] = useAction(async () => { await api.dispense(grams.value); await afterFeed(); });

  return (
    <Card title="Feed now">
      <div className="grid grid-cols-2 gap-3">
        <Button variant="primary" className="py-4 text-base" busy={mealBusy.value} disabled={disabled} onClick={meal}>
          Meal · {s.settings.mealGrams} g
        </Button>
        <Button className="py-4 text-base" busy={snackBusy.value} disabled={disabled} onClick={snack}>
          Snack · {s.settings.snackGrams} g
        </Button>
      </div>
      <div className="mt-4 flex items-end gap-3">
        <div className="flex-1">
          <Field label="Custom amount">
            <NumberInput value={grams.value} onChange={(v) => (grams.value = v)} min={1} max={500} suffix="g" />
          </Field>
        </div>
        <Button
          busy={customBusy.value}
          disabled={disabled || !(grams.value > 0)}
          onClick={custom}
        >
          Dispense
        </Button>
      </div>
    </Card>
  );
}

function TodayCard({ status: s }: { status: FeederStatus }) {
  const [reset, resetting] = useAction(async () => {
    await api.resetUsage();
    await refreshStatus();
  }, 'Last 24 hours reset');
  const confirmReset = () => {
    if (
      window.confirm(
        'Reset the last 24 hours? This clears the usage counted toward the daily limit, so more can be dispensed today. The reset is recorded in the history.',
      )
    ) {
      reset();
    }
  };

  const used = s.last24hMs / s.settings.dailyMaxMs;
  const gps = s.calibration.gramsPerSecond;
  const usedLabel = gps > 0 ? formatGrams(s.last24hGrams) : formatSeconds(s.last24hMs);
  const limitLabel = gps > 0 ? formatGrams((s.settings.dailyMaxMs * gps) / 1000) : formatSeconds(s.settings.dailyMaxMs);
  const lastMissed = history.value?.entries.find((e) => e.type === 'missed');

  return (
    <Card
      title="Last 24 hours"
      actions={
        <Button
          variant="ghost"
          className="px-2 py-1 text-xs"
          busy={resetting.value}
          disabled={isRunning.value || s.last24hMs === 0}
          onClick={confirmReset}
        >
          Reset
        </Button>
      }
    >
      <div className="mb-2 flex items-baseline justify-between">
        <span className="text-2xl font-bold text-zinc-100">{usedLabel}</span>
        <span className="text-sm text-zinc-500">limit {limitLabel}</span>
      </div>
      <ProgressBar value={used} tone={used >= 0.9 ? 'red' : 'amber'} />

      <dl className="mt-4 grid grid-cols-2 gap-3 text-sm">
        <div>
          <dt className="text-zinc-500">Next meal</dt>
          <dd className="font-semibold text-zinc-100">
            {s.nextMeal
              ? `${s.nextMeal.tomorrow ? 'Tomorrow' : 'Today'} ${s.nextMeal.time} · ${s.nextMeal.grams} g`
              : s.clockSynced ? 'None scheduled' : 'Waiting for clock'}
          </dd>
        </div>
        <div>
          <dt className="text-zinc-500">Feeds since start</dt>
          <dd className="font-semibold text-zinc-100">{s.feedsSinceBoot}</dd>
        </div>
      </dl>
      {lastMissed && (
        <p className="mt-3 text-xs text-zinc-500">
          Last skipped: the {lastMissed.slotTime} meal
          {lastMissed.time && ` (noticed ${formatDeviceTime(lastMissed.time, null)})`}. See History.
        </p>
      )}
    </Card>
  );
}
