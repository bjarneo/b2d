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
- `bus`: mixer bus (`.Sfx`, `.Ui`, `.Voice`, `.Ambience`, `.Music`, `.Master`).
- `muffle`: 0 is clear, 1 is heavily low-pass muffled (for sounds behind walls or underwater).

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
- Each sound with a place comes from its direction: left, right, in front, behind, above or below. The engine uses the measurements of a real head for this. When the camera turns, the sounds that already play turn too.
- This is made for headphones. `g.headphones(false)` uses only the left and the right side, which is better for speakers. Put it into the settings of your game.
- `g.to_ear(place)` gives you the direction as numbers: `x` is to the right, `y` is up, and `z` is to the front. Use it for a sign on the screen that shows where a sound comes from.
- A sound with one channel (mono) needs half the memory. Use mono files for everything that has a place.
- `heard` gives you the numbers only, for example to let a wall make a sound quiet.
- `listen_moving`, `heard_moving`, `play_at_moving` and `place_loop_moving` add physical Doppler pitch shift from camera and source velocities (`g.doppler(factor)` scales it).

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

### Layered adaptive music

`play_stems` plays up to 8 synchronized music layers together so combat or intensity layers fade in on-beat:

```blood
g.play_stems(["art/explore.ogg", "art/drums.ogg"], b2d.Song { fade: 0.5 })?
g.stem_fade(1, 1.0, 1.5)
```

## Echo and live DSP

`echo_sound` makes a copy of a sound with the echo of a room offline. For real-time effects across the live mix, use `audio_reverb` and `audio_filter`:

```blood
g.audio_reverb(.Some(b2d.Room { long: 1.8, echo: 0.35 }))
g.audio_filter(600.0)   // underwater / muffled
g.audio_filter(0.0)     // clear again
g.audio_reverb(.None)
```

## Volume settings and mixer buses

`sound_volume` and `music_volume` adjust `.Sfx` and `.Music`, updating playing sounds and loops immediately. For finer control across buses (`.Master`, `.Sfx`, `.Music`, `.Voice`, `.Ui`, `.Ambience`):

```blood
g.bus_volume(.Master, 0.9)
g.bus_volume(.Ui, 0.6)
g.bus_mute(.Ambience, true)
g.bus_filter(.Sfx, 1200.0)
```

A computer without speakers is not an error. The game runs without sound.

## Master delay, 3D occlusion & microphone voice

- **Stereo echo/delay & soft limiter:** `g.audio_delay(0.25, 0.4, 0.3)` enables real-time master stereo echo (`g.no_audio_delay()` disables it). When many loud sounds play at the same time, a limiter makes the whole mix quieter for a moment, so it does not clip. This works on all systems, also with WebAudio (which also supports `ConvolverNode` reverb).
- **3D wall occlusion:** `g.occlude_sound(world3, at, b2d.Seek3 {})` raycasts between listener and source; `g.play_at_occluded` automatically attenuates and muffles sounds behind walls.
- **Microphone & IMA-ADPCM voice codec:** `b2d.Mic.open(16000)` captures live mono 16-bit PCM (`mic.read(mut buf)`, `mic.close()`). Compress 4:1 for voice chat over `b2d.Net` with `b2d.adpcm_encode` and `b2d.adpcm_decode` (`b2d.AdpcmState`).
