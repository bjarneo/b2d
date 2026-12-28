#!/usr/bin/env python3
"""Hardened dual-stack UDP + WebSocket rendezvous, NAT hole-punch introducer,
public room browser, and encrypted-packet relay for b2d.

Supports native IPv4/IPv6 UDP peers AND WebAssembly browser peers (RFC 6455 WebSocket,
zero external dependencies) playing together in the same end-to-end encrypted rooms.

Usage:
    python3 tools/relay.py [--host ::] [--port 28709] [--ws-port 28710]

Protocol (prefix byte 0xB5):
    1 R_HOST    : [0xB5, 1, game_tag(8), code(6)]
                  optional public lobby tail: [flags(1), max_players(1), players(1), name_len(1), name...]
                  -> replies R_HOSTED: [0xB5, 2, code(6), pub_ip(4), pub_port(2)]
    3 R_JOIN    : [0xB5, 3, game_tag(8), code(6)]
                  -> sends R_PEER [0xB5, 4, code(6), peer_ip(4), peer_port(2)] to both host and guest,
                     and binds guest to the room for relay fallback.
    6 R_FORWARD : [0xB5, 6, code(6), dst_ip(4), dst_port(2), payload...]
                  -> forwards [0xB5, 6, code(6), src_ip(4), src_port(2), payload...] to dst (or host if dst == 0).
    7 R_LIST    : [0xB5, 7, game_tag(8)]
                  -> replies R_ROOMS [0xB5, 8, count(1), (code(6), players(1), max_players(1), name_len(1), name)...]
"""
import argparse, asyncio, base64, hashlib, socket, struct, time

MAGIC = 0xB5
R_HOST, R_HOSTED, R_JOIN, R_PEER, R_PUNCH, R_FORWARD, R_LIST, R_ROOMS = 1, 2, 3, 4, 5, 6, 7, 8
ROOM_TTL = 45.0
WS_GUID = '258EAFA5-E914-47DA-95CA-C5AB0DC85B11'
SYNTH_BASE = 0xC6120001  # RFC 2544 198.18.0.0/15 non-routable virtual peer IDs (IPv6 + WebSocket)


class RateLimiter:
    """Per-IP token bucket limiting packets/sec and bytes/sec."""
    def __init__(self, pps=400.0, bps=512_000.0):
        self.pps = pps
        self.bps = bps
        self.buckets = {}  # ip -> [last_t, pkt_tok, byte_tok]

    def allow(self, ip, nbytes, now):
        b = self.buckets.get(ip)
        if not b:
            if len(self.buckets) > 8192:
                # Evict stale buckets
                stale = [k for k, v in self.buckets.items() if now - v[0] > 30.0]
                for k in stale:
                    del self.buckets[k]
            b = [now, self.pps, self.bps]
            self.buckets[ip] = b
        dt = max(0.0, min(2.0, now - b[0]))
        b[0] = now
        b[1] = min(self.pps, b[1] + dt * self.pps)
        b[2] = min(self.bps, b[2] + dt * self.bps)
        if b[1] < 1.0 or b[2] < nbytes:
            return False
        b[1] -= 1.0
        b[2] -= nbytes
        return True


