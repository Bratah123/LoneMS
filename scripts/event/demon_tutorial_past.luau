--!strict
-- The Demon Slayer's past (927000000-927000081, 924020000-924020010) for one new Demon, with the forced stats
local demon = require("lib/demon")

-- Seconds after the third Lyka falls before the duel starts on its own
local guardsDownSeconds = 5

return {
	fields = demon.pastFields,
	returnField = demon.field.corridor1,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local stats = demon.pastStats(fieldId)
		if stats ~= nil and user.fieldId == fieldId then
			user:setForcedStat(stats)
		end
		if fieldId == demon.field.mainCorridor2 then
			instance:cancelTimer("guardsDown")
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId ~= demon.mob.lyka or instance:mobCount(fieldId, demon.mob.lyka) > 0 then
			return
		end
		instance:setTimer("guardsDown", guardsDownSeconds)
	end,
	onTimer = function(instance: Instance, name: string)
		if name ~= "guardsDown" then
			return
		end
		for _, characterId in instance:members() do
			instance:warp(characterId, demon.field.mainCorridor2)
		end
	end,
}
