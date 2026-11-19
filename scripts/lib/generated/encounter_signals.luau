--!strict
export type EncounterSignals = { [string]: { [string]: number } }

local signals: EncounterSignals = {
	hilla = {
		back = 1,
		next = 2,
	},
	horntail = {
		nextRoom = 2,
		summon = 3,
		summonHead = 1,
	},
	pink_bean = {
		back = 2,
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
