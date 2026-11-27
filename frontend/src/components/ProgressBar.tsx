interface ProgressBarProps {
  value: number; // 0..1
  tone?: 'amber' | 'zinc' | 'red';
}

const TONES = { amber: 'bg-amber-500', zinc: 'bg-zinc-500', red: 'bg-red-500' };

export function ProgressBar({ value, tone = 'amber' }: ProgressBarProps) {
  const pct = Math.max(0, Math.min(1, value)) * 100;
  return (
    <div className="h-2 w-full overflow-hidden rounded-full bg-zinc-800">
      <div className={`h-full rounded-full transition-[width] duration-300 ${TONES[tone]}`} style={{ width: `${pct}%` }} />
    </div>
  );
}
