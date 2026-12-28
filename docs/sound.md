# Sound

b2d plays WAV, Ogg Vorbis and MP3 files.

## Sounds

Load sounds before the loop. Then play them. The same sound can play many times at once.

```blood
let hit = g.load_sound("art/hit.wav")?
g.play(hit)
g.play_with(hit, b2d.Play { volume: 0.5, pitch: 1.2, pan: -0.5 })
```

- `volume`: 1 is the loudness of the file.
- `pitch`: 2 is twice as quick and an octave higher.
- `pan`: -1 is left, 0 is the middle, 1 is right.

A sound that plays often is less boring with a small random pitch:

```blood
let pitch = g.random(0.9, 1.1)
g.play_with(jump, b2d.Play { pitch })
```

64 sounds can play at the same time. After that, the oldest one stops. Call `g.free_sound(hit)` when a level ends to release its memory.

## Loops

A loop plays a sound over and over, without a gap. Use it for rain, an engine or a fire.

```blood
let rain = g.play_loop(drops, b2d.Play { volume: 0.4 })
g.change_loop(rain, b2d.Play { volume: 0.1 })
g.pause_loop(rain, true)
g.stop_loop(rain)
```

`pause_loop` holds a loop, and `g.pause_loop(rain, false)` lets it go on.

`change_loop` works while the sound plays, so a loop can follow the speed of a car or the distance to a river. Loops do not count as part of the 64 sounds.

## Sounds in 3D

```blood
let engine = g.play_loop(drops, b2d.Play {})
let (car, speed) = (b2d.v3(12.0, 0.5, -30.0), 20.0f32)

// In each frame:
g.listen_at(b2d.Camera3 { eye: b2d.v3(0.0, 2.0, 8.0) })
g.play_at(jump, b2d.v3(3.0, 0.0, 0.0), 25.0, b2d.Play {})
g.place_loop(engine, car, 80.0, b2d.Play { pitch: 0.8 + speed * 0.01 })
```

- Call `listen_at` in each frame, with the camera of the scene.
- `play_at` plays a sound at a place. It gets quiet with the distance, and nobody hears it farther away than the number says.
- `place_loop` moves a loop of `play_loop`. Call it in each frame for a car or for a waterfall.
- `heard` gives you the numbers only, for example to let a wall make a sound quiet.

## Music

Music plays again from the start when it ends. b2d reads it in small pieces, so a long file does not need much memory.

```blood
g.play_music("art/song.ogg")?
g.music_volume(0.6)
```

`stop_music` stops it. Other music replaces it.

`play_music_with` starts at a place, goes on from a place, and lets the old music get quiet while the new music starts:

```blood
g.play_music_with("art/fight.ogg", b2d.Song { fade: 1.5 })?
g.play_music_with("art/boss.ogg", b2d.Song { from: 12.0, again: 4.0 })?
g.play_music_with("art/win.ogg", b2d.Song { again: -1.0 })?
```

- `from`: the second at which it starts.
- `again`: the second from which it goes on after its end, so a piece can have a beginning that plays one time. A number below 0 plays the piece one time.
- `fade`: the seconds in which the old music gets quiet.

`g.music_plays()` tells if music plays. `g.music_time()` tells its place in seconds. Use it to change to another version of the same piece at the same place:

```blood
let at = g.music_time()
g.play_music_with("art/boss_angry.ogg", b2d.Song { from: at, fade: 0.2 })?
```

A small computer needs longer than one frame to open a long file. `prepare_music` opens it in the background. Call it in each frame until it returns `true`, and then play the file:

```blood
if g.prepare_music("art/fight.ogg") { g.play_music("art/fight.ogg")? }
```

`g.pause_music(true)` holds the music, and `g.pause_music(false)` lets it go on.

## Echo

`echo_sound` makes a copy of a sound with the echo of a room. It runs on the processor using SIMD-parallel comb filters — a few milliseconds for a short sound, so still call it once when loading rather than in the loop.

```blood
let step = g.load_sound("art/step.wav")?
let cave_step = g.echo_sound(step, b2d.Room { long: 2.0, echo: 0.5 })
```

- `long`: the seconds until the echo is gone.
- `echo`: how loud the echo is. 1 is as loud as the sound.
- `soft`: 0 is a room of stone, 1 is a room of cloth.

## Volume settings

`sound_volume` is for all sounds that start after it. `music_volume` is for the music.

```blood
g.sound_volume(0.8)
g.music_volume(0.4)
```

A computer without speakers is not an error. The game runs without sound.
