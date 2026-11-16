--!strict
-- 59176-59178 Tournament of Heroes: one round per solo copy, the aftermath once its boss falls
local tournament = require("lib/beast_tamer_tournament")

return {
	fields = tournament.arenaFields,
	returnField = tournament.field.waitingRoom,
	timeLimit = tournament.roundRule.timeLimit,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		tournament.arenaMobDied(instance, templateId, fieldId)
	end,
	onTimer = function(instance: Instance, name: string)
		tournament.arenaTimer(instance, name)
	end,
}
