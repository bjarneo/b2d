#!/usr/bin/env python3
"""Build, run, and monitor headless dedicated b2d servers without a graphics or audio environment.

    python3 tools/server.py build mygame.server -o dist/server --release
    python3 tools/server.py run dist/server --port 7777 --restart --health-port 8080
    python3 tools/server.py status --health-port 8080
"""
import argparse
import http.server
import json
import os
import signal
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.request
from pathlib import Path


def read_proc_rss_bytes(pid):
    try:
        with open(f'/proc/{pid}/statm', 'r', encoding='utf-8') as f:
            parts = f.read().split()
            if len(parts) >= 2:
                return int(parts[1]) * os.sysconf('SC_PAGE_SIZE')
    except OSError:
        pass
    return 0


def cmd_build(args):
    cmd = ['blood', 'build', args.entry]
    if args.release:
        cmd += ['--opt', '3', '--lto', 'thin']
    else:
        cmd += ['--dev']
    cmd += ['-o', str(args.out)]
    print('running:', ' '.join(cmd))
    r = subprocess.run(cmd)
    if r.returncode != 0:
        sys.exit(r.returncode)
    print(f'built headless server: {args.out}')


def cmd_run(args):
    state = {
        'binary': str(args.binary),
        'running': False,
        'pid': 0,
        'restarts': 0,
        'last_exit': None,
        'started_at': time.time(),
        'rss_bytes': 0,
        'uptime_s': 0.0,
    }
    stop_flag = threading.Event()

    if args.health_port:
        class HealthHandler(http.server.BaseHTTPRequestHandler):
            def log_message(self, fmt, *a):
                pass

            def do_GET(self):
                if self.path not in ('/health', '/metrics', '/'):
                    self.send_response(404)
                    self.end_headers()
                    return
                snap = dict(state)
                snap['uptime_s'] = round(time.time() - snap['started_at'], 2)
                if snap['pid'] and snap['running']:
                    snap['rss_bytes'] = read_proc_rss_bytes(snap['pid'])
                body = json.dumps(snap).encode('utf-8')
                self.send_response(200 if snap['running'] else 503)
                self.send_header('Content-Type', 'application/json')
                self.send_header('Content-Length', str(len(body)))
                self.end_headers()
                self.wfile.write(body)

        srv = http.server.ThreadingHTTPServer(('127.0.0.1', args.health_port), HealthHandler)
        threading.Thread(target=srv.serve_forever, daemon=True).start()
        print(f'health monitor listening on http://127.0.0.1:{args.health_port}/health')
    else:
        srv = None

    env = {
        **os.environ,
        'SDL_VIDEO_DRIVER': 'offscreen',
        'SDL_AUDIO_DRIVER': 'dummy',
        'B2D_HEADLESS': '1',
    }
    if args.port:
        env['B2D_PORT'] = str(args.port)

    proc_holder = {'proc': None}

    def on_signal(signum, _frame):
        stop_flag.set()
        p = proc_holder['proc']
        if p and p.poll() is None:
            p.terminate()
            try:
                p.wait(timeout=5)
            except subprocess.TimeoutExpired:
                p.kill()

    signal.signal(signal.SIGINT, on_signal)
    signal.signal(signal.SIGTERM, on_signal)

    backoff = 1.0
    log_fp = open(args.log, 'a', encoding='utf-8') if args.log else None
    try:
        while not stop_flag.is_set():
            cmd = [str(args.binary), *args.extra]
            p = subprocess.Popen(cmd, env=env, stdout=log_fp or sys.stdout, stderr=log_fp or sys.stderr)
            proc_holder['proc'] = p
            state['running'] = True
            state['pid'] = p.pid
            t0 = time.time()
            code = p.wait()
            state['running'] = False
            state['last_exit'] = code
            if stop_flag.is_set() or not args.restart or code == 0:
                sys.exit(code)
            state['restarts'] += 1
            if time.time() - t0 > 30.0:
                backoff = 1.0
            print(f'server exited with {code}, restarting in {backoff:.1f}s', file=sys.stderr)
            stop_flag.wait(backoff)
            backoff = min(backoff * 2.0, 30.0)
    finally:
        if log_fp:
            log_fp.close()
        if srv:
            srv.shutdown()


def cmd_status(args):
    url = f'http://{args.host}:{args.health_port}/health'
    try:
        with urllib.request.urlopen(url, timeout=3.0) as resp:
            data = json.loads(resp.read().decode('utf-8'))
            print(json.dumps(data, indent=2))
            sys.exit(0 if data.get('running') else 1)
    except urllib.error.HTTPError as e:
        raw = e.read().decode('utf-8', errors='replace')
        try:
            print(json.dumps(json.loads(raw), indent=2))
        except Exception:
            print(f'status failed ({url}): HTTP {e.code}', file=sys.stderr)
        sys.exit(1)
    except Exception as e:
        print(f'status failed ({url}): {e}', file=sys.stderr)
        sys.exit(1)


def main():
    p = argparse.ArgumentParser(description='Build, run, and monitor headless b2d dedicated servers.')
    sub = p.add_subparsers(dest='cmd', required=True)

    pb = sub.add_parser('build', help='Compile a headless dedicated server binary.')
    pb.add_argument('entry', help='Blood entry module such as mygame.server')
    pb.add_argument('-o', '--out', type=Path, default=Path('server'), help='Output binary path')
    pb.add_argument('--release', action='store_true', help='Build with optimizations and thin LTO')
    pb.set_defaults(func=cmd_build)

    pr = sub.add_parser('run', help='Run and supervise a headless dedicated server binary.')
    pr.add_argument('binary', type=Path, help='Server binary to execute')
    pr.add_argument('--port', type=int, default=0, help='Set B2D_PORT environment variable')
    pr.add_argument('--restart', action='store_true', help='Restart automatically on non-zero exit')
    pr.add_argument('--health-port', type=int, default=0, help='Serve JSON /health and /metrics on localhost')
    pr.add_argument('--log', type=Path, help='Append stdout and stderr to this file')
    pr.add_argument('extra', nargs='*', help='Extra arguments passed to the server binary')
    pr.set_defaults(func=cmd_run)

    ps = sub.add_parser('status', help='Query a running server health endpoint.')
    ps.add_argument('--host', default='127.0.0.1')
    ps.add_argument('--health-port', type=int, default=8080)
    ps.set_defaults(func=cmd_status)

    args = p.parse_args()
    args.func(args)


if __name__ == '__main__':
    main()
