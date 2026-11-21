--!strict
-- Tower of Oz floors 6-14: stretch 2, from the rest floor 5F to the rest floor 15F
local theSeed = require("lib/the_seed")
local floors = require("lib/the_seed_floors_2")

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
	onEnter = floors.onEnter,
	onLeave = floors.onLeave,
	onStageClear = floors.onStageClear,
	onMobDie = floors.onMobDie,
	onTimer = floors.onTimer,
	onSignal = floors.onSignal,
	exitCheck = floors.exitCheck,
}
