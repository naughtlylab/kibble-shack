import { Icon, Toasts, type IconName } from './components/index.ts';
import { live, online, tab, type Tab } from './state.ts';
import { HistoryView } from './views/HistoryView.tsx';
import { HomeView } from './views/HomeView.tsx';
import { ScheduleView } from './views/ScheduleView.tsx';
import { SetupView } from './views/SetupView.tsx';

const TABS: { id: Tab; label: string; icon: IconName }[] = [
  { id: 'home', label: 'Home', icon: 'home' },
  { id: 'schedule', label: 'Schedule', icon: 'clock' },
  { id: 'history', label: 'History', icon: 'list' },
  { id: 'setup', label: 'Setup', icon: 'settings' },
];

export function App() {
  return (
    <div className="min-h-screen bg-zinc-950 text-zinc-100">
      <Toasts />
      {/* Safe-area insets keep content clear of the notch when running full screen. */}
      <div className="mx-auto max-w-md px-4 pt-[calc(env(safe-area-inset-top)+1.25rem)] pb-28">
        <header className="mb-5 flex items-center justify-between">
          <h1 className="text-xl font-bold tracking-tight">
            Kibble <span className="text-amber-400">Shack</span>
          </h1>
          <ConnectionBadge />
        </header>

        <main>
          {tab.value === 'home' && <HomeView />}
          {tab.value === 'schedule' && <ScheduleView />}
          {tab.value === 'history' && <HistoryView />}
          {tab.value === 'setup' && <SetupView />}
        </main>
      </div>
      <TabBar />
    </div>
  );
}

function ConnectionBadge() {
  const [text, style] = !online.value
    ? ['Offline', 'bg-red-500/10 text-red-400 border-red-500/20']
    : live.value
      ? ['Live', 'bg-emerald-500/10 text-emerald-400 border-emerald-500/20']
      : ['Connecting', 'bg-zinc-500/10 text-zinc-400 border-zinc-500/20'];
  return <span className={`rounded-full border px-2.5 py-1 text-xs font-medium ${style}`}>{text}</span>;
}

function TabBar() {
  return (
    <nav className="fixed inset-x-0 bottom-0 border-t border-zinc-800 bg-zinc-950/95 pb-[env(safe-area-inset-bottom)] backdrop-blur">
      <div className="mx-auto grid max-w-md grid-cols-4">
        {TABS.map((t) => {
          const active = tab.value === t.id;
          return (
            <button
              key={t.id}
              onClick={() => (tab.value = t.id)}
              aria-current={active ? 'page' : undefined}
              className={`flex flex-col items-center gap-1 py-2.5 text-xs font-medium ${
                active ? 'text-amber-400' : 'text-zinc-500 hover:text-zinc-300'
              }`}
            >
              <Icon name={t.icon} />
              {t.label}
            </button>
          );
        })}
      </div>
    </nav>
  );
}
