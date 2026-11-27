--!strict
-- Kritias Invasion: a party's private copy of the invaded region for 30 minutes. The C++ rules count the contribution, spawn the commanders and settle the stones
local kritiasInvasion = require("lib/kritias_invasion")

local rules = kritiasInvasion.rules

return {
	fields = kritiasInvasion.fields,
	returnField = kritiasInvasion.field.barracks,
	strictPortals = true,
	exitPortalsReturn = true,
	lives = {
		fields = kritiasInvasion.fields,
		pool = "perMember",
		count = rules.lives,
		display = "deathCountInfo",
	},
	partyQuest = {
		pqEntry = kritiasInvasion.event,
		entryFields = { kritiasInvasion.field.barracks },
		levelMin = rules.levelMin,
		memberMin = rules.memberMin,
		memberMax = rules.memberMax,
		timeLimit = rules.timeLimit,
		showClock = false,
		requiredQuest = rules.storyQuest,
		leaderOnly = true,
		wholeParty = true,
		rejoin = false,
		closeBelowMin = false,
		mobScaling = "party",
		consumeItemCoolTime = rules.potionSeconds,
	},
	stages = {
		{ field = kritiasInvasion.field.academy, clear = { kind = "script" } },
	},
	onStageClear = function(instance: Instance, stage: number)
		log(`[Instance {instance.id}] {kritiasInvasion.event}: the invasion is repelled`)
	end,
	onFail = function(instance: Instance, reason: string)
		log(`[Instance {instance.id}] {kritiasInvasion.event}: ended ({reason})`)
	end,
}
