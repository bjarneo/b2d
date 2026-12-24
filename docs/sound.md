# Sound

b2d plays WAV, Ogg Vorbis, MP3 and FLAC files.

```lua
local jump = love.audio.newSource('jump.wav', 'static')
local music = love.audio.newSource('music.ogg', 'stream')

music:setLooping(true)
music:setVolume(0.5)
music:play()
```

| Type | Use it for | What b2d does |
|---|---|---|
| `'static'` | short effects | decodes the complete file one time |
| `'stream'` | music | decodes small parts while it plays |

## One sound many times

A source plays one time at once. To hear the same sound again before it ends, clone it. Clones share the sound data.

```lua
local function play(source, pitch)
	local copy = source:clone()
	copy:setPitch(pitch or 1)
	copy:play()
end

play(jump, 0.9 + love.math.random() * 0.2)      -- a small change makes it less monotonous
```

## Position

Only mono sounds have a position.

```lua
love.audio.setPosition(hero.x, hero.y, 0)
engine:setPosition(car.x, car.y, 0)
engine:setAttenuationDistances(100, 2000)
```

## Effects

```lua
love.audio.setEffect('cave', { type = 'reverb', decaytime = 3 })
jump:setEffect 'cave'
```

Other types are `echo`, `chorus`, `flanger`, `distortion`, `compressor`, `ringmodulator` and `equalizer`.

## All sounds

`love.audio.setVolume(0.3)` changes the volume of everything. `love.audio.pause()` pauses all sounds and returns them,
so that you can start the same ones again:

```lua
local paused = love.audio.pause()
love.audio.play(paused)
```