class RelayCore:
    def __init__(self, max_rooms=2048, pps=400.0, bps=512_000.0):
        self.rooms = {}          # code(bytes6) -> dict
        self.max_rooms = max_rooms
        self.limiter = RateLimiter(pps=pps, bps=bps)
        self.synth_seq = 0
        self.ep_to_id = {}       # endpoint -> (ip_u32, port_u16)
        self.id_to_ep = {}       # (ip_u32, port_u16) -> endpoint
        self.udp_transport = None
        self.udp_v6 = False

    def peer_id(self, ep):
        """Return 6-byte (ip_u32, port_u16) identity for a UDP or WebSocket endpoint."""
        kind = ep[0]
        if kind == 'udp':
            addr = ep[1]
            ip = addr[0]
            if ip.startswith('::ffff:'):
                ip = ip[7:]
            try:
                return struct.unpack('!I', socket.inet_aton(ip))[0], addr[1] & 0xFFFF
            except OSError:
                pass  # Native IPv6 address -> assign synthetic 198.18.x.y ID
        pid = self.ep_to_id.get(ep)
        if pid is None:
            self.synth_seq = (self.synth_seq + 1) & 0x1FFFF
            if self.synth_seq == 0:
                self.synth_seq = 1
            port = (ep[1][1] if kind == 'udp' else (40000 + (self.synth_seq & 0x3FFF))) & 0xFFFF
            if port == 0:
                port = 40001
            pid = (SYNTH_BASE + self.synth_seq, port)
            self.ep_to_id[ep] = pid
            self.id_to_ep[pid] = ep
        return pid

    def drop_endpoint(self, ep):
        pid = self.ep_to_id.pop(ep, None)
        if pid is not None:
            self.id_to_ep.pop(pid, None)
            for r in self.rooms.values():
                r['peers'].pop(pid, None)

    def send_to(self, ep, payload):
        kind = ep[0]
        if kind == 'udp':
            if self.udp_transport is not None:
                try:
                    self.udp_transport.sendto(payload, ep[1])
                except OSError:
                    pass
        elif kind == 'ws':
            ep[1].send_binary(payload)

    def sweep(self, now):
        dead = [c for c, r in self.rooms.items() if now - r['seen'] > ROOM_TTL]
        for c in dead:
            del self.rooms[c]

    def handle_packet(self, ep, ip_key, data):
        if len(data) < 2 or data[0] != MAGIC or len(data) > 1500:
            return
        now = time.monotonic()
        if not self.limiter.allow(ip_key, len(data), now):
            return
        kind = data[1]
        src_ip, src_port = self.peer_id(ep)

        if kind == R_HOST and len(data) >= 16:
            tag, code = data[2:10], data[10:16]
            public = False
            max_p, cur_p, name = 8, 1, b''
            if len(data) >= 20:
                flags, max_p, cur_p, nlen = data[16], data[17], data[18], data[19]
                public = (flags & 1) != 0
                name = data[20:20 + min(nlen, 32)]
            room = self.rooms.get(code)
            if room and room['host'] != ep and (src_ip, src_port) not in room['peers'] and now - room['seen'] < ROOM_TTL:
                return
            if not room:
                if len(self.rooms) >= self.max_rooms:
                    self.sweep(now)
                    if len(self.rooms) >= self.max_rooms:
                        return
                room = {'tag': tag, 'host': ep, 'peers': {}, 'seen': now, 'public': public, 'max': max_p, 'players': cur_p, 'name': name}
                self.rooms[code] = room
            room['host'] = ep
            room['tag'] = tag
            room['seen'] = now
            room['public'] = public
            room['max'] = max_p
            room['players'] = max(cur_p, len(room['peers']))
            if name:
                room['name'] = name
            room['peers'][(src_ip, src_port)] = ep
            self.send_to(ep, struct.pack('!BB6sIH', MAGIC, R_HOSTED, code, src_ip, src_port))

        elif kind == R_JOIN and len(data) >= 16:
            tag, code = data[2:10], data[10:16]
            room = self.rooms.get(code)
            if not room or room['tag'] != tag:
                return
            room['seen'] = now
            room['peers'][(src_ip, src_port)] = ep
            room['players'] = max(room['players'], len(room['peers']))
            host_ip, host_port = self.peer_id(room['host'])
            self.send_to(ep, struct.pack('!BB6sIH', MAGIC, R_PEER, code, host_ip, host_port))
            self.send_to(room['host'], struct.pack('!BB6sIH', MAGIC, R_PEER, code, src_ip, src_port))

        elif kind == R_FORWARD and len(data) >= 14:
            code = data[2:8]
            dst_ip, dst_port = struct.unpack('!IH', data[8:14])
            payload = data[14:]
            room = self.rooms.get(code)
            if not room or len(payload) == 0:
                return
            room['seen'] = now
            room['peers'][(src_ip, src_port)] = ep
            target = room['host'] if (dst_ip == 0 and dst_port == 0) else room['peers'].get((dst_ip, dst_port))
            if not target and dst_ip != 0:
                target = self.id_to_ep.get((dst_ip, dst_port))
            if not target and dst_ip != 0 and (dst_ip & 0xFFFE0000) != 0xC6120000:
                s = socket.inet_ntoa(struct.pack('!I', dst_ip))
                target = ('udp', (f'::ffff:{s}', dst_port) if self.udp_v6 else (s, dst_port))
            if target and target != ep:
                self.send_to(target, struct.pack('!BB6sIH', MAGIC, R_FORWARD, code, src_ip, src_port) + payload)

        elif kind == R_LIST and len(data) >= 10:
            tag = data[2:10]
            self.sweep(now)
            entries = []
            total = 3
            for code, r in self.rooms.items():
                if not r['public'] or r['tag'] != tag:
                    continue
                nm = r['name'][:32]
                rec = struct.pack('!6sBBB', code, min(255, max(1, r['players'])), min(255, max(1, r['max'])), len(nm)) + nm
                if total + len(rec) > 1180 or len(entries) >= 24:
                    break
                entries.append(rec)
                total += len(rec)
            self.send_to(ep, struct.pack('!BBB', MAGIC, R_ROOMS, len(entries)) + b''.join(entries))


class UdpProtocol(asyncio.DatagramProtocol):
    def __init__(self, core, v6):
        self.core = core
        self.v6 = v6

    def connection_made(self, transport):
        self.core.udp_transport = transport
        self.core.udp_v6 = self.v6

    def datagram_received(self, data, addr):
        self.core.handle_packet(('udp', addr), addr[0], data)


