import { useSignal } from '@preact/signals';
import { useEffect } from 'preact/hooks';

export interface QueryOptions {
  /** Auto-refetch interval in milliseconds */
  pollInterval?: number;
  /** Set to false to disable auto-fetching on mount */
  enabled?: boolean;
}

export interface QueryResult<T> {
  data: ReturnType<typeof useSignal<T | null>>;
  loading: ReturnType<typeof useSignal<boolean>>;
  error: ReturnType<typeof useSignal<Error | null>>;
  refetch: () => Promise<void>;
}

export interface MutationResult<TData, TVariables> {
  data: ReturnType<typeof useSignal<TData | null>>;
  loading: ReturnType<typeof useSignal<boolean>>;
  error: ReturnType<typeof useSignal<Error | null>>;
  mutate: (variables: TVariables) => Promise<TData | null>;
}

/**
 * Generic hook executing a custom query function with optional polling support.
 */
export function useQuery<T>(
  queryFn: () => Promise<T>,
  options: QueryOptions = {}
): QueryResult<T> {
  const { pollInterval, enabled = true } = options;

  const data = useSignal<T | null>(null);
  const loading = useSignal<boolean>(enabled);
  const error = useSignal<Error | null>(null);

  const fetchData = async () => {
    loading.value = true;
    error.value = null;

    try {
      const result = await queryFn();
      data.value = result;
    } catch (err) {
      error.value = err instanceof Error ? err : new Error(String(err));
    } finally {
      loading.value = false;
    }
  };

  useEffect(() => {
    if (!enabled) return;

    fetchData();

    if (pollInterval && pollInterval > 0) {
      const timer = setInterval(fetchData, pollInterval);
      return () => clearInterval(timer);
    }
  }, [pollInterval, enabled]);

  return { data, loading, error, refetch: fetchData };
}

/**
 * Generic hook executing a custom mutation function.
 */
export function useMutation<TData = unknown, TVariables = void>(
  mutationFn: (variables: TVariables) => Promise<TData>
): MutationResult<TData, TVariables> {
  const data = useSignal<TData | null>(null);
  const loading = useSignal<boolean>(false);
  const error = useSignal<Error | null>(null);

  const mutate = async (variables: TVariables): Promise<TData | null> => {
    loading.value = true;
    error.value = null;

    try {
      const result = await mutationFn(variables);
      data.value = result;
      return result;
    } catch (err) {
      const e = err instanceof Error ? err : new Error(String(err));
      error.value = e;
      return null;
    } finally {
      loading.value = false;
    }
  };

  return { data, loading, error, mutate };
}