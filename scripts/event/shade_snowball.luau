--!strict
-- 38048 Finding Aran 2: a copy of 914050002 where the penguins throw snow for a minute
local maple = require("lib/shade_maple")
local shade = require("lib/shade")

local rule = maple.snowball
local arena = shade.field.snowball

return {
	fields = { arena },
	returnField = shade.field.straitIsland,
	timeLimit = rule.timeLimit,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = instance.state
		if state.cleared == true then
			state.done = true
			if maple.finishSnowballs(user) then
				user:message("You dodged the snowballs! The penguins are muttering about a kidnapper...")
			else
				user:message("You were knocked out by the snowballs. Talk to the Big Penguin to try again.")
			end
			instance:warp(user.id, shade.field.straitIsland)
			return
		end
		if state.started == true then
			return
		end
		state.started = true
		state.waves = 0
		instance:setTimer("wave", 1)
		user:message("Here come the snowballs! Dodge them for 1 minute.")
	end,
	onTimer = function(instance: Instance, name: string)
		local state = instance.state
		if state.cleared == true then
			return
		end
		if name == "wave" then
			state.waves = (state.waves or 0) + 1
			instance:createObstacleAtoms(arena, maple.snowWave())
			if state.waves < rule.waves then
				instance:setTimer("wave", rule.waveSeconds)
			else
				instance:setTimer("end", rule.settleSeconds)
			end
		elseif name == "end" then
			state.cleared = true
			instance:clearObstacleAtoms(arena)
			instance:warpAll(arena)
		end
	end,
	onLeave = function(instance: Instance, characterId: number, fieldId: number)
		local state = instance.state
		if state.cleared ~= true or state.done == true then
			instance:finish()
		end
	end,
}
