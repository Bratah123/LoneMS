--!strict
-- Buying Time (25753): Specter waves until the shield returns
local pantheon = require("lib/kaiser_pantheon")

local mob = pantheon.mob
local field = pantheon.field

local function wave(first: number, second: number): { pantheon.Spawn }
	return {
		{ mob = first, x = 1300, count = 2 },
		{ mob = second, x = 1700, count = 2 },
		{ mob = first, x = 2100, count = 2 },
		{ mob = second, x = 2500, count = 2 },
	}
end

return pantheon.battleEvent({
	fields = { field.southBorderBattle },
	returnField = field.temple,
	timeLimit = 10 * 60,
	battles = {
		[field.southBorderBattle] = {
			quest = pantheon.quest.buyingTime,
			y = -20,
			waves = {
				wave(mob.vanishingShieldbearer, mob.vanishingGuerrilla),
				wave(mob.vanishingGuerrilla, mob.vanishingWarrior),
				wave(mob.vanishingWarrior, mob.vanishingShieldbearer),
			},
			objective = "Hold the southern boundary until the Protective Shield comes back up.",
			cleared = "The Protective Shield is back up and the Specters collapsed! Return to Fenelle.",
		},
	},
})
