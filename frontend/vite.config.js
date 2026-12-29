import { resolve } from 'node:path';
import { defineConfig } from 'vite';

export default defineConfig({
  server: { proxy: { '/api': 'http://127.0.0.1:5000' } },
  esbuild: { jsx: 'automatic' },
  build: {
    rollupOptions: {
      input: {
        dashboard: resolve(import.meta.dirname, 'index.html'),
        allocation: resolve(import.meta.dirname, 'allocation.html'),
      },
    },
  },
});
