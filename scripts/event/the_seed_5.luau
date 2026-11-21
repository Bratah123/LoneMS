--!strict
-- Tower of Oz floors 36-44: stretch 5, from the rest floor 35F to the rest floor 45F
local theSeed = require("lib/the_seed")
local floors = require("lib/the_seed_floors_5")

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
	onReactorHit = floors.onReactorHit,
	onTimer = floors.onTimer,
	onSignal = floors.onSignal,
	exitCheck = floors.exitCheck,
}
