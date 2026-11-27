import { defineConfig } from 'vite';
import { viteSingleFile } from 'vite-plugin-singlefile';

export default defineConfig({
  plugins: [viteSingleFile()],
  build: {
    target: 'esnext',
    // Published by GitHub Pages from docs/. Never ../data: that's the device UI.
    outDir: '../docs',
    emptyOutDir: true,
  },
});