--!strict
-- Tower of Oz floors 1-4: the first stretch, from the lobby to the rest floor 5F
local theSeed = require("lib/the_seed")
local floors = require("lib/the_seed_floors_1")

local fields, stages = theSeed.stretch(floors.stretch, floors.stages)

return {
	fields = fields,
	returnField = theSeed.field.lobby,
	showClock = false,
	partyQuest = theSeed.partyQuest(floors.stretch),
	stages = stages,
	onStart = floors.onStart,
	onStageEnter = floors.onStageEnter,
	onEnter = floors.onEnter,
	onStageClear = floors.onStageClear,
	onMobDie = floors.onMobDie,
	onPickUp = floors.onPickUp,
	onTimer = floors.onTimer,
	onSignal = floors.onSignal,
	exitCheck = floors.exitCheck,
}
