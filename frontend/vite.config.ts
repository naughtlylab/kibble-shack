import { defineConfig } from 'vite';
import preact from '@preact/preset-vite';
import tailwindcss from '@tailwindcss/vite';
import { compression } from 'vite-plugin-compression2';

// `npm run dev` proxies the API and WebSocket to a real feeder.
// Point it elsewhere with DEVICE_URL=http://192.168.1.50 npm run dev
const device = process.env.DEVICE_URL ?? 'http://kibbleshack.local';

export default defineConfig({
  plugins: [
    preact(),
    tailwindcss(),
    compression({
      algorithms: ['gzip'],
      deleteOriginalAssets: false,
    }),
  ],
  server: {
    proxy: {
      '/api': { target: device, changeOrigin: true },
      '/ws': { target: device.replace(/^http/, 'ws'), ws: true, changeOrigin: true },
    },
  },
  build: {
    target: 'esnext',
    outDir: '../data',
    emptyOutDir: true,
  },
});
