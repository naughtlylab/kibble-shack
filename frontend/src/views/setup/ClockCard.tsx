import { useSignal } from '@preact/signals';
import { useEffect } from 'preact/hooks';

import { api } from '../../api/feeder.ts';
import { Button, Card, Field, Select, TextInput } from '../../components/index.ts';
import { browserPreset, TIME_ZONES } from '../../lib/timezones.ts';
import { useAction } from '../../lib/useAction.ts';
import { clock, refreshClock } from '../../state.ts';

const CUSTOM = 'custom';

export function ClockCard() {
  const info = clock.value;
  const choice = useSignal<string>('');
  const custom = useSignal('');

  // Start from the device's zone (or "custom" if it isn't a preset).
  useEffect(() => {
    if (!info) return;
    const preset = TIME_ZONES.find((z) => z.tz === info.timeZone);
    choice.value = preset ? preset.tz : CUSTOM;
    custom.value = info.timeZone;
  }, [info?.timeZone]);

  const [save, saving] = useAction(async () => {
    await api.setTimeZone(choice.value === CUSTOM ? custom.value.trim() : choice.value);
    // The device applies it on its next loop tick.
    setTimeout(refreshClock, 300);
  }, 'Time zone saved');

  if (!info) return null;

  const selected = choice.value === CUSTOM ? custom.value.trim() : choice.value;
  const suggestion = browserPreset();

  return (
    <Card
      title="Clock"
      subtitle={
        info.synced
          ? `Device time: ${info.localTime?.replace('T', ' ').slice(0, 16)}`
          : 'Not synced yet. The feeder gets the time from the internet once it’s on Wi-Fi.'
      }
    >
      <div className="space-y-3">
        <Field label="Time zone">
          <Select
            value={choice.value}
            onChange={(v) => (choice.value = v)}
            options={[
              ...TIME_ZONES.map((z) => ({ value: z.tz, label: z.label })),
              { value: CUSTOM, label: 'Custom (POSIX TZ string)…' },
            ]}
          />
        </Field>
        {choice.value === CUSTOM && (
          <Field label="POSIX TZ string" hint="For example CET-1CEST,M3.5.0,M10.5.0/3">
            <TextInput value={custom.value} onChange={(v) => (custom.value = v)} placeholder="UTC0" />
          </Field>
        )}
        <div className="flex flex-wrap items-center justify-between gap-2">
          {suggestion && suggestion.tz !== info.timeZone ? (
            <button className="text-sm text-amber-400 underline" onClick={() => (choice.value = suggestion.tz)}>
              Use this browser’s zone ({suggestion.label})
            </button>
          ) : (
            <span />
          )}
          <Button
            variant="primary"
            busy={saving.value}
            disabled={!selected || selected === info.timeZone}
            onClick={save}
          >
            Save
          </Button>
        </div>
      </div>
    </Card>
  );
}
