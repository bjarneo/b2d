-- love.touch
local t, held = {}, {}
function t._set(id, v) held[tostring(id)] = v end
function t.getTouches() local out = {} for _, v in pairs(held) do out[#out + 1] = v.id end return out end
local function find(id) for _, v in pairs(held) do if v.id == id then return v end end error('Invalid active touch ID', 3) end
function t.getPosition(id) local v = find(id) return v.x, v.y end
function t.getPressure(id) return find(id).p end
return t
