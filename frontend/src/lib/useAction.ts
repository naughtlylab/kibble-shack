import { useSignal, type Signal } from '@preact/signals';

import { attempt } from '../state.ts';

/**
 * Wraps an async action for a button: ignores clicks while it runs and reports
 * failures as an error toast. Returns the runner and a `busy` signal.
 */
export function useAction<A extends unknown[]>(
  action: (...args: A) => Promise<unknown>,
  success?: string,
): [(...args: A) => Promise<boolean>, Signal<boolean>] {
  const busy = useSignal(false);
  const run = async (...args: A): Promise<boolean> => {
    if (busy.value) return false;
    busy.value = true;
    try {
      return await attempt(() => action(...args), success);
    } finally {
      busy.value = false;
    }
  };
  return [run, busy];
}
