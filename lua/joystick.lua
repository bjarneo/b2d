-- love.joystick
local N = ...
N.sdl = N.sdl or N.load 'sdl'
local ffi, sdl = N.ffi, N.sdl
local j = {}
local Joystick = N.class 'Joystick'
local list, known, serial = {}, {}, 0
local axes = { [0] = 'leftx', 'lefty', 'rightx', 'righty', 'triggerleft', 'triggerright' }
local buttons = { [0] = 'a', 'b', 'x', 'y', 'back', 'guide', 'start', 'leftstick', 'rightstick', 'leftshoulder', 'rightshoulder',
	'dpup', 'dpdown', 'dpleft', 'dpright', 'misc1', 'paddle1', 'paddle2', 'paddle3', 'paddle4', 'touchpad' }
local axis_of, button_of = {}, {}
for i, n in pairs(axes) do axis_of[n] = i end
for i, n in pairs(buttons) do button_of[n] = i end
local hats = { [0] = 'c', 'u', 'r', 'ru', 'd', nil, 'rd', nil, 'l', 'lu', nil, nil, 'ld' }
function j._hat(v) return hats[v] or 'c' end
function j._axis(i) return axes[i] end
function j._button(i) return buttons[i] end
sdl.b2d_sdl_init(0x2200)

