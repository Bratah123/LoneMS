--!strict
-- Zakum's Altar for one party. The fight itself is the server's encounter
local field = {
	zakumAltar = 280030100,
}

-- Time to pick up the drops once Zakum falls
local LOOT_SECONDS = 2 * 60

return {
	fields = { field.zakumAltar },
	-- An hour for the whole fight, then out through the altar's forcedReturn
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
