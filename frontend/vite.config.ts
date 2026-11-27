import { defineConfig } from 'vite';
import preact from '@preact/preset-vite';
import tailwindcss from '@tailwindcss/vite';
import { compression } from 'vite-plugin-compression2';

export default defineConfig({
  plugins: [
    preact(),
    tailwindcss(),
    compression({
      algorithms: ['gzip'],
      deleteOriginalAssets: false,
    }),
  ],
    build: {
    target: 'esnext',
    outDir: '../data',
    emptyOutDir: true,
  },
});