import { defineConfig } from 'astro/config';
import tailwindcss from '@tailwindcss/vite';

export default defineConfig({
  site: 'https://bjarneo.github.io',
  base: '/b2d',
  trailingSlash: 'ignore',
  vite: { plugins: [tailwindcss()] },
});
