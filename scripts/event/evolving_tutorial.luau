--!strict
local evolution = require("lib/evolving_system")
local link = evolution.links[1]

return {
	fields = { evolution.control, link },
	returnField = evolution.lab,
	partyQuest = {
		pquest = 1321,
		entryFields = { evolution.lab },
		solo = true,
		mobScaling = "partyRows",
		timeLimit = evolution.timeLimit,
	},
	stages = { { field = evolution.control, clear = { kind = "script" } } },
	onFail = evolution.onFail,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if user:questState(1805) == 1 or user:questState(1806) == 1 then
			local field = instance:field(fieldId)
			if field ~= nil and field:findNpc(9075007) == 0 then
				field:spawnNpc(9075007, user.x, user.y)
			end
		end
	end,
	onSignal = function(instance: Instance, name: string)
		if name == "generator" then
			instance:removeMobs(link)
			local field = instance:field(link)
			if field ~= nil then
				field:setMobRespawn(true)
			end
		elseif name == "leave" then
			instance:finish()
		end
	end,
}
