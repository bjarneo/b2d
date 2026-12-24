# If a game is slow

1. Measure: `love.timer.getFPS()`, `love.graphics.getStats().drawcalls`, and `love.timer.getTime()` around a part.
   Set `c.window.vsync = 0` for this.
2. More than about 200 drawing calls? Put drawing with the same shader, blend mode, canvas and scissor together.
   Another image, colour or position does **not** end a batch.
3. Frames that are slow from time to time? That is garbage. Do not make tables, strings or closures for each object in each frame.
4. Many collisions? Do not compare each object with all others. Put objects in a table by cell:
   `cells[math.floor(y / 64) * 4096 + math.floor(x / 64)]`.
5. A large map that does not change? Use `love.graphics.newSpriteBatch`.
6. Slow Lua? `require 'jit.p'.start('l', 'profile.txt')`, play, `.stop()`, read the file.

Measure again after each change. Remove a change that does not help.
