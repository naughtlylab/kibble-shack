export interface SensorData {
  temperature: number;
  humidity: number;
  status: 'Connected' | 'Disconnected' | 'Error';
}

export interface LedControlRequest {
  state: boolean;
}

export interface ApiResponse {
  status: 'ok' | 'error';
  message?: string;
}