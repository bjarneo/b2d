# Functions that games use most

Arguments in `[ ]` are optional. The complete list is on the LÖVE wiki, for version 11.

## Callbacks

`love.load(args)` `love.update(dt)` `love.draw()` `love.quit()` `love.resize(w, h)` `love.focus(focus)`
`love.keypressed(key, scancode, isrepeat)` `love.keyreleased(key, scancode)` `love.textinput(text)`
`love.mousepressed(x, y, button, istouch, presses)` `love.mousereleased(...)` `love.mousemoved(x, y, dx, dy, istouch)` `love.wheelmoved(x, y)`
`love.touchpressed(id, x, y, dx, dy, pressure)` `love.joystickadded(joystick)` `love.gamepadpressed(joystick, button)`

## love.graphics

| Function | Notes |
|---|---|
| `newImage(file)` `newFont([file,] size)` `newCanvas([w, h])` `newShader(code)` | load one time |
| `newQuad(x, y, w, h, sw, sh)` | part of an image |
| `newSpriteBatch(image [, max, usage])` | `:add([quad,] x, y, r, sx, sy, ox, oy)` returns an id, `:set(id, ...)`, `:setColor`, `:clear` |
| `newParticleSystem(image, max)` | `:update(dt)`, `:emit(n)` |
| `newMesh(vertices, mode)` | a vertex is `{ x, y, u, v, r, g, b, a }`; modes `fan`, `strip`, `triangles`, `points` |
| `draw(what [, quad], x, y, r, sx, sy, ox, oy)` | angle in radians |
| `print(text, x, y, r, sx, sy)` `printf(text, x, y, limit, align)` | align `left`, `center`, `right`, `justify` |
| `rectangle(mode, x, y, w, h [, rx])` `circle(mode, x, y, r)` `ellipse(mode, x, y, rx, ry)` | mode `fill` or `line` |
| `polygon(mode, x1, y1, ...)` `line(x1, y1, ...)` `arc(mode, x, y, r, a1, a2)` `points(x1, y1, ...)` | `fill` polygons must be convex |
| `setColor(r, g, b [, a])` `setLineWidth(w)` `setFont(font)` | |
| `setBlendMode(mode [, alphamode])` | `alpha`, `add`, `multiply` (needs `'premultiplied'`), `replace` |
| `push()` `pop()` `translate(x, y)` `scale(s)` `rotate(r)` `origin()` | |
| `setScissor([x, y, w, h])` `stencil(fn, action, value)` `setStencilTest([compare, value])` | |
| `getDimensions()` `getWidth()` `getHeight()` | |

Draw a canvas that has transparent parts with `setBlendMode('alpha', 'premultiplied')`.

## Others

| Function | Notes |
|---|---|
| `love.keyboard.isDown(key, ...)` | `up`, `down`, `left`, `right`, `space`, `return`, `escape`, `lshift`, `a` |
| `love.mouse.getPosition()` `love.mouse.isDown(button)` | |
| `joystick:getGamepadAxis 'leftx'` `joystick:isGamepadDown 'a'` | |
| `love.audio.newSource(file, 'static' or 'stream')` | `:play()`, `:stop()`, `:setVolume(v)`, `:setLooping(b)`, `:clone()` |
| `love.filesystem.read(p)` `.write(p, s)` `.getInfo(p)` `.getDirectoryItems(p)` | |
| `love.math.random([a, b])` `love.math.noise(x, y)` `love.math.setRandomSeed(n)` | |
| `love.timer.getTime()` `love.timer.getFPS()` | |
| `love.window.setFullscreen(b)` `love.window.setMode(w, h, flags)` | |
| `love.event.quit([code or 'restart'])` | |
| `love.physics.newWorld(gx, gy)` `newBody(world, x, y, type)` `newFixture(body, shape, density)` | |
