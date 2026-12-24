-- love.thread: channels carry packed copies of values; Data travels by reference.
local N = ...
local ffi, api, addr, root = N.ffi, N.api, N.addr, N.root
N.use 'data'
local t = {}
local Channel, Thread = N.class 'Channel', N.class 'Thread'
local type, pairs, floor = type, pairs, math.floor

-- Packing ------------------------------------------------------------------

local room = 256
local buf = ffi.new('uint8_t[?]', room)
local at = 0
local kept = {}
local function grow(n)
	while room < at + n do room = room * 2 end
	local bigger = ffi.new('uint8_t[?]', room)
	ffi.copy(bigger, buf, at)
	buf = bigger
end
local function word(v) ffi.cast('uint32_t *', buf + at)[0] = v at = at + 4 end
local function text(s)
	local n = #s
	if at + n + 8 > room then grow(n + 8) end
	word(n)
	ffi.copy(buf + at, s, n)
	at = at + n
end

local NIL, FALSE, TRUE, NUMBER, STRING, TABLE, END, OBJECT, PLAIN = 0, 1, 2, 3, 4, 5, 6, 7, 8
-- Tables without objects in them go through LuaJIT's own serializer.
local has, buffers = pcall(require, 'string.buffer')
local writer, reader = has and buffers.new(256), has and buffers.new()
local function plain(v, depth)
	if depth > 60 or getmetatable(v) and v.typeOf then return false end
	for k, x in next, v do
		local a, b = type(k), type(x)
		if a ~= 'string' and a ~= 'number' and a ~= 'boolean' then return false end
		if b == 'table' then if not plain(x, depth + 1) then return false end
		elseif b ~= 'number' and b ~= 'string' and b ~= 'boolean' then return false end
	end
	return true
