// The clock's web page: one page, built into one index.html.
//
//   npm run dev        the page with the sample answers in mock/, no clock
//                      needed: GET routes answer from mock/, POSTs answer ok
//   npm run dev:clock  the page on a real clock: every API call is forwarded
//                      to it, the PIN session through it, nothing flashed
//   npm run build      dist/index.html, everything inlined, and its gzipped size
import fs from 'node:fs';
import path from 'node:path';
import { defineConfig, loadEnv } from 'vite';
import tailwindcss from '@tailwindcss/vite';
import { viteSingleFile } from 'vite-plugin-singlefile';

const MOCK_DIR = path.resolve('mock');
const STARTED = Date.now();

// Answers the API from the files in mock/, as the clock would. A POST
// changes nothing and answers the way the clock answers a change it took.
function mockClock() {
  return {
    name: 'mock-clock',
    configureServer(server) {
      // The sample state says "live": false, so the page should not ask for
      // the socket. If it does, it is turned away, as a D1 mini does.
      server.httpServer?.on('upgrade', (req, socket) => {
        if (!req.url.startsWith('/api/live')) return;
        // A page closed while it is answered resets the socket. Without a
        // handler, that error would stop this server.
        socket.on('error', () => {});
        socket.end('HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\n\r\n');
      });
      server.middlewares.use((req, res, next) => {
        const url = new URL(req.url, 'http://clock');
        if (!url.pathname.startsWith('/api')) return next();
        if (req.method !== 'GET') {
          res.setHeader('Content-Type', 'text/plain');
          res.end('ok (mock)');
          return;
        }
        const index = JSON.parse(fs.readFileSync(path.join(MOCK_DIR, 'index.json'), 'utf8'));
        const entry = index[url.pathname];
        if (!entry) {
          res.statusCode = 404;
          res.setHeader('Content-Type', 'text/plain');
          res.end(`No sample answer for ${url.pathname} in mock/.`);
          return;
        }
        res.setHeader('Content-Type', entry.type);
        res.setHeader('Cache-Control', 'no-store');
        let body = fs.readFileSync(path.join(MOCK_DIR, entry.file), 'utf8');
        // The sample time moves on with the server's own clock, as a real
        // clock's does, so the page's time does not jump back at each read.
        if (url.pathname === '/api/state') {
          const s = JSON.parse(body);
          if (s.utc > 0) s.utc += Math.floor((Date.now() - STARTED) / 1000);
          body = JSON.stringify(s);
        }
        res.end(body);
      });
    },
  };
}

// Preact's JSX, not React's.
const JSX = { runtime: 'automatic', importSource: 'preact' };

export default defineConfig(({ mode }) => {
  // Only CLOCK is read from the environment and from .env files, so no other
  // value in them can reach this config.
  const env = loadEnv(mode, process.cwd(), 'CLOCK');
  const clock = env.CLOCK || 'http://gps-clock.local';
  const live = mode === 'clock';
  return {
    plugins: [tailwindcss(), viteSingleFile(), ...(live ? [] : [mockClock()])],
    oxc: { jsx: JSX },
    // The dev server's first scan of the imports has its own JSX setting.
    optimizeDeps: { rolldownOptions: { transform: { jsx: JSX } } },
    server: {
      proxy: live
        ? {
            '/api': {
              target: clock,
              changeOrigin: true,
              ws: true,
              // The clock refuses any Origin but its own, and here it is localhost. One with none is taken.
              configure(proxy) {
                proxy.on('proxyReq', (req) => req.removeHeader('origin'));
                proxy.on('proxyReqWs', (req) => req.removeHeader('origin'));
              },
            },
          }
        : undefined,
    },
    build: { target: 'es2020' },
  };
});
