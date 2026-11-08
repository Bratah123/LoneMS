--!strict
-- The Protective Shield battles of 25749 and the 25750-25752 borders
local pantheon = require("lib/kaiser_pantheon")

local mob = pantheon.mob
local field = pantheon.field

return pantheon.battleEvent({
	fields = { field.eastBorderBattle, field.northBorder, field.eastBorder, field.westBorder },
	returnField = field.pantheon,
	timeLimit = 10 * 60,
	battles = {
		[field.eastBorderBattle] = {
			quest = pantheon.quest.shieldPatrol,
			y = -20,
			waves = {
				{
					{ mob = mob.fadedBattleHound, x = 1100, count = 2 },
					{ mob = mob.fadedBattleHound, x = 1400, count = 2 },
					{ mob = mob.fadedBattleHound, x = 1700, count = 2 },
				},
			},
			objective = "Magnus's trained beasts are at the Protective Shield! Defeat them.",
			cleared = "The beasts are down. Report to Cartalion.",
		},
		[field.northBorder] = {
			quest = pantheon.quest.deterrence,
			y = -20,
			waves = {
				{
					{ mob = mob.fadedGuerrilla30, x = 800, count = 2 },
					{ mob = mob.fadedGuerrilla30, x = 1100, count = 2 },
					{ mob = mob.fadedGuerrilla30, x = 1400, count = 2 },
					{ mob = mob.fadedGuerrilla30, x = 1700, count = 2 },
					{ mob = mob.fadedGuerrilla30, x = 2000, count = 2 },
				},
			},
			objective = "Defeat all the Guerrilla Specters at the northern boundary.",
			cleared = "The northern boundary holds. Report to Cartalion.",
		},
		[field.eastBorder] = {
			quest = pantheon.quest.specterInvasion,
			y = -20,
			waves = {
				{
					{ mob = mob.fadedShieldbearer34, x = 900, count = 2 },
					{ mob = mob.fadedWarrior31, x = 1200, count = 2 },
					{ mob = mob.fadedShieldbearer34, x = 1500, count = 2 },
				},
				{
					{ mob = mob.fadedWarrior31, x = 1800, count = 2 },
					{ mob = mob.fadedShieldbearer34, x = 2100, count = 2 },
					{ mob = mob.fadedWarrior31, x = 2400, count = 2 },
				},
			},
			objective = "Defeat all the Specter Shield Soldiers and Warrior Specters at the eastern boundary.",
			cleared = "The eastern assault is broken. Report to Cartalion.",
		},
		[field.westBorder] = {
			quest = pantheon.quest.summoningRitual,
			y = -20,
			waves = {
				{
					{ mob = mob.fadedMagician, x = 1000 },
					{ mob = mob.fadedMagician, x = 1400 },
					{ mob = mob.fadedMagician, x = 1800 },
					{ mob = mob.fadedMagician, x = 2200 },
				},
			},
			objective = "Stop the summoning ritual: defeat the Magician Specters at the western boundary.",
			cleared = "The ritual is stopped. Report to Cartalion.",
		},
	},
})