end
local pack
local extra = { [6] = 'name', [7] = 'format' }
local function pack_object(v)
	local ref = v._data and v.b or v._name == 'Channel' and v.c or v._name == 'Thread' and v.t
	if not ref then error('boolean, number, string, love type, or table expected', 0) end
	local kind = v._data and v.b.kind or v._name == 'Channel' and 4 or 5
	buf[at] = OBJECT at = at + 1
	word(kind)
	ffi.cast('uint64_t *', buf + at)[0] = addr(ref) at = at + 8
	-- The message owns a reference until somebody takes it.
	api.blob_keep(addr(ref))
	kept[#kept + 1] = addr(ref)
	if extra[kind] then text(tostring(v[extra[kind]])) end
	if kind == 7 then if at + 16 > room then grow(16) end ffi.cast('double *', buf + at)[0] = v.whole at = at + 8 end
end
function pack(v, depth)
	if at + 32 > room then grow(32) end
	local ty = type(v)
	if ty == 'number' then
		buf[at] = NUMBER
		ffi.cast('double *', buf + at + 1)[0] = v
		at = at + 9
	elseif ty == 'string' then buf[at] = STRING at = at + 1 text(v)
	elseif ty == 'boolean' then buf[at] = v and TRUE or FALSE at = at + 1
	elseif ty == 'nil' then buf[at] = NIL at = at + 1
	elseif ty == 'table' then
		if v._name and getmetatable(v) and v.typeOf then return pack_object(v) end
		if depth > 100 then error('Cycle detected in table', 0) end
		buf[at] = TABLE at = at + 1
		for k, x in pairs(v) do pack(k, depth + 1) pack(x, depth + 1) end
		if at + 1 > room then grow(1) end
		buf[at] = END at = at + 1
	else
		error('boolean, number, string, love type, or table expected', 0)
	end
end

local p
local function read_text() local n = ffi.cast('uint32_t *', p)[0] local s = ffi.string(p + 4, n) p = p + 4 + n return s end
local wrap_channel, wrap_thread
local STOP = {}
local function unpack_value()
	local tag = p[0]
	p = p + 1
	if tag == NUMBER then local v = ffi.cast('double *', p)[0] p = p + 8 return v
	elseif tag == STRING then return read_text()
	elseif tag == TRUE then return true
	elseif tag == FALSE then return false
	elseif tag == NIL then return nil
	elseif tag == END then return STOP
	elseif tag == TABLE then
		local out = {}
		while true do
			local k = unpack_value()
			if k == STOP then return out end
			out[k] = unpack_value()
		end
	end
	local kind = ffi.cast('uint32_t *', p)[0]
	local ref = ffi.cast('uint64_t *', p + 4)[0]
	p = p + 12
	if kind == 4 then return wrap_channel(ref) elseif kind == 5 then return wrap_thread(ref) end
	if kind == 2 then N.use 'image' elseif kind == 3 then N.use 'sound' end
	local class, o = N.data_kinds[kind], {}
	if extra[kind] then o[extra[kind]] = read_text() end
	if kind == 7 then o.whole = ffi.cast('double *', p)[0] p = p + 8 end
	N.adopt(ref, class, o)
	return class._ready and class._ready(o) or o
end
local function send(c, v)
	if has and type(v) == 'table' and plain(v, 0) then
		writer:reset():put('\8'):encode(v)
		local from, n = writer:ref()
		return tonumber(api.chan_push(c, addr(from), n))
	end
	at = 0
	for i = 1, #kept do kept[i] = nil end
	local ok, err = pcall(pack, v, 0)
	if not ok then
		for _, ref in ipairs(kept) do
			-- Not sent after all.
			api.blob_drop(ref)
		end
		error(err, 3)
	end
	return tonumber(api.chan_push(c, addr(buf), at))
end
local Bytes, Words = ffi.typeof 'uint8_t *', ffi.typeof 'uint64_t *'
local function read_message(message)
	if p[0] == PLAIN then return reader:set(p + 1, tonumber(ffi.cast(Words, message)[1]) - 1):decode() end
	return unpack_value()
end
local function receive(message)
	if message == 0 then return nil end
	p = ffi.cast(Bytes, message) + 16
	local v = read_message(message)
	api.free(message)
	return v
end

-- Channels -----------------------------------------------------------------

local function drop_channel(c)
	c = addr(c)
	if api.chan_drop(c) == 0 then return end
	while receive(api.chan_pop(c, 0)) ~= nil do end
	api.chan_free(c)
end
function wrap_channel(a) return setmetatable({ c = ffi.gc(ffi.cast('b2d_Chan *', a), drop_channel) }, Channel) end
Channel.__eq = function(a, b) return addr(a.c) == addr(b.c) end
function t.newChannel() return wrap_channel(api.chan_new()) end
local names = {}
function t.getChannel(name)
	if not names[name] then names[name] = wrap_channel(api.chan_named(root, addr(name), #name)) end
	return names[name]
end
function Channel:push(v)
	if v == nil then N.bad(1, 'push', 'boolean, number, string, love type, or table', v) end
	return send(self.c, v)
end
function Channel:supply(v, timeout)
	if v == nil then N.bad(1, 'supply', 'boolean, number, string, love type, or table', v) end
	local id = send(self.c, v)
	return api.chan_wait(addr(self.c), id, timeout and timeout * 1000 or -1) ~= 0
end
function Channel:pop()
	-- Looking without the lock is safe: at worst a new message is seen next time.
	if self.c.count == 0 then return nil end
	return receive(api.chan_pop(addr(self.c), 0))
end
function Channel:demand(timeout) return receive(api.chan_pop(addr(self.c), timeout and timeout * 1000 or -1)) end
function Channel:getCount() return tonumber(self.c.count) end
function Channel:hasRead(id) return tonumber(self.c.taken) >= id end
function Channel:peek()
	api.chan_lock(self.c)
	local v
	if self.c.head ~= 0 then
		-- Read a copy, with references of its own.
		p = ffi.cast(Bytes, self.c.head) + 16
		v = read_message(tonumber(self.c.head))
		local function keep(x)
			if type(x) ~= 'table' then return end
			if x._data then api.blob_keep(addr(x.b)) elseif x._name == 'Channel' then api.blob_keep(addr(x.c)) elseif x._name == 'Thread' then api.blob_keep(addr(x.t))
			else for a, b in pairs(x) do keep(a) keep(b) end end
		end
		keep(v)
	end
	api.chan_unlock(self.c)
	return v
end
function Channel:clear()
	while self.c.count > 0 do receive(api.chan_pop(addr(self.c), 0)) end
end
function Channel:performAtomic(fn, ...)
	api.chan_lock(self.c)
	local out = { pcall(fn, self, ...) }
	api.chan_unlock(self.c)
	if not out[1] then error(out[2], 0) end
	return unpack(out, 2, table.maxn(out))
end

-- Threads ------------------------------------------------------------------

local function drop_thread(x) api.thread_drop(addr(x)) end
function wrap_thread(a) return setmetatable({ t = ffi.gc(ffi.cast('b2d_Thread *', a), drop_thread) }, Thread) end
local running = {}
function t.newThread(src)
	local code, name = src, '=[thread]'
	if type(src) == 'string' and (#src >= 1024 or src:find '\n') then name = '@Thread code'
	else
		code, name = N.contents(src, 'newThread')
		name = '@' .. name
	end
	return wrap_thread(api.thread_new(addr(root), addr(code), #code, addr(name), #name))
end
function Thread:start(...)
	local c = api.chan_new()
	local box = ffi.cast('b2d_Chan *', c)
	send(box, { files = love.filesystem._state(), n = select('#', ...) })
	for i = 1, select('#', ...) do send(box, { (select(i, ...)) }) end
	if api.thread_start(addr(self.t), c) == 0 then drop_channel(box) return false end
	self.told = false
	running[self] = true
	return true
end
function t._arguments(x)
	local box = ffi.cast('b2d_Chan *', x.args)
	local first = receive(api.chan_pop(x.args, 0))
	for i = 1, first.n do first[i] = receive(api.chan_pop(x.args, 0))[1] end
	drop_channel(box)
	return first
end
function Thread:wait() api.thread_wait(addr(self.t)) end
function Thread:isRunning() return api.thread_running(addr(self.t)) ~= 0 end
function Thread:getError()
	if self:isRunning() or self.t.error == 0 then return nil end
	return ffi.string(ffi.cast('const char *', self.t.error))
end
--- Tell the game about threads that failed. Called with every event pump.
function t._failures(push)
	for x in pairs(running) do
		if not x:isRunning() then
			running[x] = nil
			local err = x:getError()
			if err then push('threaderror', x, err) end
		end
	end
end
return t
