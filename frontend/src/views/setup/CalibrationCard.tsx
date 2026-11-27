import { useSignal } from '@preact/signals';
import { useEffect } from 'preact/hooks';

import { api } from '../../api/feeder.ts';
import { Button, Card, Field, NumberInput, ProgressBar, Select } from '../../components/index.ts';
import { formatSeconds } from '../../lib/format.ts';
import { useAction } from '../../lib/useAction.ts';
import { isRunning, refreshStatus, status } from '../../state.ts';

type Step = 'intro' | 'running' | 'weigh' | 'done';

const DURATIONS = [5000, 10000, 15000, 20000];

export function CalibrationCard() {
  const s = status.value;
  const step = useSignal<Step>('intro');
  const durationMs = useSignal(10000);
  const grams = useSignal(NaN);
  const result = useSignal<number | null>(null);

  const runningCalibration = s?.state !== 'idle' && s?.source === 'calibration';

  // Move on to weighing once the run finishes.
  useEffect(() => {
    if (step.value === 'running' && s && s.state === 'idle') {
      step.value = s.calibration.lastRunMs > 0 ? 'weigh' : 'intro';
    }
  }, [s?.state]);

  const [start, starting] = useAction(async () => {
    await api.calibrationRun(durationMs.value);
    step.value = 'running';
    await refreshStatus();
  });
  const [stop, stopping] = useAction(async () => {
    await api.stop();
    await refreshStatus();
  });
  const [submit, submitting] = useAction(async () => {
    const res = await api.calibrationResult(grams.value);
    result.value = res.gramsPerSecond;
    step.value = 'done';
    await refreshStatus();
  });

  if (!s) return null;
  const maxRunMs = s.settings.maxRunMs;
  const current = s.calibration.calibrated ? `${s.calibration.gramsPerSecond.toFixed(2)} g/s` : 'not calibrated';

  return (
    <Card
      title="Calibration"
      subtitle={`Teaches the feeder how much kibble it dispenses per second. Currently ${current}.`}
    >
      {step.value === 'intro' && (
        <div className="space-y-3">
          <ol className="list-decimal space-y-1 pl-5 text-sm text-zinc-300">
            <li>Fill the reservoir with the kibble you’ll use.</li>
            <li>Put an empty cup under the spout (not the cat’s bowl).</li>
            <li>Run the auger, then weigh what came out.</li>
          </ol>
          <div className="flex items-end gap-3">
            <div className="flex-1">
              <Field label="Run for">
                <Select
                  value={String(durationMs.value)}
                  onChange={(v) => (durationMs.value = Number(v))}
                  options={DURATIONS.filter((d) => d <= maxRunMs).map((d) => ({
                    value: String(d),
                    label: formatSeconds(d),
                  }))}
                />
              </Field>
            </div>
            <Button variant="primary" busy={starting.value} disabled={isRunning.value} onClick={start}>
              Start run
            </Button>
          </div>
          <p className="text-xs text-zinc-500">
            Calibration runs don’t count toward the daily limit. Recalibrate after changing the motor settings or the
            kibble.
          </p>
        </div>
      )}

      {step.value === 'running' && (
        <div className="space-y-3">
          <p className="text-zinc-300">
            {runningCalibration
              ? `Running… ${formatSeconds(s.dispensedMs)} of ${formatSeconds(s.targetMs)}`
              : 'Starting…'}
          </p>
          <ProgressBar value={s.targetMs ? s.dispensedMs / s.targetMs : 0} />
          <Button variant="danger" busy={stopping.value} onClick={stop}>
            Stop
          </Button>
        </div>
      )}

      {step.value === 'weigh' && (
        <div className="space-y-3">
          <p className="text-zinc-300">
            The auger ran for {formatSeconds(s.calibration.lastRunMs)}. Weigh the kibble in the cup (without the cup).
          </p>
          <div className="flex items-end gap-3">
            <div className="flex-1">
              <Field label="Weight">
                <NumberInput value={grams.value} onChange={(v) => (grams.value = v)} min={0.1} step={0.1} suffix="g" />
              </Field>
            </div>
            <Button variant="primary" busy={submitting.value} disabled={!(grams.value > 0)} onClick={submit}>
              Save
            </Button>
          </div>
          <Button variant="ghost" onClick={() => (step.value = 'intro')}>
            Start over
          </Button>
        </div>
      )}

      {step.value === 'done' && (
        <div className="space-y-3">
          <p className="text-zinc-300">
            Calibrated: <span className="font-semibold text-amber-400">{result.value?.toFixed(2)} g/s</span>. A{' '}
            {s.settings.mealGrams} g meal now runs the auger for about{' '}
            {formatSeconds((s.settings.mealGrams / (result.value ?? 1)) * 1000)}.
          </p>
          <Button onClick={() => { step.value = 'intro'; grams.value = NaN; }}>Calibrate again</Button>
        </div>
      )}
    </Card>
  );
}
