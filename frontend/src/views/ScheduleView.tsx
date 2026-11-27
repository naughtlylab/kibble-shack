import { useSignal } from '@preact/signals';
import { useEffect } from 'preact/hooks';

import { api } from '../api/feeder.ts';
import { Button, Card, Field, Icon, Notice, NumberInput, TextInput, Toggle } from '../components/index.ts';
import { useAction } from '../lib/useAction.ts';
import { clock, refreshClock, refreshSchedule, refreshStatus, schedule, status } from '../state.ts';
import type { ScheduleSlot } from '../types.ts';

const MAX_SLOTS = 8;

async function afterChange(): Promise<void> {
  await Promise.all([refreshSchedule(), refreshStatus()]);
}

export function ScheduleView() {
  useEffect(() => {
    refreshSchedule();
    refreshClock();
  }, []);

  const data = schedule.value;
  const today = clock.value?.localTime?.slice(0, 10) ?? null;

  return (
    <div className="space-y-4">
      {data && !data.clockSynced && (
        <Notice tone="info">The clock hasn’t synced yet. Meals wait until it has.</Notice>
      )}
      {status.value && !status.value.calibration.calibrated && (
        <Notice>Scheduled meals are skipped until the feeder is calibrated (Setup).</Notice>
      )}

      <Card
        title="Daily meals"
        subtitle="Each meal runs once a day. If the feeder is off or offline at meal time, that meal is skipped, not made up later."
      >
        {!data ? (
          <p className="text-zinc-400">Loading…</p>
        ) : data.slots.length === 0 ? (
          <p className="text-zinc-400">No meals scheduled yet.</p>
        ) : (
          <ul className="divide-y divide-zinc-800">
            {data.slots.map((slot) => (
              <SlotRow key={slot.id} slot={slot} today={today} />
            ))}
          </ul>
        )}
      </Card>

      {data && data.slots.length < MAX_SLOTS && <AddSlotCard />}
    </div>
  );
}

function SlotRow({ slot, today }: { slot: ScheduleSlot; today: string | null }) {
  const time = useSignal(slot.time);
  const grams = useSignal(slot.grams);
  const dirty = time.value !== slot.time || grams.value !== slot.grams;

  // Follow changes made elsewhere (another browser, a save).
  useEffect(() => {
    time.value = slot.time;
    grams.value = slot.grams;
  }, [slot.time, slot.grams]);

  const [save, saving] = useAction(async () => {
    await api.updateSlot({ id: slot.id, time: time.value, grams: grams.value });
    await afterChange();
  }, 'Meal updated');
  const [toggle, toggling] = useAction(async (enabled: boolean) => {
    await api.updateSlot({ id: slot.id, enabled });
    await afterChange();
  });
  const [remove, removing] = useAction(async () => {
    await api.deleteSlot(slot.id);
    await afterChange();
  }, 'Meal removed');

  const ranToday = today !== null && slot.lastRunDate === today;
  const state = !slot.enabled ? 'Off' : ranToday ? 'Done for today' : slot.lastRunDate ? `Last: ${slot.lastRunDate}` : 'Not run yet';

  return (
    <li className="py-3">
      <div className="flex items-center gap-2">
        {/* Wide enough for 12-hour locales, which add AM/PM. */}
        <div className="min-w-0 flex-1">
          <TextInput type="time" value={time.value} onChange={(v) => (time.value = v)} />
        </div>
        <div className="w-20 shrink-0">
          <NumberInput value={grams.value} onChange={(v) => (grams.value = v)} min={1} max={500} suffix="g" />
        </div>
        <div className="flex shrink-0 items-center gap-1">
          <Toggle
            label={`Meal at ${slot.time}`}
            checked={slot.enabled}
            disabled={toggling.value}
            onChange={toggle}
          />
          <Button
            variant="ghost"
            className="px-2"
            title="Remove"
            busy={removing.value}
            onClick={() => {
              if (window.confirm(`Remove the ${slot.time} meal?`)) remove();
            }}
          >
            <Icon name="trash" className="h-4 w-4" />
          </Button>
        </div>
      </div>
      <div className="mt-1.5 flex items-center justify-between">
        <span className={`text-xs ${ranToday ? 'text-emerald-400' : 'text-zinc-500'}`}>{state}</span>
        {dirty && (
          <div className="flex gap-2">
            <Button
              variant="ghost"
              className="px-2 py-1"
              onClick={() => {
                time.value = slot.time;
                grams.value = slot.grams;
              }}
            >
              Cancel
            </Button>
            <Button
              variant="primary"
              className="px-3 py-1"
              busy={saving.value}
              disabled={!time.value || !(grams.value >= 1 && grams.value <= 500)}
              onClick={save}
            >
              Save
            </Button>
          </div>
        )}
      </div>
    </li>
  );
}

function AddSlotCard() {
  const time = useSignal('07:30');
  const grams = useSignal(status.value?.settings.mealGrams ?? 25);

  const [add, adding] = useAction(async () => {
    await api.addSlot({ time: time.value, grams: grams.value });
    await afterChange();
  }, 'Meal added');

  return (
    <Card title="Add a meal">
      <div className="flex items-end gap-2">
        <div className="min-w-0 flex-1">
          <Field label="Time">
            <TextInput type="time" value={time.value} onChange={(v) => (time.value = v)} />
          </Field>
        </div>
        <div className="w-24 shrink-0">
          <Field label="Amount">
            <NumberInput value={grams.value} onChange={(v) => (grams.value = v)} min={1} max={500} suffix="g" />
          </Field>
        </div>
        <Button
          variant="primary"
          className="shrink-0"
          busy={adding.value}
          disabled={!time.value || !(grams.value >= 1 && grams.value <= 500)}
          onClick={add}
        >
          <Icon name="plus" className="h-4 w-4" /> Add
        </Button>
      </div>
      <p className="mt-2 text-xs text-zinc-500">A meal added after its time today starts tomorrow.</p>
    </Card>
  );
}
