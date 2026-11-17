--!strict
-- Ereve Garden (913070100) for one Mihile on Ensorcelled Knights (20411): 100 Ensorcelled Knights
local advancement = require("lib/mihile_advancement")
local mihile = require("lib/mihile")

return {
	fields = { advancement.field.ereveGarden },
	returnField = mihile.field.ereve,
	timeLimit = mihile.examSeconds,
	showClock = true,
	-- The knights killed the Empress: the test is failed, 20411 is offered again at Neinheart
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId ~= advancement.mob.deceptiveCygnus then
			return
		end
		for _, member in instance:members() do
			instance:forfeitQuest(member, advancement.quest.ensorcelledKnights)
		end
		instance:warpAll(mihile.field.ereve)
	end,
}
