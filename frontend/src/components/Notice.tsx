import type { ComponentChildren } from 'preact';

interface NoticeProps {
  tone?: 'warn' | 'info';
  children: ComponentChildren;
}

export function Notice({ tone = 'warn', children }: NoticeProps) {
  const style =
    tone === 'warn'
      ? 'border-amber-500/30 bg-amber-500/10 text-amber-200'
      : 'border-sky-500/30 bg-sky-500/10 text-sky-200';
  return <div className={`rounded-xl border px-3 py-2 text-sm ${style}`}>{children}</div>;
}
