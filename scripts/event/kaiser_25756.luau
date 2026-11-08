--!strict
-- 25756: the Elite Specters at the southern border, then Magnus
local pantheon = require("lib/kaiser_pantheon")

local mob = pantheon.mob
local field = pantheon.field

return pantheon.battleEvent({
	fields = { field.counterattack, field.counterattackEnd },
	returnField = field.pantheon,
	timeLimit = 10 * 60,
	battles = {
		[field.counterattack] = {
			quest = pantheon.quest.counterattack,
			y = -20,
			waves = {
				{
					{ mob = mob.fadedShieldbearer, x = 1400 },
					{ mob = mob.fadedWarrior, x = 1700 },
					{ mob = mob.fadedShieldbearer, x = 2200 },
					{ mob = mob.fadedWarrior, x = 2500 },
				},
				{
					{ mob = mob.fadedReaper, x = 1500 },
					{ mob = mob.fadedReaper, x = 2300 },
				},
			},
			objective = "Defeat all the remaining Elite Specters inside the Protective Shield.",
			cleared = "The Specters are beaten... but something is coming.",
			clearField = field.counterattackEnd,
			leaveSeconds = 3 * 60,
		},
	},
})
