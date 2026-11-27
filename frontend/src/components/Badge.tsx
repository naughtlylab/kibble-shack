export interface IBadgeProps {
  title: string
  value: string
}
export function Badge({ title, value }: IBadgeProps) {
  return (
    <div className="bg-zinc-900/60 rounded-xl p-3 border border-zinc-700/50">
      <p className="text-xs font-semibold uppercase text-zinc-400">{title}</p>
      <p className="text-2xl font-extrabold text-white mt-1">
        {value}
      </p>
    </div>
  )
}