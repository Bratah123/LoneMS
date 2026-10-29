--!strict
-- Twilight of Gods for one party. The fight itself is the server's encounter
local field = {
	twilightOfGods = 270050100,
}

-- Time to pick up the drops once Pink Bean falls
local LOOT_SECONDS = 2 * 60

return {
	fields = { field.twilightOfGods },
	-- An hour for the whole fight, then out through the field's forcedReturn
	timeLimit = 60 * 60,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if instance.state.started == nil then
			instance.state.started = true
			instance:startEncounter()
		end
	end,
	onEncounterEnd = function(instance: Instance, result: string)
		if result == "cleared" then
			instance:setTimeLimit(LOOT_SECONDS)
		else
			instance:finish()
		end
	end,
}
