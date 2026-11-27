import { api } from '../../api/feeder.ts';
import { Button } from '../../components/index.ts';
import { useAction } from '../../lib/useAction.ts';
import { isRunning, refreshStatus, settings } from '../../state.ts';
import { SettingsCard } from './SettingsCard.tsx';

const JOG_MS = 1000;
const HOLD_MS = 3000;

/** Motor tuning: stop point, direction and anti-jam pulses, with jog buttons to test them. */
export function MotorCard() {
  const s = settings.value;
  const [jog, jogging] = useAction(async (speed: number, durationMs: number) => {
    await api.jog(speed, durationMs);
    await refreshStatus();
  });

  if (!s) return null;
  const direction = Math.sign(s.feedSpeed) || -1;

  return (
    <SettingsCard
      title="Motor"
      subtitle="Test with the buttons first, then save. Changing these changes how much is dispensed, so recalibrate afterwards."
      fields={[
        {
          key: 'stopPulseUs',
          label: 'Stop point',
          suffix: 'µs',
          min: 1000,
          max: 2000,
          step: 5,
          hint: 'Adjust until the servo is still during “Hold still”.',
        },
        {
          key: 'feedSpeed',
          label: 'Feed speed',
          suffix: '%',
          min: -100,
          max: 100,
          step: 5,
          hint: 'The sign sets which way the auger turns to dispense.',
        },
        { key: 'pulseForwardMs', label: 'Forward pulse', suffix: 's', scale: 1000, min: 0.2, max: 10, step: 0.1 },
        {
          key: 'pulseReverseMs',
          label: 'Anti-jam reverse',
          suffix: 's',
          scale: 1000,
          min: 0,
          max: 2,
          step: 0.05,
          hint: '0 turns it off.',
        },
      ]}
    >
      <div className="mt-4 flex flex-wrap gap-2">
        <Button busy={jogging.value} disabled={isRunning.value} onClick={() => jog(0, HOLD_MS)}>
          Hold still (3 s)
        </Button>
        <Button busy={jogging.value} disabled={isRunning.value} onClick={() => jog(direction * 50, JOG_MS)}>
          Jog dispense way
        </Button>
        <Button busy={jogging.value} disabled={isRunning.value} onClick={() => jog(-direction * 50, JOG_MS)}>
          Jog reverse
        </Button>
      </div>
      <p className="mt-2 text-xs text-zinc-500">
        The jog buttons use the saved settings, not unsaved changes. Forward jogs count toward the daily limit.
      </p>
    </SettingsCard>
  );
}
