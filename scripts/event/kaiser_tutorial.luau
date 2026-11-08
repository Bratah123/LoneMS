--!strict
-- The Kaiser tutorial (940001000-940002040) for one new Kaiser
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

return {
	fields = story.fields,
	returnField = kaiser.field.greatTempleInterior,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if story.hasForcedStats(fieldId) and user.fieldId == fieldId then
			user:setForcedStat(story.forcedStats)
		end
		story.onBattleEnter(instance, fieldId)
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		story.onBattleMobDie(instance, fieldId)
	end,
	onTimer = function(instance: Instance, name: string)
		story.onBattleTimer(instance, name)
	end,
}
