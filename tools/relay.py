#!/usr/bin/env python3
"""Lightweight UDP rendezvous, NAT hole-punch introducer, and encrypted-packet relay for b2d.

Usage:
    python3 tools/relay.py [--host ::] [--port 28709]

Protocol (prefix byte 0xB5):
    1 R_HOST    : [0xB5, 1, game_tag(8), code(6)]
                  -> replies R_HOSTED: [0xB5, 2, code(6), pub_ip(4), pub_port(2)]
    3 R_JOIN    : [0xB5, 3, game_tag(8), code(6)]
                  -> sends R_PEER [0xB5, 4, code(6), peer_ip(4), peer_port(2)] to both host and guest
                     so they can run simultaneous UDP hole-punching, and binds guest to the room for relay fallback.
    6 R_FORWARD : [0xB5, 6, code(6), dst_ip(4), dst_port(2), payload...]
                  -> forwards [0xB5, 6, code(6), src_ip(4), src_port(2), payload...] to dst (or host if dst == 0).
"""
import argparse, socket, struct, time

MAGIC = 0xB5
R_HOST, R_HOSTED, R_JOIN, R_PEER, R_PUNCH, R_FORWARD = 1, 2, 3, 4, 5, 6
ROOM_TTL = 45.0


def addr_to_v4(addr):
    ip = addr[0]
    if ip.startswith('::ffff:'):
        ip = ip[7:]
    try:
        return struct.unpack('!I', socket.inet_aton(ip))[0], addr[1]
    except OSError:
        return 0, addr[1]


def v4_to_sock(ip_int, port, v6):
    s = socket.inet_ntoa(struct.pack('!I', ip_int))
    return (f'::ffff:{s}', port) if v6 else (s, port)


def main():
    p = argparse.ArgumentParser(description='b2d UDP rendezvous, hole-punching, and relay server')
    p.add_argument('--host', default='0.0.0.0', help='Bind address (default 0.0.0.0; use :: for dual-stack)')
    p.add_argument('--port', type=int, default=28709, help='UDP port (default 28709)')
    args = p.parse_args()

    v6 = ':' in args.host
    sock = socket.socket(socket.AF_INET6 if v6 else socket.AF_INET, socket.SOCK_DGRAM)
    if v6:
        try:
            sock.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_V6ONLY, 0)
        except OSError:
            pass
    sock.bind((args.host, args.port))
    sock.settimeout(1.0)
    print(f'b2d relay listening on {args.host}:{args.port}', flush=True)

    # rooms[code] = {'tag': bytes8, 'host': addr, 'peers': { (ip_u32, port): addr }, 'seen': float}
    rooms = {}
    last_sweep = time.monotonic()

    while True:
        try:
            data, src = sock.recvfrom(2048)
        except socket.timeout:
            now = time.monotonic()
            if now - last_sweep > 5.0:
                last_sweep = now
                for code in [c for c, r in rooms.items() if now - r['seen'] > ROOM_TTL]:
                    del rooms[code]
            continue
        except OSError:
            continue

        if len(data) < 2 or data[0] != MAGIC:
            continue
        kind = data[1]
        now = time.monotonic()
        src_ip, src_port = addr_to_v4(src)

        if kind == R_HOST and len(data) >= 16:
            tag, code = data[2:10], data[10:16]
            room = rooms.get(code)
            if room and room['host'] != src and (src_ip, src_port) not in room['peers'] and now - room['seen'] < ROOM_TTL:
                continue
            if not room:
                room = {'tag': tag, 'host': src, 'peers': {}, 'seen': now}
                rooms[code] = room
            room['host'] = src
            room['tag'] = tag
            room['seen'] = now
            room['peers'][(src_ip, src_port)] = src
            sock.sendto(struct.pack('!BB6sIH', MAGIC, R_HOSTED, code, src_ip, src_port), src)

        elif kind == R_JOIN and len(data) >= 16:
            tag, code = data[2:10], data[10:16]
            room = rooms.get(code)
            if not room or room['tag'] != tag:
                continue
            room['seen'] = now
            room['peers'][(src_ip, src_port)] = src
            host_ip, host_port = addr_to_v4(room['host'])
            # Introduce host <-> guest for simultaneous UDP hole-punching.
            sock.sendto(struct.pack('!BB6sIH', MAGIC, R_PEER, code, host_ip, host_port), src)
            sock.sendto(struct.pack('!BB6sIH', MAGIC, R_PEER, code, src_ip, src_port), room['host'])

        elif kind == R_FORWARD and len(data) >= 14:
            code = data[2:8]
            dst_ip, dst_port = struct.unpack('!IH', data[8:14])
            payload = data[14:]
            room = rooms.get(code)
            if not room or len(payload) == 0:
                continue
            room['seen'] = now
            room['peers'][(src_ip, src_port)] = src
            target = room['host'] if (dst_ip == 0 and dst_port == 0) else room['peers'].get((dst_ip, dst_port))
            if not target and dst_ip != 0:
                target = v4_to_sock(dst_ip, dst_port, v6)
            if target and target != src:
                sock.sendto(struct.pack('!BB6sIH', MAGIC, R_FORWARD, code, src_ip, src_port) + payload, target)


if __name__ == '__main__':
    main()
