--!strict
-- 25744: the priests Near West Sanctum, then the field they fled to
local pantheon = require("lib/kaiser_pantheon")

local mob = pantheon.mob
local field = pantheon.field

return pantheon.battleEvent({
	fields = { field.nearWestSanctum, field.nearWestSanctumEnd },
	returnField = field.pantheon,
	timeLimit = 10 * 60,
	battles = {
		[field.nearWestSanctum] = {
			quest = pantheon.quest.stolenRelic,
			y = 100,
			waves = {
				{
					{ mob = mob.nefariousPriest22, x = 900, count = 2 },
					{ mob = mob.nefariousPriest22, x = 1400, count = 2 },
					{ mob = mob.nefariousPriest25, x = 1800, count = 2 },
				},
				{
					{ mob = mob.nefariousPriest25, x = 1100, count = 2 },
					{ mob = mob.nefariousPriest25, x = 1600, count = 2 },
					{ mob = mob.nefariousPriest22, x = 2000, count = 2 },
				},
			},
			objective = "Follow the evil aura and defeat the Nefarious Priests.",
			cleared = "The Nefarious Priests are down, but where is the relic?",
			clearField = field.nearWestSanctumEnd,
			leaveSeconds = 2 * 60,
		},
	},
})
