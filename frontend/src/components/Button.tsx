import type { ComponentChildren } from 'preact';

type Variant = 'primary' | 'secondary' | 'danger' | 'ghost';

interface ButtonProps {
  children: ComponentChildren;
  onClick?: () => void;
  variant?: Variant;
  busy?: boolean;
  disabled?: boolean;
  type?: 'button' | 'submit';
  className?: string;
  title?: string;
}

const VARIANTS: Record<Variant, string> = {
  primary: 'bg-amber-500 text-zinc-950 hover:bg-amber-400 shadow-md shadow-amber-500/20',
  secondary: 'bg-zinc-800 text-zinc-100 hover:bg-zinc-700 border border-zinc-700',
  danger: 'bg-red-600 text-white hover:bg-red-500 shadow-md shadow-red-600/20',
  ghost: 'text-zinc-400 hover:text-zinc-100 hover:bg-zinc-800',
};

export function Button({
  children,
  onClick,
  variant = 'secondary',
  busy = false,
  disabled = false,
  type = 'button',
  className = '',
  title,
}: ButtonProps) {
  return (
    <button
      type={type}
      title={title}
      onClick={onClick}
      disabled={disabled || busy}
      className={`inline-flex items-center justify-center gap-2 rounded-xl px-4 py-2.5 text-sm font-semibold transition-colors disabled:cursor-not-allowed disabled:opacity-50 ${VARIANTS[variant]} ${className}`}
    >
      {busy && <span className="h-4 w-4 animate-spin rounded-full border-2 border-current border-t-transparent" />}
      {children}
    </button>
  );
}