class WsClient:
    """Minimal pure-stdlib RFC 6455 binary WebSocket connection."""
    def __init__(self, writer):
        self.writer = writer
        self.closed = False

    def send_binary(self, payload):
        if self.closed:
            return
        n = len(payload)
        if n < 126:
            hdr = bytes([0x82, n])
        elif n < 65536:
            hdr = struct.pack('!BBH', 0x82, 126, n)
        else:
            hdr = struct.pack('!BBQ', 0x82, 127, n)
        try:
            self.writer.write(hdr + payload)
        except OSError:
            self.closed = True


async def handle_ws(reader, writer, core):
    peer = writer.get_extra_info('peername') or ('0.0.0.0', 0)
    ip_key = str(peer[0])
    client = WsClient(writer)
    ep = ('ws', client)
    try:
        req = await asyncio.wait_for(reader.readuntil(b'\r\n\r\n'), timeout=10.0)
        key = None
        for line in req.decode('latin1', 'ignore').split('\r\n')[1:]:
            if ':' in line:
                k, v = line.split(':', 1)
                if k.strip().lower() == 'sec-websocket-key':
                    key = v.strip()
        if not key:
            writer.write(b'HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n')
            await writer.drain()
            return
        acc = base64.b64encode(hashlib.sha1((key + WS_GUID).encode('ascii')).digest()).decode('ascii')
        writer.write(
            f'HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: {acc}\r\n\r\n'.encode('ascii')
        )
        await writer.drain()

        while not client.closed:
            h = await reader.readexactly(2)
            opcode = h[0] & 0x0F
            masked = (h[1] & 0x80) != 0
            length = h[1] & 0x7F
            if length == 126:
                length = struct.unpack('!H', await reader.readexactly(2))[0]
            elif length == 127:
                length = struct.unpack('!Q', await reader.readexactly(8))[0]
            if length > 4096:
                break
            mask = await reader.readexactly(4) if masked else b''
            payload = await reader.readexactly(length) if length else b''
            if masked and length:
                payload = bytes(payload[i] ^ mask[i & 3] for i in range(length))
            if opcode == 8:  # Close
                break
            elif opcode == 9:  # Ping -> Pong
                writer.write(bytes([0x8A, len(payload)]) + payload)
            elif opcode in (1, 2):
                core.handle_packet(ep, ip_key, payload)
            await writer.drain()
    except (asyncio.IncompleteReadError, asyncio.TimeoutError, ConnectionError, OSError):
        pass
    finally:
        client.closed = True
        core.drop_endpoint(ep)
        try:
            writer.close()
        except OSError:
            pass


async def run_server(args):
    loop = asyncio.get_running_loop()
    core = RelayCore(max_rooms=args.max_rooms, pps=args.rate_pps, bps=args.rate_kbps * 1024.0)

    v6 = ':' in args.host
    sock = socket.socket(socket.AF_INET6 if v6 else socket.AF_INET, socket.SOCK_DGRAM)
    if v6:
        try:
            sock.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_V6ONLY, 0)
        except OSError:
            pass
    sock.bind((args.host, args.port))
    sock.setblocking(False)
    await loop.create_datagram_endpoint(lambda: UdpProtocol(core, v6), sock=sock)
    print(f'b2d relay UDP listening on {args.host}:{args.port}', flush=True)

    ws_server = None
    if args.ws_port > 0:
        ws_host = args.ws_host or args.host
        ws_v6 = ':' in ws_host
        ws_sock = socket.socket(socket.AF_INET6 if ws_v6 else socket.AF_INET, socket.SOCK_STREAM)
        ws_sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        if ws_v6:
            try:
                ws_sock.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_V6ONLY, 0)
            except OSError:
                pass
        ws_sock.bind((ws_host, args.ws_port))
        ws_sock.listen(128)
        ws_sock.setblocking(False)
        ws_server = await asyncio.start_server(lambda r, w: handle_ws(r, w, core), sock=ws_sock)
        print(f'b2d relay WebSocket listening on {ws_host}:{args.ws_port}', flush=True)

    try:
        while True:
            await asyncio.sleep(5.0)
            core.sweep(time.monotonic())
    finally:
        if ws_server:
            ws_server.close()


def main():
    p = argparse.ArgumentParser(description='b2d dual-stack UDP + WebSocket rendezvous, hole-punching, lobby, and relay server')
    p.add_argument('--host', default='0.0.0.0', help='UDP bind address (default 0.0.0.0; use :: for dual-stack)')
    p.add_argument('--port', type=int, default=28709, help='UDP port (default 28709)')
    p.add_argument('--ws-port', type=int, default=0, help='Optional WebSocket port for WebAssembly browsers (e.g. 28710)')
    p.add_argument('--ws-host', default='', help='WebSocket bind address (defaults to --host)')
    p.add_argument('--max-rooms', type=int, default=2048, help='Maximum concurrent rooms (default 2048)')
    p.add_argument('--rate-pps', type=float, default=400.0, help='Max packets/sec per IP (default 400)')
    p.add_argument('--rate-kbps', type=float, default=512.0, help='Max KB/sec per IP (default 512)')
    args = p.parse_args()
    try:
        asyncio.run(run_server(args))
    except KeyboardInterrupt:
        pass


if __name__ == '__main__':
    main()
