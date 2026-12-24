-- love.filesystem: a save folder in front of the game's folder or .b2d file.
local N = ...
local ffi, api = N.ffi, N.api
local data = N.use 'data'
local fs = {}
ffi.cdef [[
typedef struct { int kind; uint64_t size; int64_t made, changed, used; } b2d_PathInfo;
bool b2d_sdl_path(const char *, b2d_PathInfo *) __asm__("SDL_GetPathInfo");
bool b2d_sdl_mkdir(const char *) __asm__("SDL_CreateDirectory");
bool b2d_sdl_remove(const char *) __asm__("SDL_RemovePath");
typedef struct { uint64_t ino; int64_t off; uint16_t len; uint8_t kind; char name[256]; } b2d_Dirent;
void *b2d_opendir(const char *) __asm__("opendir");
b2d_Dirent *b2d_readdir(void *) __asm__("readdir");
int b2d_closedir(void *) __asm__("closedir");
ptrdiff_t b2d_readlink(const char *, char *, size_t) __asm__("readlink");
char *b2d_getcwd(char *, size_t) __asm__("getcwd");
char *b2d_realpath(const char *, char *) __asm__("realpath");
]]
local C = ffi.C
local info = ffi.new 'b2d_PathInfo'
local buf = ffi.new 'char[4097]'

-- Where files come from, first match first. A mount has a `root` folder, or the `files` of an archive.
local mounts = {}
local source, identity, appended, fused, save_mount = nil, nil, false, false, nil
local paths, c_paths = '?.lua;?/init.lua', '??'
local symlinks = true

local home = os.getenv 'HOME' or '/'
local appdata = os.getenv 'XDG_DATA_HOME'
if not appdata or appdata == '' then appdata = home .. '/.local/share' end

local function stat(p) if C.b2d_sdl_path(p, info) and info.kind ~= 0 then return info.kind == 1 and 'file' or info.kind == 2 and 'directory' or 'other' end end
local function real(p)
	if C.b2d_realpath(p, buf) == nil then return nil end
	return ffi.string(buf)
end

