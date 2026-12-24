# Files and data

## Two places

b2d looks for a file in the save folder first, and then in the game.

- **The game** is your folder or `.b2d` file. A game can only read from it.
- **The save folder** is the only place where a game can write.
  It is `~/.local/share/love/<identity>`. Set the identity in `conf.lua`.
  For a program from `b2d --fuse`, it is `~/.local/share/<identity>`.

Use `/` in paths. Upper and lower case letters are different.

## Save progress

```lua
local function save(state)
	local ok, message = love.filesystem.write('save.txt', ('%d\n%d'):format(state.level, state.score))
	if not ok then print('Could not save: ' .. message) end
end

local function load()
	if not love.filesystem.getInfo 'save.txt' then return { level = 1, score = 0 } end
	local level, score = love.filesystem.read 'save.txt':match '(%d+)\n(%d+)'
	return { level = tonumber(level) or 1, score = tonumber(score) or 0 }
end
```

Do not save Lua code and run it again. A person can change the file, and your game then runs their code.

## Read files

```lua
local text = love.filesystem.read 'level1.txt'
for line in love.filesystem.lines 'level1.txt' do print(line) end
for _, name in ipairs(love.filesystem.getDirectoryItems 'levels') do print(name) end
```

## Pack numbers and compress

```lua
local bytes = love.data.pack('string', '<I2 f', 640, 1.5)
local width, scale = love.data.unpack('<I2 f', bytes)

local small = love.data.compress('string', 'zlib', text)
local same = love.data.decompress('string', 'zlib', small)
```

## Threads

A thread does slow work while the game continues. Threads do not share variables. They send messages through channels.

```lua
-- worker.lua
local work, done = love.thread.getChannel 'work', love.thread.getChannel 'done'
while true do
	local job = work:demand()          -- wait for a message
	if job == 'stop' then break end
	done:push { name = job, text = love.filesystem.read(job) }
end
```

```lua
-- main.lua
local work, done = love.thread.getChannel 'work', love.thread.getChannel 'done'
local worker = love.thread.newThread 'worker.lua'
worker:start()
work:push 'level1.txt'

function love.update()
	local result = done:pop()          -- do not wait
	if result then print(result.name, #result.text) end
end

function love.threaderror(_, message) error(message) end
```

Threads cannot use `love.graphics`. They can load image and sound data for the game.
