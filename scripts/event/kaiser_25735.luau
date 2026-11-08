--!strict
-- Evil Auras! (25735): the priests at the Vacant Lot, then two scenes
local pantheon = require("lib/kaiser_pantheon")

local mob = pantheon.mob
local field = pantheon.field

return pantheon.battleEvent({
	fields = { field.vacantLot, field.vacantLotEnd, field.nearPantheon },
	returnField = field.pantheon,
	timeLimit = 10 * 60,
	battles = {
		[field.vacantLot] = {
			quest = pantheon.quest.evilAuras,
			y = -20,
			waves = {
				{
					{ mob = mob.nefariousPriest20, x = -400, count = 2 },
					{ mob = mob.nefariousPriest20, x = 100, count = 2 },
					{ mob = mob.nefariousPriest21, x = 600, count = 2 },
				},
				{
					{ mob = mob.nefariousPriest21, x = -150, count = 2 },
					{ mob = mob.nefariousPriest21, x = 350, count = 2 },
					{ mob = mob.nefariousPriest20, x = 850, count = 2 },
				},
			},
			objective = "Defeat the Nefarious Priests spreading the evil aura.",
			cleared = "The Nefarious Priests are fleeing!",
			clearField = field.vacantLotEnd,
			leaveSeconds = 3 * 60,
		},
	},
})
