--!strict
-- South Sanctum Duty (25741): the priests Near South Sanctum
local pantheon = require("lib/kaiser_pantheon")

local mob = pantheon.mob
local field = pantheon.field

return pantheon.battleEvent({
	fields = { field.nearSouthSanctum },
	returnField = field.southSanctum,
	timeLimit = 10 * 60,
	battles = {
		[field.nearSouthSanctum] = {
			quest = pantheon.quest.southSanctumDuty,
			y = -20,
			waves = {
				{
					{ mob = mob.nefariousPriest21, x = -2450, count = 2 },
					{ mob = mob.nefariousPriest21, x = -2150, count = 2 },
					{ mob = mob.nefariousPriest22, x = -1850, count = 2 },
				},
				{
					{ mob = mob.nefariousPriest22, x = -2300, count = 2 },
					{ mob = mob.nefariousPriest22, x = -2000, count = 2 },
				},
			},
			objective = "Defeat the Nefarious Priests at the back of South Sanctum.",
			cleared = "The Nefarious Priests are gone. Leave through the portal and tell Christina.",
			leaveSeconds = 2 * 60,
		},
	},
})
