import { toasts } from '../state.ts';

export function Toasts() {
  return (
    <div className="pointer-events-none fixed inset-x-0 top-[calc(env(safe-area-inset-top)+0.75rem)] z-50 flex flex-col items-center gap-2 px-4">
      {toasts.value.map((t) => (
        <div
          key={t.id}
          role="status"
          className={`pointer-events-auto max-w-md rounded-xl px-4 py-2.5 text-sm font-medium shadow-lg ${
            t.kind === 'error' ? 'bg-red-600 text-white' : 'bg-zinc-100 text-zinc-900'
          }`}
        >
          {t.text}
        </div>
      ))}
    </div>
  );
}
