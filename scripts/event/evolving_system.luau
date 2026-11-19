--!strict
local evolution = require("lib/evolving_system")

local fields = { evolution.control }
for _, id in evolution.links do
	table.insert(fields, id)
end
for id = evolution.firstSkin, evolution.lastSkin do
	table.insert(fields, id)
end

return {
	fields = fields,
	returnField = evolution.lab,
	partyQuest = {
		pquest = 1321,
		entryFields = { evolution.lab },
		preparedEntry = true,
		solo = true,
		wholeParty = true,
		requiredQuest = 1807,
		sharedPickups = { 4310060 },
		daily = { quest = 1817, limit = 3 },
		timeLimit = 15 * 60,
		showClock = false,
		mobScaling = "party",
	},
	stages = { { field = evolution.control, clear = { kind = "script" } } },
	onMobDie = function(instance: Instance, templateId: number, fieldId: number)
		if fieldId == evolution.links[3] and templateId == 9306203 and instance:mobCount(fieldId, 9306202) == 0 then
			instance:spawnMobs(fieldId, 9306202, 138, -327)
			return
		end
		if fieldId ~= evolution.links[5] and (fieldId < evolution.firstSkin or fieldId > evolution.lastSkin) then
			return
		end
		if templateId == 9306004 and instance:mobCount(fieldId, 9306005) < 5 then
			instance:spawnMobs(fieldId, 9306005, 212, 76)
		elseif templateId == 9306005 and instance:mobCount(fieldId, 9306005) == 0 and instance:mobCount(fieldId, 9306100) == 0 then
			instance:spawnMobs(fieldId, 9306100, 212, 76)
		end
	end,
	onSignal = function(instance: Instance, name: string, characterId: number, fieldId: number?)
		if name == "generator" and (fieldId == evolution.links[1] or fieldId == evolution.links[8]) then
			instance:removeMobs(fieldId)
			local field = instance:field(fieldId)
			if field ~= nil then
				field:setMobRespawn(true)
			end
		elseif name == "leave" then
			instance:finish()
		end
	end,
}
