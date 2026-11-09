--!strict
-- Secret Library (922030400) for one knight on The Book of Ancient (20881) and A Close Call (20882)
local cygnus = require("lib/cygnus_advancement")

-- The pause after the last henchman before the Chief Knight walks in
local clearedSeconds = 2

local function spawnHenchmen(instance: Instance, fieldId: number)
	for index = 0, cygnus.henchmanCount - 1 do
		local x = cygnus.henchmanFirstX + index * cygnus.henchmanSpacing
		instance:spawnMobs(fieldId, cygnus.mob.henchman, x, cygnus.libraryFloorY)
	end
end

return {
	fields = { cygnus.field.secretLibrary },
	returnField = cygnus.field.heliosLibrary,
	timeLimit = 20 * 60,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if fieldId ~= cygnus.field.secretLibrary or user.fieldId ~= fieldId then
			return
		end
		local here = user.field
		if instance.state.cleared == true then
			if here:findNpc(cygnus.npc.bookChiefKnight) == 0 then
				here:spawnNpc(cygnus.npc.bookChiefKnight, cygnus.bookChiefKnightX, cygnus.libraryFloorY)
			end
			return
		end
		if instance.state.spawned == nil and user:questState(cygnus.quest.closeCall) == cygnus.kStarted then
			instance.state.spawned = true
			spawnHenchmen(instance, fieldId)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId ~= cygnus.mob.henchman or instance.state.spawned ~= true or instance.state.cleared == true then
			return
		end
		if instance:mobCount(fieldId, cygnus.mob.henchman) == 0 then
			instance.state.cleared = true
			instance:setTimer("cleared", clearedSeconds)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "cleared" then
			instance:warpAll(cygnus.field.secretLibrary)
		end
	end,
}
