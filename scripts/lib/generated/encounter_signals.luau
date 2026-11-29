--!strict
export type EncounterSignals = { [string]: { [string]: number } }

local signals: EncounterSignals = {
	arkarium = {
		summon = 1,
		prisonEnter = 2,
		prisonExit = 3,
	},
	crimson_queen = {
		openBox = 2,
		wake = 1,
	},
	hilla = {
		back = 1,
		next = 2,
	},
	horntail = {
		nextRoom = 2,
		summon = 3,
		summonHead = 1,
	},
	lotus = {
		cast = 3,
		laser = 2,
		skip = 1,
	},
	papulatus = {
		summon = 1,
	},
	pierre = {
		openBox = 1,
	},
	pink_bean = {
		back = 2,
		summon = 1,
	},
	ranmaru = {
		summon = 1,
	},
	vellum = {
		summon = 1,
	},
	von_bon = {
		enterRealm = 2,
		summon = 1,
	},
	von_leon = {
		summon = 1,
	},
	zakum = {
		summon = 1,
	},
}

return signals
