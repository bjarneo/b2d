-- Engine cost for each kind of drawing: CPU ns per call, best of several frames.
if os.getenv 'JV' then require('jit.v').on(os.getenv 'JV') end
local g = love.graphics
local now = love.timer.getTime
local N = 20000
local img, quads, tests, order, batch, text, mesh, canvas, shader
function love.load()
  local d = love.image.newImageData(8, 8) d:mapPixel(function(x, y) return x / 8, y / 8, 1, 1 end)
  img = g.newImage(d)
  local img2 = g.newImage(d)
  quads = {} for i = 0, 15 do quads[i] = g.newQuad(i % 4 * 2, math.floor(i / 4) * 2, 2, 2, 8, 8) end
  mesh = g.newMesh({{0,0},{10,0},{10,10},{0,10}}, 'fan', 'static')
  shader = g.newShader 'extern number k; vec4 effect(vec4 c, Image t, vec2 u, vec2 p) { return Texel(t, u) * c * k; }'
  canvas = g.newCanvas(256, 256)
  order = { 'draw', 'draw quad', 'draw turned', 'color+draw', 'two textures', 'rectangle', 'line rect', 'circle', 'line', 'print', 'push/pop', 'mesh', 'send+draw', 'canvas' }
  tests = {
    draw = { N, function(n) for i = 1, n do g.draw(img, i % 1200, i % 700) end end },
    ['draw quad'] = { N, function(n) for i = 1, n do g.draw(img, quads[i % 16], i % 1200, i % 700) end end },
    ['draw turned'] = { N, function(n) for i = 1, n do g.draw(img, i % 1200, i % 700, i, 0.5, 0.5, 32, 32) end end },
    ['color+draw'] = { N, function(n) for i = 1, n do g.setColor(1, i % 2, 1, 1) g.draw(img, i % 1200, i % 700) end g.setColor(1, 1, 1) end },
    ['two textures'] = { 4000, function(n) for i = 1, n do g.draw(i % 2 == 0 and img or img2, i % 1200, i % 700) end end },
    rectangle = { N, function(n) for i = 1, n do g.rectangle('fill', i % 1200, i % 700, 5, 5) end end },
    ['line rect'] = { N, function(n) for i = 1, n do g.rectangle('line', i % 1200, i % 700, 5, 5) end end },
    circle = { 8000, function(n) for i = 1, n do g.circle('fill', i % 1200, i % 700, 8) end end },
    line = { N, function(n) for i = 1, n do g.line(i % 1200, i % 700, 600, 300) end end },
    print = { 4000, function(n) for i = 1, n do g.print('Score: 12345', i % 1200, i % 700) end end },
    ['push/pop'] = { N, function(n) for i = 1, n do g.push() g.translate(i % 1200, 5) g.rotate(0.1) g.draw(img, 0, 0) g.pop() end end },
    mesh = { 4000, function(n) for i = 1, n do g.draw(mesh, i % 1200, i % 700) end end },
    ['send+draw'] = { 3000, function(n) g.setShader(shader) for i = 1, n do shader:send('k', i % 7 / 7) g.draw(img, 0, 0) end g.setShader() end },
    canvas = { 500, function(n) for i = 1, n do g.setCanvas(canvas) g.draw(img, 0, 0) g.setCanvas() g.draw(canvas, i, 0) end end },
  }
end
local k, frames, best, out = 1, 0, 1e9, {}
function love.run()
  love.load()
  return function()
    love.event.pump() for e in love.event.poll() do end
    g.origin() g.clear(0, 0, 0)
    local t = tests[order[k]]
    local a = now()
    t[2](t[1])
    g.present()
    local ns = (now() - a) / t[1] * 1e9
    frames = frames + 1
    if frames > 8 and ns < best then best = ns end
    if frames == 60 then out[#out + 1] = ('%-13s %8.1f'):format(order[k], best) k, frames, best = k + 1, 0, 1e9 if k > #order then print(table.concat(out, '\n')) return 0 end end
  end
end