function j._find(id) return known[id] end
function j._add(id)
	if known[id] then return nil end
	local h = sdl.b2d_sdl_joy_open(id)
	if h == nil then return nil end
	serial = serial + 1
	local guid = sdl.b2d_sdl_joy_guid(h)
	local hex = {}
	for i = 0, 15 do hex[i + 1] = ('%02x'):format(guid.data[i]) end
	local s = setmetatable({ h = h, id = id, serial = serial, guid = table.concat(hex), pad = sdl.b2d_sdl_is_pad(id) and sdl.b2d_sdl_pad_open(id) or nil }, Joystick)
	if s.pad == nil then s.pad = nil end
	known[id] = s
	list[#list + 1] = s
	return s
end
function j._remove(s)
	known[s.id] = nil
	for i, o in ipairs(list) do if o == s then table.remove(list, i) break end end
	s.off = true
end
do
	local n = ffi.new 'int[1]'
	local ids = sdl.b2d_sdl_joysticks(n)
	for i = 0, n[0] - 1 do j._add(ids[i]) end
	sdl.b2d_sdl_free(ids)
end
function j.getJoysticks() local out = {} for i, s in ipairs(list) do out[i] = s end return out end
function j.getJoystickCount() return #list end
-- The mappings that the game changed or added, by GUID.
local mappings = {}
local function mapping(guid)
	local p = sdl.b2d_sdl_guid_mapping(sdl.b2d_sdl_guid(guid))
	if p == nil then return nil end
	local s = ffi.string(p):gsub(',?$', ',')
	sdl.b2d_sdl_free(p)
	return s
end
function j.getGamepadMappingString(guid) return mapping(guid) end
local hat_bits = { u = 1, r = 2, d = 4, l = 8 }
function j.setGamepadMapping(guid, input, kind, index, hat)
	if not axis_of[input] and not button_of[input] then error("Invalid gamepad axis/button: " .. tostring(input), 2) end
	local from
	if kind == 'axis' then from = 'a' .. index - 1
	elseif kind == 'button' then from = 'b' .. index - 1
	elseif kind == 'hat' then from = 'h' .. index - 1 .. '.' .. (hat_bits[hat] or error("Invalid joystick hat: '" .. tostring(hat) .. "'", 2))
	else error("Invalid joystick input type: '" .. tostring(kind) .. "'", 2) end
	local names = { triggerleft = 'lefttrigger', triggerright = 'righttrigger' }
	input = names[input] or input
	local s = mapping(guid) or guid .. ',Controller,'
	local id, name, rest = s:match '^([^,]*),([^,]*),(.*)$'
	local kept = {}
	for part in rest:gmatch '[^,]+' do
		local to, source = part:match '^(.-):(.*)$'
		if to ~= input and source ~= from then kept[#kept + 1] = part end
	end
	table.insert(kept, 1, input .. ':' .. from)
	s = id .. ',' .. name .. ',' .. table.concat(kept, ',') .. ','
	mappings[guid] = true
	return sdl.b2d_sdl_add_mapping(s) >= 0
end
function j.saveGamepadMappings(file)
	local out = {}
	for guid in pairs(mappings) do out[#out + 1] = mapping(guid) end
	local s = table.concat(out, '\n') .. (#out > 0 and '\n' or '')
	if file then love.filesystem.write(file, s) end
	return s
end
function j.loadGamepadMappings(s)
	if #s < 256 and love.filesystem.getInfo(s) then s = love.filesystem.read(s) end
	for line in s:gmatch '[^\r\n]+' do if not line:match '^#' then sdl.b2d_sdl_add_mapping(line) mappings[line:match '^[^,]*'] = true end end
end
function Joystick:isConnected() return not self.off and sdl.b2d_sdl_joy_connected(self.h) end
function Joystick:getName() local n = sdl.b2d_sdl_joy_name(self.h) return n ~= nil and ffi.string(n) or 'Unknown' end
function Joystick:getID() return self.serial, self.id end
function Joystick:getGUID() return self.guid end
function Joystick:getDeviceInfo() return sdl.b2d_sdl_joy_vendor(self.h), sdl.b2d_sdl_joy_product(self.h), sdl.b2d_sdl_joy_version(self.h) end
function Joystick:getAxisCount() return self.off and 0 or sdl.b2d_sdl_joy_axes(self.h) end
function Joystick:getButtonCount() return self.off and 0 or sdl.b2d_sdl_joy_buttons(self.h) end
function Joystick:getHatCount() return self.off and 0 or sdl.b2d_sdl_joy_hats(self.h) end
local function level(v) return math.max(v / 32767, -1) end
function Joystick:getAxis(i) return self.off and 0 or level(sdl.b2d_sdl_joy_axis(self.h, i - 1)) end
function Joystick:getAxes() local out = {} for i = 1, self:getAxisCount() do out[i] = self:getAxis(i) end return unpack(out) end
function Joystick:getHat(i) return self.off and 'c' or j._hat(sdl.b2d_sdl_joy_hat(self.h, i - 1)) end
function Joystick:isDown(...)
	if self.off then return false end
	for i = 1, select('#', ...) do if sdl.b2d_sdl_joy_button(self.h, (select(i, ...)) - 1) then return true end end
	return false
end
function Joystick:isGamepad() return self.pad ~= nil end
function Joystick:getGamepadAxis(n)
	if not self.pad or self.off then return 0 end
	return level(sdl.b2d_sdl_pad_axis(self.pad, axis_of[n] or error("Invalid gamepad axis '" .. tostring(n) .. "'", 2)))
end
function Joystick:isGamepadDown(...)
	if not self.pad or self.off then return false end
	for i = 1, select('#', ...) do
		local n = select(i, ...)
		if sdl.b2d_sdl_pad_button(self.pad, button_of[n] or error("Invalid gamepad button '" .. tostring(n) .. "'", 2)) then return true end
	end
	return false
end
function Joystick:getGamepadMappingString()
	if not self.pad then return nil end
	local p = sdl.b2d_sdl_get_mapping(self.pad)
	if p == nil then return nil end
	local s = ffi.string(p)
	sdl.b2d_sdl_free(p)
	return s
end
function Joystick:isVibrationSupported() return not self.off and sdl.b2d_sdl_joy_rumble(self.h, 0, 0, 0) end
function Joystick:setVibration(a, b, seconds)
	a, b = a or 0, b or a or 0
	self.left, self.right = a, b
	return not self.off and sdl.b2d_sdl_joy_rumble(self.h, math.min(a, 1) * 65535, math.min(b, 1) * 65535, seconds and seconds > 0 and seconds * 1000 or 0xFFFFFFFF)
end
function Joystick:getVibration() return self.left or 0, self.right or 0 end
return j
