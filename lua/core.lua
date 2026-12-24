-- The root of b2d in every Lua state: the engine's functions, the object
-- system and the loader for the love.* modules.
local root_at, thread_at, physics = ...
local ffi = require 'ffi'

local N = {}
local root = ffi.cast('b2d_Root *', root_at)
local api = ffi.cast('b2d_api *', root.api)
N.root, N.api, N.ffi = root, api, ffi
N.E = ffi.cast('b2d_Engine *', root.engine)
N.is_thread = thread_at ~= 0
N.physics = physics

local size = ffi.new 'uint64_t[1]'
function N.asset(name)
	local p = api.asset(name, #name, size)
	if p == 0 then return nil end
	local s = ffi.string(ffi.cast('const char *', p), tonumber(size[0]))
	api.free(p)
	return s
end
function N.load(name)
	return assert(loadstring(assert(N.asset(name), name), '=b2d/' .. name .. '.lua'))(N)
end

--- An address as the number type that the engine takes.
local Number, Pointer = ffi.typeof 'uintptr_t', ffi.typeof 'const void *'
function N.addr(p) return ffi.cast(Number, ffi.cast(Pointer, p)) end

--- The message that the engine left for a failed call.
function N.failure() return ffi.string(N.E.fail, N.E.fail_len) end

-- Objects are tables with a class for a metatable. `h` is the engine's handle,
-- with a finalizer, since LuaJIT does not collect tables with __gc.
local Object = { _types = { Object = true } }
Object.__index = Object
function Object:type() return self._name end
function Object:typeOf(name) return self._types[name] == true end
function Object:release()
	local free = self._free
	if self._gone then return false end
	self._gone = true
	if free then free(self) end
	return true
end
function Object:__tostring() return ('%s: %p'):format(self._name, self) end
N.Object = Object

function N.class(name, parent)
	parent = parent or Object
	local c = setmetatable({ __tostring = Object.__tostring, _name = name }, { __index = parent })
	c.__index = c
	c._types = setmetatable({ [name] = true }, { __index = parent._types })
	return c
end

function N.bad(i, fn, want, got)
	error(("bad argument #%d to '%s' (%s expected, got %s)"):format(i, fn, want, got == nil and 'no value' or
		type(got) == 'table' and got._name or type(got)), 3)
end

--- Map names to numbers and back, with LÖVE's message for a wrong one.
function N.enum(what, names, from)
	local e = { names = {} }
	for i, n in ipairs(names) do e[n] = i - 1 + (from or 0) e.names[i - 1 + (from or 0)] = n end
	return setmetatable(e, { __index = function(_, k)
		error(("Invalid %s '%s', expected one of: '%s'"):format(what, tostring(k), table.concat(names, "', '")), 3)
	end })
end

love = {
	_version = '11.5', _version_major = 11, _version_minor = 5, _version_revision = 0, _version_codename = 'Mysterious Mysteries',
	_os = 'Linux', b2d = '0.1.0',
}
function love.getVersion() return 11, 5, 0, 'Mysterious Mysteries' end
function love.isVersionCompatible(a, b)
	local major, minor = tostring(a):match '^(%d+)%.?(%d*)'
	if type(a) == 'number' then major, minor = a, b or 0 end
	return tonumber(major) == 11 and (tonumber(minor) or 0) <= 5
end
local deprecated = true
function love.setDeprecationOutput(on) deprecated = on end
function love.hasDeprecationOutput() return deprecated end

package.loaded.love = love
package.loaded.utf8 = nil
package.preload.utf8 = function() return N.load 'utf8' end
local modules = {
	'data', 'thread', 'timer', 'event', 'keyboard', 'joystick', 'mouse', 'touch', 'sound', 'system', 'audio',
	'image', 'font', 'window', 'graphics', 'math', 'filesystem', 'physics', 'video',
}
for _, m in ipairs(modules) do
	package.preload['love.' .. m] = function()
		if not love[m] then love[m] = N.load(m) end
		return love[m]
	end
end
function N.use(m) return love[m] or require('love.' .. m) end

if N.is_thread then
	-- The arguments wait in a channel. The first error reaches love.threaderror.
	local t = ffi.cast('b2d_Thread *', thread_at)
	require 'love.thread'
	require 'love.filesystem'
	local args = love.thread._arguments(t)
	love.filesystem._join(args.files)
	local name = ffi.string(ffi.cast('const char *', t.name))
	local code, err = loadstring(ffi.string(ffi.cast('const char *', t.code), tonumber(t.code_len)), name)
	if not code then error(err, 0) end
	local ok, message = xpcall(function() code(unpack(args, 1, args.n)) end, function(m) return debug.traceback(tostring(m), 2) end)
	if not ok then error(message, 0) end
	return 0
end

arg = { [0] = 'b2d', select(4, ...) }
--- Start the program over, for love.event.quit 'restart'.
function N.restart()
	ffi.cdef 'int b2d_exec(const char *, const char **) __asm__("execv");'
	local list = ffi.new('const char *[?]', #arg + 2)
	for i = 0, #arg do list[i] = arg[i] end
	ffi.C.b2d_exec('/proc/self/exe', list)
end
return N.load 'boot'
