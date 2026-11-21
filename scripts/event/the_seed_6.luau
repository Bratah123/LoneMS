--!strict
-- Tower of Oz floors 46-50: stretch 6, from the rest floor 45F to the top
local theSeed = require("lib/the_seed")
local floors = require("lib/the_seed_floors_6")

local fields, stages = theSeed.stretch(floors.stretch, floors.stages)

return {
	fields = fields,
	returnField = theSeed.field.lobby,
	showClock = false,
	partyQuest = theSeed.partyQuest(floors.stretch),
	stages = stages,
	lives = floors.lives,
	onStart = floors.onStart,
	onStageEnter = floors.onStageEnter,
	onStageClear = floors.onStageClear,
	onMobDie = floors.onMobDie,
	onEscort = floors.onEscort,
	onTimer = floors.onTimer,
	onSignal = floors.onSignal,
}
