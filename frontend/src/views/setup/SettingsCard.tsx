import { useSignal } from '@preact/signals';
import { useEffect } from 'preact/hooks';
import type { ComponentChildren } from 'preact';

import { api } from '../../api/feeder.ts';
import { Button, Card, Field, NumberInput } from '../../components/index.ts';
import { useAction } from '../../lib/useAction.ts';
import { refreshStatus, settings } from '../../state.ts';
import type { FeederSettings } from '../../types.ts';

export interface SettingField {
  key: keyof FeederSettings;
  label: string;
  suffix?: string;
  /** Shown value = stored value / scale (e.g. 1000 to show ms as seconds). */
  scale?: number;
  min?: number;
  max?: number;
  step?: number;
  hint?: ComponentChildren;
}

interface SettingsCardProps {
  title: string;
  subtitle?: ComponentChildren;
  fields: SettingField[];
  children?: ComponentChildren;
}

/** A card of numeric settings with a single Save button that sends only what changed. */
export function SettingsCard({ title, subtitle, fields, children }: SettingsCardProps) {
  const current = settings.value;
  const draft = useSignal<Partial<FeederSettings>>({});

  // Reset the draft when the device's settings change.
  useEffect(() => {
    draft.value = {};
  }, [current]);

  const [save, saving] = useAction(async () => {
    await api.updateSettings(draft.value);
    draft.value = {};
    await refreshStatus();
  }, 'Settings saved');

  if (!current) return null;

  const valueOf = (f: SettingField) => (draft.value[f.key] ?? current[f.key]) / (f.scale ?? 1);
  const dirty = Object.keys(draft.value).length > 0;
  const valid = fields.every((f) => Number.isFinite(valueOf(f)));

  return (
    <Card title={title} subtitle={subtitle}>
      <div className="grid grid-cols-2 gap-3">
        {fields.map((f) => (
          <Field key={f.key} label={f.label} hint={f.hint}>
            <NumberInput
              value={valueOf(f)}
              suffix={f.suffix}
              min={f.min}
              max={f.max}
              step={f.step}
              onChange={(v) => {
                const stored = f.scale ? Math.round(v * f.scale) : v;
                const next = { ...draft.value };
                if (stored === current[f.key]) delete next[f.key];
                else next[f.key] = stored;
                draft.value = next;
              }}
            />
          </Field>
        ))}
      </div>
      {children}
      {dirty && (
        <div className="mt-4 flex justify-end gap-2">
          <Button variant="ghost" onClick={() => (draft.value = {})}>
            Cancel
          </Button>
          <Button variant="primary" busy={saving.value} disabled={!valid} onClick={save}>
            Save
          </Button>
        </div>
      )}
    </Card>
  );
}
