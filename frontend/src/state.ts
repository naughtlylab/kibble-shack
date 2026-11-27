import { signal, computed, Signal } from '@preact/signals';
import type { SensorData, ApiResponse } from './types';

// Typed Signals
export const ledState: Signal<boolean> = signal(false);
export const sensorData: Signal<SensorData> = signal({
  temperature: 0.0,
  humidity: 0.0,
  status: 'Connected',
});

// Computed Signals retain type safety automatically
export const tempFahrenheit = computed<string>(() => 
  (sensorData.value.temperature * 9 / 5 + 32).toFixed(1)
);

// Type-safe HTTP request to ESP32
export async function toggleLed(): Promise<void> {
  const nextState = !ledState.value;
  try {
    const res = await fetch('/api/led', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ state: nextState }),
    });

    if (!res.ok) throw new Error(`HTTP error ${res.status}`);

    const data: ApiResponse = await res.json();
    if (data.status === 'ok') {
      ledState.value = nextState;
    }
  } catch (err) {
    sensorData.value = { ...sensorData.value, status: 'Error' };
  }
}