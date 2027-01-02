# Multiplayer

People on the same network **or over the internet** can play your game together: on Wi-Fi, cable, IPv4, IPv6, Linux and Android. On a LAN, players find each other automatically without a server; over the internet, a lightweight relay (`tools/relay.py`) pairs players by 6-character room codes using UDP NAT hole-punching and end-to-end encrypted relay fallback.

![Four penguins on a sheet of ice, each moved by a player on another computer](images/floe.jpg)

- [`b2d.Net`](api.md#network-play) finds games, joins them, and carries messages.
- [`b2d.Message`](api.md#messages) turns numbers and text into bytes, and back.
- [`b2d.Glide`](api.md#smooth-movement-of-others) shows the other players smoothly.

## A complete game

Everybody runs after one coin. Press H to host a game, and J on another computer to join it.

```blood
namespace coins

/// Quick, in each frame: where I am.
const WHERE: u8 = 1
/// From the host: where the coin is, and how many coins each player has.
const COIN: u8 = 2

fn tell(mut n: b2d.Net, mut m: b2d.Message, coin_x: f32, coin_y: f32, scores: Vec<u32>) {
    m.clear()
    m.put_u8(COIN)
    m.put_f32(coin_x)
    m.put_f32(coin_y)
    for s in scores { m.put_u32(s) }
    n.send_all(m)
}

pub fn main() fails { b2d.Error } {
    provide { b2d.Host } {
        let g = b2d.open(b2d.Setup { title: "Coins", fit: .Scale { width: 800.0, height: 600.0 } })?
        defer g.close()
        let n = b2d.Net.open(b2d.Lan { game: "coins" })?
        defer n.close()
        n.find()
        let m = b2d.Message.new()
        let others = Vec.filled<b2d.Glide>(8, b2d.Glide.new())
        let scores = Vec.filled<u32>(8, 0)
        let (x, y, coin_x, coin_y) = (400.0f32, 300.0f32, 200.0f32, 200.0f32)

        while g.next() {
            // 1. What came from the others.
            n.update()
            while n.next(mut m) is .Some(news) {
                match news {
                    .Message { from } => {
                        match m.u8() {
                            WHERE => {
                                let (px, py) = (m.f32(), m.f32())
                                if m.ok() { others[from.to_u64()].hear(n.sent(), n.time(), px, py, 0.0) }
                            }
                            COIN => {
                                // Only the host decides about coins.
                                if from != n.host_player() { continue }
                                coin_x = m.f32()
                                coin_y = m.f32()
                                for s in mut scores { s = m.u32() }
                            }
                            _ => {}
                        }
                    }
                    .Joined { who } => {
                        others[who.to_u64()] = b2d.Glide.new()
                        if n.is_host() { scores[who.to_u64()] = 0; tell(mut n, mut m, coin_x, coin_y, scores) }
                    }
                    _ => {}
                }
            }
            if !n.in_game() {
                if g.pressed(.H) { n.host(b2d.Party { name: "Coins" }) }
                if g.pressed(.J) { let _ = n.join(0) }
                g.text("${n.games().len()} games found. H hosts a game, J joins the first one.", 40.0, 40.0)
                continue
            }

            // 2. This player.
            let far = 300.0 * g.dt()
            if g.down(.Left) { x -= far }
            if g.down(.Right) { x += far }
            if g.down(.Up) { y -= far }
            if g.down(.Down) { y += far }
            m.clear()
            m.put_u8(WHERE)
            m.put_f32(x)
            m.put_f32(y)
            n.quick_all(m)

            // 3. Everybody, and the rules. Only the host looks who got the coin.
            g.color(b2d.hex(0xFFC531))
            g.circle(coin_x, coin_y, 12.0)
            for who in n.players() {
                let i = who.to_u64()
                let (px, py) = if who == n.me() { (x, y) } else { let p = others[i].at(n.time()); (p.x, p.y) }
                g.color(b2d.hex(if who == n.me() { 0x3BA7FF } else { 0xFF4D5E }))
                g.circle(px, py, 24.0)
                g.text("${n.name(who)}: ${scores[i]}", px - 30.0, py + 28.0)
                if n.is_host() && std.f32.hypot(px - coin_x, py - coin_y) < 36.0 {
                    scores[i] += 1
                    coin_x = g.random(50.0, 750.0)
                    coin_y = g.random(50.0, 550.0)
                    tell(mut n, mut m, coin_x, coin_y, scores)
                }
            }

            // 4. The others get all this now, and not in the next frame.
            n.flush()
        }
    }
}
```

[Floe](../examples/floe/src/main.blood) is a larger example. It has a lobby with a list, a name and an address. New players come in while a round runs, and the game goes on when its host leaves.

## Host, find and join

Open one `Net` before the loop, and close it at the end. Call `update` one time in each frame. No call waits for the network, so your game never stops for it.

```blood
n.host(b2d.Party { name: "Friday night", about: "Hills", most: 16 })
```

`about` is free text for the list, such as the map. `set_party` changes all of this later: for example, `open: false` lets nobody in while a match runs.

Other players look for games. The list stays up to date while they look:

```blood
n.find()
for game in n.games() {
    let ping = (game.ping * 1000.0).to_u32()
    g.text("${game.name} (${game.about})  ${game.players} of ${game.most}  $ping ms", 40.0, 40.0)
}
```

- `n.join(i)` asks a game from the list to let you in: 0 is the first one.
- `n.join_at("192.168.1.20")`, `n.join_at("[::1]:28700")`, or `n.join_at("play.example.com:28700")` connects directly by IPv4, IPv6, or DNS hostname. `n.address()` is the local address, and `n.public_address()` is your external address when `Lan.stun` or `Lan.relay` is set.
- Only games with the same name in `Lan.game` are in the list. Make `Lan.version` higher when your messages change. A game with another version is in the list, but its `fits` is false, and nobody can join it.

## Play over the internet (room codes, NAT hole-punching and relay)

Start the zero-dependency rendezvous/relay server on any public host:

```sh
python3 tools/relay.py --host :: --port 28709
```

Point `Lan.relay` at it, host a room to get a 6-character room code, and join with that code from anywhere:

```blood
let n = b2d.Net.open(b2d.Lan { game: "coins", relay: "relay.example.com:28709" })?
defer n.close()
let code = n.host_room(b2d.Party { name: "Friday night" })
let _ = n.join_room(code)
```

- Both peers receive each other's public endpoints and run simultaneous UDP NAT hole-punching for direct low-latency P2P play.
- If symmetric NAT blocks direct packets, b2d automatically falls back to forwarding through the relay (`n.is_relayed(who)`).
- Every connection uses **X25519 key exchange and ChaCha20-Poly1305 AEAD encryption** by default (`Lan { encrypt: true }`, `n.is_encrypted(who)`), so neither eavesdroppers nor the relay server can read or alter game traffic.

You can start your game two times on one computer to try it. Each one takes its own port.

## What happened

`next` gives one thing at a time. Ask until it gives `.None`:

| News | What it means |
|---|---|
| `.Ready` | You are in the game, as host or as guest. `n.me()` is your number. |
| `.Joined { who }` | A player is there. A guest also gets this for each player who was there before. |
| `.Left { who, why }` | A player went: `.Left`, `.Kicked`, or `.Lost` when nothing came for 8 seconds (`Lan.patience`). |
| `.Message { from }` | A message is in `m`, ready to read. |
| `.Refused { why }` | You could not join: `.Full`, `.Shut`, `.OtherVersion`, `.OtherGame` or `.NoAnswer`. |
| `.Ended { why }` | The game is over for you. |
| `.NewHost { who }` | The host went, and this player is the host now. |

A program that stands still, for example to load a level, says nothing to the others. After 8 seconds they give it up. So load large things in parts, and call `update` in between, or make `Lan.patience` longer.

Players have the numbers 0 to 63, and the host of a new game is 0. A number is free again when its player leaves. So the numbers fit into a list, as in the game above.

Somebody can join while a game runs. Then the host gets `.Joined`, and sends that player all that is not at its start any more: the score, the map, what is broken.

## Safe and quick messages

| | Safe: `send`, `send_all`, `send_but` | Quick: `quick`, `quick_all`, `quick_but` |
|---|---|---|
| Arrives | always, one time, in the order in which you sent | mostly. A lost one does not come again |
| Old ones | wait for the ones before them | go away when a newer packet came first |
| Size | up to 4 MB (`Lan.biggest`) | up to 35,000 bytes, best below 1,100 |
| Use it for | a shot, a broken block, a score, a map | where players are, 20 to 60 times a second |

A large safe message, such as a map, does not stop the quick ones. But the next safe message to the same player waits until it is there.

Write and read the same things in the same order:

```blood
m.clear()
m.put_u8(3)
m.put_point(b2d.v3(1.0, 2.0, 3.0))
m.put_turn(b2d.Turn {})
m.put_between(0.5, 0.0, 1.0)
m.put_text("hello")
n.send(who, m)
```

- A `point` has 12 bytes, a `turn` has 4, and an `angle` and a `between` have 2. A `count` has 1 byte below 128 and more for larger numbers.
- A read never goes outside the message. After the end, each read gives 0 and `m.ok()` is false. Ask `m.ok()` before you use what you read.
- `m.below(8)` reads a `count` and takes only 0 to 7. Use it for numbers that go into a list. For any other number, look at it yourself first.

## Show the others smoothly

Messages do not arrive evenly. A `Glide` keeps the last places of one thing, and shows it a little later than it was, on a smooth way between them. It finds out by itself how much later: on a good network about the time between two messages, and more when the network is bad.

```blood
let other = b2d.Glide.new()
// When a message with its place arrives:
other.hear(n.sent(), n.time(), 100.0, 200.0, 0.0)
// In each frame:
let p = other.at(n.time())
g.place(ship, b2d.Place { x: p.x, y: p.y, angle: p.angle })
```

`Glide3` does the same for a `V3` and a `Turn`, and gives a `Place3`. Set `leap` to a distance, and a longer step is a jump at once, for example after a new start.

Move your own player at once, without a `Glide`: nobody likes to wait for their own keys.

## One clock for all

`n.time()` is the same on all computers, to some milliseconds. Use it for all that must happen at the same moment: send "the bridge falls at 81.5" one second before, and it falls for everybody at once. `n.sent()` is the time at which the last message left, if it was a quick one.

The time of `g.time()` is different on each computer.

## Who decides?

Messages between guests go through the host. Two rules keep a game simple:

1. **Each player moves only their own figure,** and tells the others where it is.
2. **The host decides all the rest:** what breaks, who gets the coin, how the bots move. It tells the others with safe messages.

Never believe more than that. Look at `from`: a message about a coin counts only when it comes from `n.host_player()`, and a message about a figure only when it comes from the player who owns it. b2d checks who sent each message, but it cannot know the rules of your game.

`Party { talk: false }` lets guests send only to the host.

## When the host goes

Normally the game ends for all when the host leaves. With `pass_on: true` another player becomes the host, and the others stay in the game with their numbers. The shared clock goes on.

```blood
n.host(b2d.Party { name: "Friday night", pass_on: true })
```

b2d finds the next host: the lowest number that is left. Your game does the rest when `.NewHost` comes: the new host begins to decide, and sends the whole state to all one time, because the last messages of the old host can be lost. So each player must know everything that a host needs, all the time.

This takes some milliseconds when the host leaves, and the 8 seconds of `Lan.patience` when its computer just goes off.

## On Android

`tools/android.py` sees that a game uses `b2d.Net`, and gives the app what it needs: the network, and the two permissions that keep the Wi-Fi awake during a game. Android asks the player for none of them.

Android stops a game when the player goes to another app. After the 8 seconds of `Lan.patience`, that player is lost for the others.

## Try a bad network

Your own network is better than that of your players. The variable `B2D_NET` makes it worse for what a program sends:

```sh
B2D_NET=loss=5,delay=40,jitter=20 blood run coins.main
```

| | |
|---|---|
| `loss=5` | 5 of 100 packets get lost. |
| `delay=40`, `jitter=20` | Each packet takes 40 milliseconds, and up to 20 more. |
| `double=2`, `harm=1` | 2 of 100 packets arrive two times, and 1 of 100 has a wrong bit. |
| `rate=500` | The line takes 500 kilobytes in a second. |
| `here` | Use only this computer: nothing goes to the network. Good for tests. |
| `none` | There is no network: `b2d.Net.open` fails with `NoNetwork`. A program that starts games without a network says this, so a game can leave out its button. |

`n.pretend(b2d.BadNet { loss: 0.05 })` does the same in the game. `n.ping(who)`, `n.loss(who)` and `n.traffic()` tell how the real network is.

## When players do not find each other

Both must be on the same network. A phone on mobile data is not.

- **Guest Wi-Fi keeps its devices apart.** Many hotels, schools and cafés do that too, and some routers have a setting for it: "client isolation" or "AP isolation". No game can get through that. Use another Wi-Fi, or let one phone be the hotspot for all.
- **A firewall** on the computer of the host can stop those who want in. b2d gets through most of them: the host speaks first to the devices that its computer knows. If it still does not work, open the 8 ports from 28700 for UDP. For example with `ufw`:

  ```sh
  sudo ufw allow 28700:28707/udp
  ```

- **A Wi-Fi that stops questions to all.** b2d also asks each address near its own, one by one. That takes some seconds more.
- **Large networks** with more than 254 addresses, and networks with more than one part: b2d does not ask all of them. Use `join_at` with the address that `n.address()` shows at the host.
- **A VPN** can take all packets for itself. Turn it off on both sides.

## What it costs

Packets arrive and leave in batches (`recvmmsg`/`sendmmsg`), each incoming packet finds its connection in O(1) via an `(ip, port)` table and is parsed directly in place without copying, and `Glide` / `Glide3` skip decay math once an offset settles. Even a 32-player host at 60 frames a second spends only a fraction of a millisecond per frame on networking, mostly inside the operating system's socket calls.

Measure your own computer with:

```sh
B2D_NET=here blood run bench.net.main --release
```

## Limits and security

- Every connection encrypts and authenticates all packets with ephemeral X25519 key exchange + ChaCha20-Poly1305 AEAD (`Lan.encrypt = true` by default). Set `encrypt: false` only if you specifically need unencrypted SipHash-sealed LAN packets.
- Both IPv4 and IPv6 work over a single dual-stack UDP socket, and `join_at` resolves DNS hostnames.
- Internet rooms (`host_room` / `host_public_room` / `query_rooms` / `public_rooms` / `join_room`) use `tools/relay.py`, which supports dual-stack IPv6+IPv4 UDP, per-IP rate limiting (`--rate-pps`, `--rate-kbps`), public room listing, and a built-in RFC 6455 WebSocket bridge (`--ws-port 28710`) so WebAssembly browser players and native Linux/Android players join the same end-to-end encrypted rooms seamlessly.
- 64 players are the most per game.
