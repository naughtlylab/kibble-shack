import { useEffect } from 'preact/hooks';

import { refreshClock } from '../state.ts';
import { CalibrationCard } from './setup/CalibrationCard.tsx';
import { ClockCard } from './setup/ClockCard.tsx';
import { MotorCard } from './setup/MotorCard.tsx';
import { SettingsCard } from './setup/SettingsCard.tsx';

export function SetupView() {
  useEffect(() => {
    refreshClock();
  }, []);

  return (
    <div className="space-y-4">
      <CalibrationCard />
      <SettingsCard
        title="Portions"
        subtitle="What the Meal and Snack buttons dispense."
        fields={[
          { key: 'mealGrams', label: 'Meal', suffix: 'g', min: 1, max: 500 },
          { key: 'snackGrams', label: 'Snack', suffix: 'g', min: 1, max: 500 },
        ]}
      />
      <ClockCard />
      <SettingsCard
        title="Safety limits"
        subtitle="Enforced by the feeder itself, for manual and scheduled feeds alike. Limits are in motor run time, so a wrong calibration can’t get around them."
        fields={[
          { key: 'maxRunMs', label: 'Longest single feed', suffix: 's', scale: 1000, min: 1, max: 60, step: 1 },
          { key: 'dailyMaxMs', label: 'Daily maximum', suffix: 's', scale: 1000, min: 1, max: 600, step: 1 },
          {
            key: 'minIntervalMs',
            label: 'Minimum gap',
            suffix: 's',
            scale: 1000,
            min: 0,
            max: 86400,
            step: 1,
            hint: 'Between the end of one feed and the next.',
          },
        ]}
      />
      <MotorCard />
    </div>
  );
}
