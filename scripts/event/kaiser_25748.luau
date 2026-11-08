--!strict
-- Enemy Mastermind (25748): the Executive's Room, Magnus's Letter
local pantheon = require("lib/kaiser_pantheon")

local mob = pantheon.mob
local field = pantheon.field

return pantheon.battleEvent({
	fields = { field.executivesRoom },
	returnField = field.hideoutInterior3,
	timeLimit = 10 * 60,
	battles = {
		[field.executivesRoom] = {
			quest = pantheon.quest.enemyMastermind,
			y = -20,
			waves = {
				{
					{ mob = mob.nefariousPriest26, x = 1100, count = 2 },
					{ mob = mob.nefariousPriest27, x = 1400, count = 2 },
					{ mob = mob.nefariousPriest26, x = 1700, count = 2 },
				},
				{
					{ mob = mob.nefariousPriest28, x = 1200, count = 2 },
					{ mob = mob.nefariousPriest30, x = 1500 },
				},
			},
			objective = "Defeat the enemy commander and search the Executive's Room.",
			cleared = "You found Magnus's Letter! Bring it to Cartalion.",
			leaveSeconds = 30,
		},
	},
})
