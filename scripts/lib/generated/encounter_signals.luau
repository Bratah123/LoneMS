--!strict
export type EncounterSignals = { [string]: { [string]: number } }

local signals: EncounterSignals = {
	horntail = {
		nextRoom = 2,
		summon = 3,
		summonHead = 1,
	},
	zakum = {
		summon = 1,
	},
}

return signals
