export class ApiError extends Error {
  status: number;

  constructor(status: number, message: string) {
    super(message);
    this.status = status;
    this.name = 'ApiError';
  }
}

async function fetchJson<T>(url: string, config: RequestInit = {}): Promise<T> {
  const headers = {
    'Content-Type': 'application/json',
    ...config.headers,
  };

  const response = await fetch(url, { ...config, headers });

  if (!response.ok) {
    throw new ApiError(response.status, `HTTP ${response.status}: ${response.statusText}`);
  }

  // Handle empty bodies (e.g., 204 No Content)
  if (response.status === 204) {
    return null as T;
  }

  const contentType = response.headers.get('content-type');
  if (contentType && contentType.includes('application/json')) {
    return (await response.json()) as T;
  }

  return (await response.text()) as unknown as T;
}

export const request = {
  get: <TData>(url: string, config?: RequestInit) =>
    fetchJson<TData>(url, { ...config, method: 'GET' }),

  post: <TData, TBody = unknown>(url: string, body?: TBody, config?: RequestInit) =>
    fetchJson<TData>(url, {
      ...config,
      method: 'POST',
      body: body !== undefined ? JSON.stringify(body) : undefined,
    }),

  put: <TData, TBody = unknown>(url: string, body?: TBody, config?: RequestInit) =>
    fetchJson<TData>(url, {
      ...config,
      method: 'PUT',
      body: body !== undefined ? JSON.stringify(body) : undefined,
    }),

  patch: <TData, TBody = unknown>(url: string, body?: TBody, config?: RequestInit) =>
    fetchJson<TData>(url, {
      ...config,
      method: 'PATCH',
      body: body !== undefined ? JSON.stringify(body) : undefined,
    }),

  delete: <TData>(url: string, config?: RequestInit) =>
    fetchJson<TData>(url, { ...config, method: 'DELETE' }),
};