--- Tidy a game path; nil if it points outside of the game.
local function clean(p)
	if type(p) ~= 'string' then return nil end
	local out = {}
	for part in p:gmatch '[^/]+' do
		if part == '..' then return nil end
		if part ~= '.' then out[#out + 1] = part end
	end
	return table.concat(out, '/')
end

-- Archives ----------------------------------------------------------------

local function u16(s, i) local a, b = s:byte(i, i + 1) return a + b * 256 end
local function u32(s, i) local a, b, c, d = s:byte(i, i + 3) return a + b * 256 + c * 65536 + d * 16777216 end
--- Index a zip archive, which may sit at the end of another file.
local function open_zip(s)
	local at
	for i = #s - 21, math.max(1, #s - 65557), -1 do
		if s:byte(i) == 0x50 and s:sub(i, i + 3) == 'PK\5\6' then at = i break end
	end
	if not at then return nil end
	local count, size, start = u16(s, at + 10), u32(s, at + 12), u32(s, at + 16)
	local shift = at - 1 - size - start
	if shift < 0 then return nil end
	local files, dirs = {}, { [''] = {} }
	local function folder(p)
		if dirs[p] then return dirs[p] end
		dirs[p] = {}
		local up, name = p:match '^(.*)/([^/]+)$'
		folder(up or '')[name or p] = true
		return dirs[p]
	end
	local i = start + shift + 1
	for _ = 1, count do
		if s:sub(i, i + 3) ~= 'PK\1\2' then return nil end
		local n, extra, comment = u16(s, i + 28), u16(s, i + 30), u16(s, i + 32)
		local name = s:sub(i + 46, i + 45 + n)
		local p = clean(name)
		if p and p ~= '' then
			if name:sub(-1) == '/' then folder(p)
			else
				files[p] = { method = u16(s, i + 10), packed = u32(s, i + 20), size = u32(s, i + 24), at = u32(s, i + 42) + shift + 1 }
				local up, leaf = p:match '^(.*)/([^/]+)$'
				folder(up or '')[leaf or p] = true
			end
		end
		i = i + 46 + n + extra + comment
	end
	return { zip = s, files = files, dirs = dirs }
end
local function unzip(m, f)
	local from = f.at + 30 + u16(m.zip, f.at + 26) + u16(m.zip, f.at + 28)
	local raw = m.zip:sub(from, from + f.packed - 1)
	if f.method == 0 then return raw end
	if f.size == 0 then return '' end
	return N.taken(api.decompress(3, raw, #raw, N.size_out))
end

--- Read a real file whole.
local function slurp(p)
	local f, err = io.open(p, 'rb')
	if not f then return nil, err end
	local s = f:read '*a'
	f:close()
	return s, s and nil or 'Could not read ' .. p
end

-- Looking up --------------------------------------------------------------

--- The path inside a mount, or nil if the mount does not cover it.
local function within(m, p)
	if m.point == '' then return p end
	if p == m.point then return '' end
	if p:sub(1, #m.point + 1) == m.point .. '/' then return p:sub(#m.point + 2) end
end
local function find(p)
	p = clean(p)
	if not p then return nil end
	for _, m in ipairs(mounts) do
		local q = within(m, p)
		if q then
			if m.root then
				local full = q == '' and m.root or m.root .. '/' .. q
				local kind = stat(full)
				if kind then return m, full, kind, tonumber(info.size), tonumber(info.changed) / 1e9 end
			elseif m.files[q] then return m, m.files[q], 'file', m.files[q].size
			elseif m.dirs[q] then return m, q, 'directory', 0 end
		end
	end
	for _, m in ipairs(mounts) do if m.point:sub(1, #p + 1) == p .. '/' then return m, nil, 'directory', 0 end end
end

function fs.getInfo(p, filter, out)
	if type(filter) == 'table' then filter, out = nil, filter end
	local m, _, kind, size, changed = find(p)
	if not m or filter and filter ~= kind then return nil end
	out = out or {}
	out.type, out.size, out.modtime = kind, kind == 'file' and size or nil, changed and math.floor(changed) or nil
	return out
end
function fs.exists(p) return fs.getInfo(p) ~= nil end
function fs.isFile(p) return fs.getInfo(p, 'file') ~= nil end
function fs.isDirectory(p) return fs.getInfo(p, 'directory') ~= nil end
function fs.isSymlink() return false end
function fs.getSize(p) local i = fs.getInfo(p, 'file') if i then return i.size end return nil, 'File does not exist' end
function fs.getLastModified(p) local i = fs.getInfo(p) if i then return i.modtime end return nil, 'File does not exist' end

local function contents(p)
	local m, at, kind = find(p)
	if not m or kind ~= 'file' then return nil, 'Could not open file ' .. tostring(p) .. '. Does not exist.' end
	if m.root then return slurp(at) end
	return unzip(m, at) or nil, 'Could not unpack ' .. p
end
function fs.read(a, b, c)
	local container, name, n = 'string', a, b
	if type(b) == 'string' then container, name, n = a, b, c end
	local s, err = contents(name)
	if not s then return nil, err end
	if n and n < #s then s = s:sub(1, n) end
	if container == 'data' then return N.file_data(s, name), #s end
	return s, #s
end

local function save_path(p)
	p = clean(p)
	if not p then return nil, 'Invalid path.' end
	if not save_mount then return nil, 'Could not set write directory.' end
	if not save_mount.made then
		C.b2d_sdl_mkdir(save_mount.root)
		save_mount.made = true
	end
	return save_mount.root .. (p == '' and '' or '/' .. p)
end
local function store(p, v, n, mode)
	local full, err = save_path(p)
	if not full then return nil, err end
	if type(v) == 'table' and v._data then v = v:getString() elseif type(v) == 'number' then v = tostring(v) end
	if type(v) ~= 'string' then N.bad(2, 'write', 'string or Data', v) end
	if n and n < #v then v = v:sub(1, n) end
	local f, why = io.open(full, mode)
	if not f then return nil, 'Could not open file ' .. p .. ' (' .. tostring(why):gsub('^.*: ', '') .. ')' end
	local ok, bad = f:write(v)
	local closed = f:close()
	if not ok or not closed then return nil, bad or 'Data could not be written.' end
	return true
end
function fs.write(p, v, n) return store(p, v, n, 'wb') end
function fs.append(p, v, n) return store(p, v, n, 'ab') end
function fs.createDirectory(p) local full = save_path(p) return full ~= nil and C.b2d_sdl_mkdir(full) end
function fs.remove(p)
	local full = save_path(p)
	if not full or not stat(full) then return false end
	return C.b2d_sdl_remove(full)
end

function fs.getDirectoryItems(p, fn)
	local out, seen = {}, {}
	p = clean(p)
	if not p then return out end
	local function add(name) if not seen[name] then seen[name] = true out[#out + 1] = name end end
	for _, m in ipairs(mounts) do
		local q = within(m, p)
		if q and m.root then
			local dir = C.b2d_opendir(q == '' and m.root or m.root .. '/' .. q)
			if dir ~= nil then
				while true do
					local e = C.b2d_readdir(dir)
					if e == nil then break end
					local name = ffi.string(e.name)
					if name ~= '.' and name ~= '..' then add(name) end
				end
				C.b2d_closedir(dir)
			end
		elseif q and m.dirs[q] then
			for name in pairs(m.dirs[q]) do add(name) end
		elseif not q and m.point:sub(1, p == '' and 0 or #p + 1) == (p == '' and '' or p .. '/') then
			add(m.point:sub(p == '' and 1 or #p + 2):match '^[^/]+')
		end
	end
	table.sort(out)
	if fn then for _, name in ipairs(out) do fn(name) end end
	return out
end
function fs.getRealDirectory(p)
	local m = find(p)
	if not m then return nil, 'File does not exist on disk.' end
	return m.root or m.archive
end
function fs.lines(p)
	local s, err = contents(p)
	if not s then error(err, 2) end
	return N.lines(s)
end
function N.lines(s)
	local at = 1
	return function()
		if at > #s then return nil end
		local e = s:find('\n', at, true)
		local line = s:sub(at, (e or #s + 1) - 1):gsub('\r$', '')
		at = (e or #s) + 1
		return line
	end
end
function fs.load(p)
	local s, err = contents(p)
	if not s then return nil, err end
	return loadstring(s, '@' .. p)
end

-- Where the game and its saves are ----------------------------------------

local function mount(root_or_zip, point, last, archive)
	local m = type(root_or_zip) == 'table' and root_or_zip or { root = root_or_zip }
	m.point, m.archive = clean(point or '') or '', archive
	if last then mounts[#mounts + 1] = m else table.insert(mounts, 1, m) end
	return m
end
function fs.init() end
function fs.setFused(on) fused = on end
function fs.isFused() return fused end
function fs._setAndroidSaveExternal() end
function fs.getExecutablePath()
	local n = tonumber(C.b2d_readlink('/proc/self/exe', buf, 4096))
	return n > 0 and ffi.string(buf, n) or ''
end
function fs.getWorkingDirectory() return C.b2d_getcwd(buf, 4096) ~= nil and ffi.string(buf) or '' end
function fs.getUserDirectory() return home end
function fs.getAppdataDirectory() return appdata end
function fs.getSaveDirectory() return appdata .. (fused and '/' or '/love/') .. (identity or '') end
fs._real = real
function fs.getSource() return source or '' end
function fs.getSourceBaseDirectory() return (source or ''):match '^(.*)/[^/]*$' or '' end
function fs.setSource(p)
	if source then error('Could not set source.', 2) end
	local full = real(p)
	local kind = full and stat(full)
	if kind == 'directory' then mount(full, '', true)
	elseif kind == 'file' then
		local z = open_zip(assert(slurp(full)))
		if not z then error('Could not set source.', 2) end
		mount(z, '', true, full)
	else error('Could not set source.', 2) end
	source = full
end
function fs.setIdentity(name, last)
	if save_mount then for i, m in ipairs(mounts) do if m == save_mount then table.remove(mounts, i) break end end end
	identity, appended = name, last and true or false
	save_mount = mount(fs.getSaveDirectory(), '', appended)
end
function fs.getIdentity() return identity or '' end
function fs.setSymlinksEnabled(on) symlinks = on end
function fs.areSymlinksEnabled() return symlinks end
function fs.setRequirePath(p) paths = p end
function fs.getRequirePath() return paths end
function fs.setCRequirePath(p) c_paths = p end
function fs.getCRequirePath() return c_paths end

function fs.mount(what, point, last)
	if type(what) == 'table' and what._data then
		local name = what.name
		if type(point) == 'string' and type(last) == 'string' then name, point, last = point, last, nil end
		local z = open_zip(what:getString())
		if not z then return false end
		mount(z, point, last, name).from = what
		return true
	end
	if type(what) == 'table' and what._name == 'DroppedFile' then what = what.full end
	local full
	if what:sub(1, 1) == '/' then full = what
	else
		local m, at, kind = find(what)
		if not m then return false end
		if m.root then full = at
		else
			if kind ~= 'file' then return false end
			local z = open_zip(unzip(m, at) or '')
			if not z then return false end
			mount(z, point, last, what)
			return true
		end
	end
	if stat(full) == 'directory' then mount(full, point, last, what) return true end
	local s = slurp(full)
	local z = s and open_zip(s)
	if not z then return false end
	mount(z, point, last, what)
	return true
end
function fs.unmount(what)
	for i, m in ipairs(mounts) do
		if m ~= save_mount and (m.archive == what or m.from == what) then table.remove(mounts, i) return true end
	end
	return false
end

--- What another thread needs to see the same files, and how it takes it over.
function fs._state()
	local list = {}
	for i, m in ipairs(mounts) do
		if m ~= save_mount then list[#list + 1] = { root = m.root, zip = m.zip, point = m.point, archive = m.archive } end
	end
	return { mounts = list, source = source, identity = identity, appended = appended, fused = fused, paths = paths, c_paths = c_paths }
end
function fs._join(s)
	source, fused, paths, c_paths = s.source, s.fused, s.paths, s.c_paths
	for _, m in ipairs(s.mounts) do mount(m.root or open_zip(m.zip), m.point, true, m.archive) end
	if s.identity then fs.setIdentity(s.identity, s.appended) end
end

-- Files -------------------------------------------------------------------

local File = N.class 'File'
local DroppedFile = N.class('DroppedFile', File)
N.File = File
function fs.newFile(name, mode)
	local f = setmetatable({ name = name, mode = 'c', at = 0 }, File)
	if mode and mode ~= 'c' then
		local ok, err = f:open(mode)
		if not ok then return nil, err end
	end
	return f
end
function File:open(mode)
	if self.mode ~= 'c' then return false, 'File is already open.' end
	if mode == 'r' then
		if self.full then self.f = io.open(self.full, 'rb') or nil
		else
			local m, at, kind = find(self.name)
			if not m or kind ~= 'file' then return false, 'Could not open file ' .. self.name .. '. Does not exist.' end
			if m.root then self.f = io.open(at, 'rb') else self.s = unzip(m, at) end
		end
		if not self.f and not self.s then return false, 'Could not open file ' .. self.name end
	elseif mode == 'w' or mode == 'a' then
		local full, err = save_path(self.name)
		if self.full then full = self.full elseif not full then return false, err end
		local f, why = io.open(full, mode .. 'b')
		if not f then return false, 'Could not open file ' .. self.name .. ' (' .. tostring(why) .. ')' end
		self.f = f
	elseif mode ~= 'c' then
		error("Invalid file open mode '" .. tostring(mode) .. "'", 2)
	end
	self.mode, self.at = mode, 0
	return true
end
function File:close()
	if self.mode == 'c' then return false end
	if self.f then self.f:close() end
	self.f, self.s, self.mode = nil, nil, 'c'
	return true
end
File._free = File.close
function File:isOpen() return self.mode ~= 'c' end
function File:getMode() return self.mode end
function File:getFilename() return self.full or self.name end
function File:getExtension() return self.name:match '%.([^./]*)$' or '' end
function File:getSize()
	if self.s then return #self.s end
	if self.f then
		self.f:flush()
		local at = self.f:seek()
		local n = self.f:seek 'end'
		self.f:seek('set', at)
		return n
	end
	if self.full then return stat(self.full) and tonumber(info.size) end
	return fs.getSize(self.name)
end
function File:read(a, b)
	local container, n = 'string', a
	if type(a) == 'string' then container, n = a, b end
	local shut = self.mode == 'c'
	if shut then
		local ok, err = self:open 'r'
		if not ok then return nil, err end
	elseif self.mode ~= 'r' then return nil, 'File is not opened for reading.' end
	local s
	if self.s then
		s = self.s:sub(self.at + 1, n and self.at + n or -1)
		self.at = self.at + #s
	else
		s = n and self.f:read(n) or not n and self.f:read '*a' or ''
	end
	if shut then self:close() end
	if container == 'data' then return N.file_data(s, self.name), #s end
	return s, #s
end
function File:write(v, n)
	if self.mode ~= 'w' and self.mode ~= 'a' then return false, 'File is not opened for writing.' end
	if type(v) == 'table' then v = v:getString() end
	v = tostring(v)
	local ok, err = self.f:write(n and v:sub(1, n) or v)
	return ok ~= nil, err
end
function File:flush() if self.mode == 'w' or self.mode == 'a' then self.f:flush() return true end return false, 'File is not opened for writing.' end
function File:tell() if self.f then return self.f:seek() end return self.at end
function File:seek(to)
	if self.mode == 'c' then return false end
	if self.f then return self.f:seek('set', to) ~= nil end
	if to > #self.s then return false end
	self.at = to
	return true
end
function File:isEOF() return self.mode == 'r' and self:tell() >= self:getSize() end
function File:lines()
	if self.mode ~= 'r' then
		if self.mode ~= 'c' or not self:open 'r' then error('File needs to stay in read mode.', 2) end
	end
	return N.lines((self:read()))
end
function File:setBuffer(kind, size)
	if self.f then self.f:setvbuf(({ none = 'no', line = 'line', full = 'full' })[kind] or error("Invalid file buffer mode '" .. tostring(kind) .. "'", 2), size) end
	self.buffer, self.buffer_size = kind, size
	return true
end
function File:getBuffer() return self.buffer or 'none', self.buffer_size or 0 end
function fs._drop(p, push)
	if stat(p) == 'directory' then return push('directorydropped', p) end
	push('filedropped', setmetatable({ name = p, full = p, mode = 'c', at = 0 }, DroppedFile))
end

--- What a loading function was given (a path, File or Data) as bytes and a name.
function N.contents(v, fn)
	if type(v) == 'string' then
		local s, err = contents(v)
		if not s then error(err, 3) end
		return s, v
	elseif type(v) == 'table' and v._data then return v:getString(), v.name or v._name
	elseif type(v) == 'table' and v.read then
		local s, err = v:read()
		if not s then error(err, 3) end
		return s, v.name
	end
	return N.bad(1, fn, 'filename, File, or FileData', v)
end
function fs.newFileData(a, name)
	if name then return N.file_data(type(a) == 'table' and a:getString() or a, name) end
	local ok, s, from = pcall(N.contents, a, 'newFileData')
	if not ok then return nil, s end
	return N.file_data(s, from)
end

-- require ------------------------------------------------------------------

table.insert(package.loaders, 2, function(name)
	local tried, p = {}, name:gsub('%.', '/')
	for pattern in paths:gmatch '[^;]+' do
		local file = pattern:gsub('%?', (p:gsub('%%', '%%%%')))
		local s = fs.getInfo(file, 'file') and contents(file)
		if s then return assert(loadstring(s, '@' .. file)) end
		tried[#tried + 1] = "\n\tno '" .. file .. "' in LOVE game directories."
	end
	return table.concat(tried)
end)
table.insert(package.loaders, 3, function(name)
	local p = name:gsub('%.', '/')
	for pattern in c_paths:gmatch '[^;]+' do
		local file = pattern:gsub('%?%?', p .. '.so'):gsub('%?', (p:gsub('%%', '%%%%')))
		local m, at, kind = find(file)
		if m and m.root and kind == 'file' then
			local fn, err = package.loadlib(at, 'luaopen_' .. name:gsub('^.*%-', ''):gsub('%.', '_'))
			return fn or error(err, 0)
		end
	end
	return "\n\tno file '" .. p .. "' in LOVE paths."
end)
return fs
