--!strict
-- Tower of Oz floors 16-24: stretch 3, from the rest floor 15F to the rest floor 25F
local theSeed = require("lib/the_seed")
local floors = require("lib/the_seed_floors_3")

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
	onReactorDestroy = floors.onReactorDestroy,
	onPickUp = floors.onPickUp,
	onEscort = floors.onEscort,
	onTimer = floors.onTimer,
	onSignal = floors.onSignal,
	exitCheck = floors.exitCheck,
}
