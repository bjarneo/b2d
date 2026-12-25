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

64 sounds can play at the same time. After that, the oldest one stops.

## Loops

A loop plays a sound over and over, without a gap. Use it for rain, an engine or a fire.

```blood
let rain = g.play_loop(drops, b2d.Play { volume: 0.4 })
g.change_loop(rain, b2d.Play { volume: 0.1 })
g.stop_loop(rain)
```

`change_loop` works while the sound plays, so a loop can follow the speed of a car or the distance to a river. Loops do not count as part of the 64 sounds.

## Music

Music plays again from the start when it ends. b2d reads it in small pieces, so a long file does not need much memory.

```blood
g.play_music("art/song.ogg")?
g.music_volume(0.6)
```

`stop_music` stops it. Other music replaces it.

## Volume settings

`sound_volume` is for all sounds that start after it. `music_volume` is for the music.

```blood
g.sound_volume(0.8)
g.music_volume(0.4)
```

A computer without speakers is not an error. The game runs without sound.
