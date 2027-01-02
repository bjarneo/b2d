# Multiplayer, replays, voice chat, and developer tools

## Developer tools and profiler

- `b2d.FrameStepper` pauses simulation and steps one or more fixed frames on demand (`toggle_pause`, `step_once`, `handle_keys`, `dt`).
- `b2d.LiveVars` registers bounded float, int, bool, and text variables editable from code, console commands, or the inspector UI.
- `b2d.DebugConsole` executes built-in commands (`help`, `vars`, `get`, `set`, `pause`, `resume`, `step`, `stats`, `resources`, `mem`, `clear`) and forwards game commands through `take_custom()`.
- `b2d.Inspector` renders a tabbed runtime overlay for watched game state, live variables, resource reports, and profiler timings.
- `b2d.Profiler` records rolling 120-frame stats (`record`, `draw`), computes `percentiles()` (`avg`, `p50`, `p95`, `p99`, `max`), times named CPU systems (`begin_cpu`, `end_cpu`, `cpu_systems`), and measures double-buffered GPU render passes (`begin_gpu_pass`, `end_gpu_pass`, `gpu_passes`).
- `g.memory_stats()` returns OS RSS, C heap bytes, live resource bytes, live count, and cumulative allocation and free counts.

## Physics snapshots and deterministic replays

- Capture and restore live physics state with `w.snapshot()` / `w.restore(bytes)` for 2D `World` and `w3.snapshot()` / `w3.restore(bytes)` for 3D `World3`.
- Compute deterministic simulation hashes with `w.state_hash()` and `w3.state_hash()`.
- Attach checkpoints and expected tick hashes to `b2d.Replay` with `add_checkpoint`, `add_state_hash`, `checkpoint_before`, `seek`, and `verify_tick`.

## Multiplayer simulation and dedicated servers

- **Client-side prediction**: push local inputs and states into `b2d.Predictor`, then reconcile authoritative server updates with `reconcile(server_tick, server_state, threshold)`.
- **Rollback**: store tick snapshots and inputs in `b2d.Rollback`, feed arriving remote inputs with `receive_remote_input`, and execute any returned `RollbackPlan` from `poll()`.
- **Entity replication**: register networked entities and properties in `b2d.Replicator`, set per-peer spatial interest with `set_viewer`, generate minimal per-peer deltas with `build_delta`, acknowledge with `ack_peer`, and apply on clients with `apply_delta`.
- **Reconnects**: issue 128-bit `SessionToken` values with `b2d.SessionVault`, hold disconnected players during a grace period via `mark_disconnected`, restore with `resume`, and expire old entries with `expire`.
- **Dedicated servers**: track tick rate, overruns, peers, and traffic with `b2d.ServerMonitor`. Build, run, supervise, and monitor headless servers without a display using `tools/server.py`.

## Voice chat

- `b2d.VoiceChat` captures mono PCM from `Mic`, applies RMS voice activity detection, compresses 4:1 with IMA-ADPCM into `VoicePacket`, reorders remote packets in per-speaker `JitterBuffer`s with packet-loss concealment, and plays non-spatial channel voice or 3D positional proximity voice (`set_speaker_position`).
