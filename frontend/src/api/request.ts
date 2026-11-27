export class ApiError extends Error {
  status: number;
  /** Machine-readable reason from the firmware, e.g. "too_soon". */
  reason?: string;

  constructor(status: number, message: string, reason?: string) {
    super(message);
    this.status = status;
    this.reason = reason;
    this.name = 'ApiError';
  }
}

async function fetchJson<T>(url: string, config: RequestInit = {}): Promise<T> {
  const headers = {
    'Content-Type': 'application/json',
    ...config.headers,
  };

  const response = await fetch(url, { ...config, headers });
  const contentType = response.headers.get('content-type') ?? '';
  const isJson = contentType.includes('application/json');

  if (!response.ok) {
    // The firmware answers errors with {"status": "error", "error": "..."}.
    let reason: string | undefined;
    if (isJson) {
      try {
        const body = (await response.json()) as { error?: string };
        reason = body.error;
      } catch {
        // fall through to the generic message
      }
    }
    throw new ApiError(response.status, reason ?? `HTTP ${response.status}`, reason);
  }

  if (response.status === 204) {
    return null as T;
  }
  if (isJson) {
    return (await response.json()) as T;
  }
  return (await response.text()) as unknown as T;
}

export const request = {
  get: <TData>(url: string, config?: RequestInit) =>
    fetchJson<TData>(url, { ...config, method: 'GET' }),

  // The firmware's JSON routes need a body, so POST/PUT default to {}.
  post: <TData, TBody = unknown>(url: string, body?: TBody, config?: RequestInit) =>
    fetchJson<TData>(url, { ...config, method: 'POST', body: JSON.stringify(body ?? {}) }),

  put: <TData, TBody = unknown>(url: string, body?: TBody, config?: RequestInit) =>
    fetchJson<TData>(url, { ...config, method: 'PUT', body: JSON.stringify(body ?? {}) }),

  delete: <TData>(url: string, config?: RequestInit) =>
    fetchJson<TData>(url, { ...config, method: 'DELETE' }),
};
