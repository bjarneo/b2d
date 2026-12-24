-- Find the game, read its settings, open the window and run it. The order of
-- things follows LÖVE's boot.lua.
local N = ...
local fs = N.use 'filesystem'
N.load 'callbacks'
love.filesystem = fs

local exe = fs.getExecutablePath()
local no_code, bad_path
local function leaf(p) return p:match '([^/]+)/*$' or p end

local function find_game()
	-- A game glued to the end of the program runs by itself.
	local is_fused = pcall(fs.setSource, exe)
	if is_fused then love.arg.options.game.set = true end
	love.arg.parseOptions()
	local o = love.arg.options
	fs.setFused(is_fused or o.fused.set or false)
	love.setDeprecationOutput(not fs.isFused())
	local identity = leaf(exe)
	local found = is_fused
	if not found and o.game.set and o.game.arg[1] then
		local p = o.game.arg[1]
		if p:sub(1, 7) == 'file://' then p = p:sub(8):gsub('%%(%x%x)', function(h) return string.char(tonumber(h, 16)) end) end
		found = pcall(fs.setSource, p)
		if not found then bad_path = p end
		identity = leaf(fs.getSource() ~= '' and fs.getSource() or p)
	end
	identity = identity:gsub('^%.+', ''):gsub('%.[^.]+$', ''):gsub('%.', '_')
	fs.setIdentity(identity ~= '' and identity or 'lovegame', true)
	if found then no_code = not (fs.getInfo 'main.lua' or fs.getInfo 'conf.lua') end
	return found
end

local function no_game()
	-- The logo: b, 2 and d, which is b turned over. Its ball bounces.
	local two = { 15, 54 }
	for i = 0, 24 do
		local a = math.rad(180 + i * 220 / 24)
		two[#two + 1], two[#two + 2] = 50 + 35 * math.cos(a), 50 + 35 * math.sin(a)
	end
	for _, v in ipairs { 16.4, 145, 100, 145 } do two[#two + 1] = v end
	function love.draw()
		local g, t = love.graphics, love.timer.getTime()
		local w, h = g.getDimensions()
		local dark, red = { 0.09, 0.08, 0.12 }, { 1, 0.294, 0.361 }
		g.clear(dark)
		g.push()
		g.translate(w / 2 - 192, h / 2 - 120)
		g.setColor(1, 1, 1)
		g.rectangle('fill', 0, 0, 30, 103) g.circle('fill', 57, 103, 57, 96)
		g.rectangle('fill', 354, 0, 30, 103) g.circle('fill', 327, 103, 57, 96)
		g.setColor(dark)
		g.polygon('fill', 42, 72, 93, 103, 42, 134) g.circle('fill', 327, 103, 27, 64)
		g.setColor(red)
		g.circle('fill', 327, 103 - 14 * math.abs(math.sin(t * 3)) + 7, 11, 48)
		g.translate(150, 0)
		g.setLineWidth(30) g.setLineJoin 'miter' g.line(two)
		g.pop()
		g.setColor(1, 1, 1, 0.7)
		g.printf('b2d ' .. love.b2d .. '\n\nRun a game with: b2d <folder or .b2d file>', 0, h / 2 + 90, w, 'center')
	end
	function love.conf(c) c.title, c.modules.audio, c.window.resizable, c.window.msaa = 'b2d', false, true, 4 end
end

local function init(found)
	local c = {
		title = 'Untitled', version = love._version,
		window = { width = 800, height = 600, minwidth = 1, minheight = 1, fullscreen = false, fullscreentype = 'desktop', display = 1, vsync = 1, msaa = 0,
			borderless = false, resizable = false, centered = true, highdpi = false, usedpiscale = true },
		modules = {}, audio = { mixwithsystem = true, mic = false }, console = false, identity = false, appendidentity = false, externalstorage = false,
		accelerometerjoystick = true, gammacorrect = false,
	}
	local order = { 'data', 'thread', 'timer', 'event', 'keyboard', 'joystick', 'mouse', 'touch', 'sound', 'system', 'audio', 'image', 'video', 'font', 'window', 'graphics', 'math', 'physics' }
	for _, m in ipairs(order) do c.modules[m] = true end
	if not found and not bad_path then no_game() end
	local ok, err = true, nil
	if not love.conf and fs.getInfo 'conf.lua' then ok, err = pcall(require, 'conf') end
	if love.conf and ok then ok, err = pcall(love.conf, c) end
	if c.gammacorrect then N.E.gamma = 1 end
	-- Most games never touch these two, so they load when they are first looked at.
	local later = { physics = c.modules.physics, video = c.modules.video }
	setmetatable(love, { __index = function(_, k)
		if later[k] then later[k] = nil return require('love.' .. k) end
	end })
	for _, m in ipairs(order) do
		if c.modules[m] and not later[m] then require('love.' .. m) end
	end
	if love.event then love.createhandlers() end
	c.version = tostring(c.version)
	if not love.isVersionCompatible(c.version) then
		print(("This game indicates it was made for version '%s' of LOVE.\nIt may not be compatible with the running version (%s)."):format(c.version, love._version))
	end
	if not ok then error(err, 0) end
	local w = c.window
	if w and c.modules.window then
		love.window.setTitle(w.title or c.title)
		assert(love.window.setMode(w.width, w.height, w), 'Could not set window mode')
		if w.icon then love.window.setIcon(love.image.newImageData(w.icon)) end
	end
	if love.event then for _ = 1, 2 do love.event.pump() end end
	if love.timer then love.timer.step() end
	fs.setIdentity(c.identity or fs.getIdentity(), c.appendidentity)
	if fs.getInfo 'main.lua' then require 'main' end
	if no_code then error('No code to run\nYour game might be packaged incorrectly.\nMake sure main.lua is at the top level of the zip.', 0) end
	if bad_path then error("Cannot load game at path '" .. bad_path .. "'.\nMake sure a folder exists at the specified path.", 0) end
end

local function print_error(msg, layer)
	io.stderr:write((debug.traceback('Error: ' .. tostring(msg), 1 + (layer or 1)):gsub('\n[^\n]+$', '')), '\n')
end
local step
local failed = false
local function handle(...)
	local handler = not failed and (love.errorhandler or love.errhand) or print_error
	failed = true
	step = handler(...)
end

if arg[1] == '--version' then
	print(('b2d %s, for games made for LÖVE %s'):format(love.b2d, love._version))
	return 0
elseif arg[1] == '--help' or arg[1] == '-h' then
	print [[
b2d <game> [arguments]            run a folder with main.lua, a .b2d or a .love file
b2d --pack <folder> [out.b2d]     put a game into one file
b2d --fuse <folder> [program]     make a program that runs without b2d
b2d --version]]
	return 0
elseif arg[1] == '--pack' or arg[1] == '--fuse' then
	local done, why = pcall(N.load 'pack', arg[1]:sub(3), arg[2], arg[3])
	if not done then io.stderr:write('b2d: ', tostring(why), '\n') return 1 end
	return 0
end
local ok, found = xpcall(find_game, print_error)
if not ok then return 1 end
if xpcall(function() init(found) end, handle) then
	local good, main = xpcall(love.run, handle)
	if good then step = main end
end
while step do
	local _, code = xpcall(step, handle)
	if code then
		if code == 'restart' then N.restart() end
		return tonumber(code) or (code == true and 0) or 1
	end
end
return 1
