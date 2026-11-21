--!strict
-- Tower of Oz floors 26-34: stretch 4, from the rest floor 25F to the rest floor 35F
local theSeed = require("lib/the_seed")
local floors = require("lib/the_seed_floors_4")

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
	onStageClear = floors.onStageClear,
	onMobDie = floors.onMobDie,
	onReactorHit = floors.onReactorHit,
	onItemDrop = floors.onItemDrop,
	onPickUp = floors.onPickUp,
	onTimer = floors.onTimer,
	onSignal = floors.onSignal,
}
