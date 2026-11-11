--!strict
local auguries = require("lib/luminous_auguries")
local questId = 25605
local entry = auguries.collections[questId]

return {
	fields = { entry.field },
	returnField = 101000200,
	timeLimit = 1200,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if user:quest(questId).state ~= 1 then instance:finish() return end
		if instance.state.cleared == true then
			user:quest(questId):setEx("recovered", "1")
			auguries.recoverCollection(user, questId)
			instance:finish()
		elseif instance.state.spawned == nil then
			instance.state.spawned = true
			if instance:mobCount(fieldId, entry.mob) == 0 then
				instance:spawnMobs(fieldId, entry.mob, entry.x, entry.y)
			end
			user:message("Defeat the guardian to recover the crystal.")
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == entry.mob and instance:mobCount(fieldId, entry.mob) == 0 then
			instance.state.cleared = true
			instance:setTimer("reward", 1)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "reward" then instance:warpAll(entry.field) end
	end,
}
