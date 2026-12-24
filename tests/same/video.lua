-- Videos: the clock is held at a moment, and what is on screen then is compared.
return function(tests, say, try, drawn)
	local g = love.graphics
	function tests.video()
		try('not a video', love.video.newVideoStream, 'main.lua') try('no sound', g.newVideo, 'media/v444.ogv', { audio = true })
		for _, name in ipairs { 'media/v420.ogv', 'media/v444.ogv' } do
			local v = g.newVideo(name)
			say(name, v:getDimensions(), v:getPixelWidth(), v:getPixelHeight(), v:isPlaying(), v:tell(), v:getFilter()) say('scaled', g.newVideo(name, { dpiscale = 2, audio = false }):getDimensions())
			say('source', v:getSource() ~= nil and v:getSource():type(), v:getStream():type(), v:getStream():getFilename())
			v:setSource() v:setFilter 'nearest'
			drawn(name .. ' before', function() g.draw(v, 5, 5, 0, .5) end)
			for _, t in ipairs { .02, .45, 1.02, 1.55, .85, .05, 1.35 } do
				v:play()
				local c = g.newCanvas(256, 192)
				for _ = 1, 25 do v:seek(t) love.timer.sleep(.004) g.setCanvas(c) g.draw(v) g.setCanvas() end
				say('at ' .. t, v:tell() - t < .05, v:isPlaying())
				drawn(name .. ' ' .. t, function() g.setColor(1, .8, .9) g.draw(v, 5, 5, .1, .7) end)
				if t == 1.55 then
					v:pause() local at = v:tell() love.timer.sleep(.01) say('paused', v:isPlaying(), v:tell() == at)
					v:seek(.3) say('moved', v:tell()) v:rewind() say('rewound', v:tell())
				end
			end
			v:pause()
			g.setShader(g.newShader 'vec4 effect(vec4 c, Image t, vec2 u, vec2 p) { return VideoTexel(u).bgra; }') drawn(name .. ' own shader', function() g.draw(v, 0, 0, 0, .8) end) g.setShader()
			v:seek(20) v:play() love.timer.sleep(.1) say('past the end', v:isPlaying()) v:seek(.5) love.timer.sleep(.05) say('back', v:isPlaying())
			local other = love.video.newVideoStream(name) other:setSync(v:getStream()) say('shared', other:isPlaying(), math.abs(other:tell() - v:tell()) < .01) try('bad sync', other.setSync, other, 5) other:setSync() v:pause() say('own again', other:isPlaying())
		end
	end
end
