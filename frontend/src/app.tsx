import { type JSX } from 'preact';
import { ledState, sensorData, toggleLed } from './state.ts';
import { Badge } from './components/Badge.tsx';

export function App(): JSX.Element {
  return (
    <div className="min-h-screen bg-zinc-950 text-zinc-100 flex flex-col p-2 md:p-0">
      <div className="bg-zinc-900 rounded-2xl p-6 shadow-xl border border-zinc-700">

        {/* Header */}
        <div className="flex justify-between items-center mb-6 gap-2">
          <h1 className="text-xl font-bold tracking-wide">ESP32 Dashboard</h1>
          <span className="text-xs px-2.5 py-1 rounded-full bg-emerald-500/10 text-emerald-400 font-medium border border-emerald-500/20">
            {sensorData.value.status}
          </span>
        </div>

        {/* Telemetry Display */}
        <div className="grid grid-cols-2 gap-3 mb-6">
          <Badge title="Temperature" value={sensorData.value.temperature.toString()} />
          <Badge title="Humidity" value={sensorData.value.humidity.toString()} />
        </div>

        {/* Action Button */}
        <button
          onClick={toggleLed}
          className={`w-full py-3 px-4 rounded-xl font-semibold transition-all duration-200 shadow-md ${ledState.value
              ? 'bg-amber-500 hover:bg-amber-400 text-zinc-950 shadow-amber-500/20'
              : 'bg-emerald-600 hover:bg-zinc-600 text-zinc-200'
            }`}
        >
          LED status: <span className="uppercase">{ledState.value ? 'ON' : 'OFF'}</span>
        </button>

      </div>
    </div>
  );
}