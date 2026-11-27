--!strict
-- Dolphin's Kenta in Danger party quest (PQuest.img 1214): the run's stages, the Air Bubbles, Kenta's defence and the Pianus
local kenta = require("lib/kenta")

local field = kenta.field

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] {kenta.event}: {text}`)
end

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.ready ~= true then
		state.ready = true
		state.leaveNpcs = {}
		state.bubbles = 0
		state.defence = "idle"
		state.kentaNpc = 0
		state.wave = 0
		state.pianusSpawned = false
		state.pianusDown = 0
		state.failed = false
	end
	return state
end

-- A queued signal is stale once its sender left the field it names
local function standsIn(instance: Instance, characterId: number, fieldId: number): boolean
	local copy = instance:field(fieldId)
	if copy == nil then
		return false
	end
	for _, member in copy:users() do
		if member.id == characterId then
			return true
		end
	end
	return false
end

local function spawnLeaveKenta(instance: Instance, state: { [string]: any }, fieldId: number)
	local spot = kenta.leaveSpot[fieldId]
	if spot == nil or state.leaveNpcs[fieldId] == true then
		return
	end
	local copy = instance:field(fieldId)
	if copy == nil then
		return
	end
	state.leaveNpcs[fieldId] = true
	copy:spawnNpc(kenta.npc.leave, spot.x, spot.y)
end

local function placeCaveKenta(instance: Instance, state: { [string]: any })
	local copy = instance:field(field.cave1)
	if copy == nil or state.kentaNpc ~= 0 then
		return
	end
	state.kentaNpc = copy:spawnNpc(kenta.npc.kenta, kenta.kentaSpot.x, kenta.kentaSpot.y)
end

-- The cave's Map.wz mobs stay where they are and never refill; the waves come from the defence
local function prepareDefence(instance: Instance, state: { [string]: any })
	local copy = instance:field(field.cave1)
	if copy == nil then
		return
	end
	copy:setMobRespawn(false)
	if state.defence == "idle" then
		placeCaveKenta(instance, state)
	end
end

local function spawnWave(instance: Instance, state: { [string]: any })
	if state.defence ~= "running" then
		return
	end
	state.wave += 1
	if instance:mobCount(field.cave1) < kenta.waveMobCap then
		local template = kenta.waveMobs[(state.wave - 1) % #kenta.waveMobs + 1]
		local boom = state.wave % kenta.boomEvery == 0
		for _, spot in kenta.waveSpots do
			instance:spawnMobs(field.cave1, template, spot.x, spot.y, kenta.wavePerSide)
			if boom then
				instance:spawnMobs(field.cave1, kenta.mob.bloodyBoom, spot.x, spot.y, 1)
			end
		end
	end
	instance:setTimer("wave", kenta.waveSeconds)
end

local function startDefence(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= kenta.stage.defence or state.defence ~= "idle" or state.failed == true then
		return
	end
	if not standsIn(instance, characterId, field.cave1) then
		return
	end
	local copy = instance:field(field.cave1)
	if copy == nil then
		return
	end
	if state.kentaNpc ~= 0 then
		copy:removeNpc(state.kentaNpc)
		state.kentaNpc = 0
	end
	local spawned = instance:spawnMobs(field.cave1, kenta.mob.kenta, kenta.kentaSpot.x, kenta.kentaSpot.y)
	if #spawned == 0 then
		logRun(instance, "Kenta was refused a spawn, the defence stays idle")
		placeCaveKenta(instance, state)
		return
	end
	state.defence = "running"
	instance:setTimer("defence", kenta.defenceSeconds)
	copy:weatherNotice(kenta.defendLine, kenta.notice.type, kenta.notice.ms)
	logRun(instance, `defence started by {characterId}`)
	spawnWave(instance, state)
end

local function loseKenta(instance: Instance, state: { [string]: any })
	if state.defence ~= "running" or state.failed == true then
		return
	end
	state.defence = "lost"
	instance:cancelTimer("wave")
	instance:cancelTimer("defence")
	local copy = instance:field(field.cave1)
	if copy ~= nil then
		copy:weatherNotice(kenta.drownedLine, kenta.notice.type, kenta.notice.ms)
	end
	logRun(instance, `Kenta drowned after {state.wave} waves`)
	instance:fail("kenta")
end

local function winDefence(instance: Instance, state: { [string]: any })
	if state.defence ~= "running" or state.failed == true then
		return
	end
	state.defence = "won"
	instance:cancelTimer("wave")
	logRun(instance, `Kenta survived {state.wave} waves`)
	instance:clearStage()
end

-- The cleared cave: every mob goes (Kenta's mob body too, a removal is no death) and the NPC Kenta comes back.
-- A !pq clear lands here with the defence idle or running, so this ends it too
local function endDefence(instance: Instance, state: { [string]: any })
	state.defence = "won"
	instance:cancelTimer("wave")
	instance:cancelTimer("defence")
	instance:removeMobs(field.cave1)
	placeCaveKenta(instance, state)
	local copy = instance:field(field.cave1)
	if copy ~= nil then
		copy:weatherNotice(kenta.safeLine, kenta.notice.type, kenta.notice.ms)
	end
end

local function goDeeper(instance: Instance, state: { [string]: any }, characterId: number)
	if state.defence ~= "won" or instance.stage ~= kenta.stage.defence then
		return
	end
	if standsIn(instance, characterId, field.cave1) then
		instance:warp(characterId, field.cave2)
	end
end

local function handInBubble(instance: Instance, state: { [string]: any }, user: User)
	if instance.stage ~= kenta.stage.bubbles or state.bubbles >= kenta.bubblesNeeded or state.failed == true then
		return
	end
	if instance:takeItem(user.id, kenta.item.airBubble, 1) < 1 then
		return
	end
	state.bubbles += 1
	instance:staticScreenMessage(0, `Air Bubbles for Kenta: {state.bubbles} / {kenta.bubblesNeeded}`)
	if state.bubbles >= kenta.bubblesNeeded then
		logRun(instance, `{kenta.bubblesNeeded} Air Bubbles collected`)
		instance:clearStage()
	end
end

local function spawnPianus(instance: Instance, state: { [string]: any })
	if state.pianusSpawned == true then
		return
	end
	state.pianusSpawned = true
	local spawned = 0
	for _, spot in kenta.pianusSpots do
		spawned += #instance:spawnMobs(field.cave2, spot.mob, spot.x, spot.y)
	end
	state.pianusNeeded = spawned
	if spawned < #kenta.pianusSpots then
		logRun(instance, `only {spawned} of {#kenta.pianusSpots} Pianus spawned`)
	end
	local copy = instance:field(field.cave2)
	if copy ~= nil then
		copy:spawnNpc(kenta.npc.kenta, kenta.caveKentaSpot.x, kenta.caveKentaSpot.y)
	end
	if spawned == 0 then
		instance:fail("pianus")
	end
end

-- A failed run keeps its fields open for the grace, so a Pianus can still die in it
local function defeatPianus(instance: Instance, state: { [string]: any }, templateId: number, killerId: number)
	local needed = state.pianusNeeded or #kenta.pianusSpots
	if state.failed == true or state.pianusDown >= needed then
		return
	end
	state.pianusDown += 1
	local copy = instance:field(field.cave2)
	if templateId == kenta.mob.pianusRight and copy ~= nil then
		copy:removeMobs(kenta.mob.summonedBoom)
	end
	logRun(instance, `Pianus {templateId} defeated by {killerId} ({state.pianusDown} / {needed})`)
	if state.pianusDown < needed then
		if copy ~= nil then
			copy:weatherNotice(kenta.onePianusLine, kenta.notice.type, kenta.notice.ms)
		end
		return
	end
	instance:gainPartyExpPercent(kenta.finalExpPercent, field.cave2)
	if copy ~= nil then
		copy:weatherNotice(kenta.pianusDownLine, kenta.notice.type, kenta.notice.ms)
	end
	instance:clearStage()
end

return {
	fields = { field.sea1, field.sea2, field.cave1, field.cave2 },
	returnField = field.exit,
	showClock = true,
	partyQuest = {
		pquest = 1214,
		pqEntry = "kenta",
		entryFields = { 910002000, 910002020, 923040000 },
		leaderOnly = true,
		closeBelowMin = false,
		pullParty = true,
		leaderLeave = "continue",
		mobScaling = "party",
		sharedPickups = { 4001535 },
		clearRecord = 1214,
		partyPoints = 100,
	},
	stages = {
		{
			field = 923040100,
			expPercent = 1,
			clear = { kind = "kill" },
			exit = { portal = "next00", to = 923040200 },
		},
		{
			field = 923040200,
			expPercent = 1,
			clear = { kind = "script" },
			exit = { portal = "next00", to = 923040300 },
		},
		{ field = 923040300, expPercent = 1, clear = { kind = "script" } },
		{ field = 923040400, clear = { kind = "script" }, stayAfterClear = true },
	},
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local notice = kenta.stageNotice[fieldId]
		if fieldId == field.cave1 and stateOf(instance).defence == "idle" then
			notice = kenta.readyLine
		end
		if notice ~= nil then
			user:weatherNotice(notice, kenta.notice.type, kenta.notice.ms)
		end
	end,
	onStageEnter = function(instance: Instance, user: User, stage: number)
		local state = stateOf(instance)
		spawnLeaveKenta(instance, state, user.fieldId)
		if stage == kenta.stage.defence then
			prepareDefence(instance, state)
		elseif stage == kenta.stage.pianus then
			spawnPianus(instance, state)
		end
	end,
	onStageClear = function(instance: Instance, stage: number)
		if stage == kenta.stage.defence then
			endDefence(instance, stateOf(instance))
		end
	end,
	onPickUp = function(instance: Instance, user: User, itemId: number, fromMob: number)
		if itemId == kenta.item.airBubble and fromMob == 1 and user.fieldId == field.sea2 then
			handInBubble(instance, stateOf(instance), user)
		end
	end,
	onSignal = function(instance: Instance, name: string, characterId: number)
		if characterId <= 0 then
			return
		end
		local state = stateOf(instance)
		if name == "defend" then
			startDefence(instance, state, characterId)
		elseif name == "deeper" then
			goDeeper(instance, state, characterId)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		local state = stateOf(instance)
		if name == "wave" then
			spawnWave(instance, state)
		elseif name == "defence" then
			winDefence(instance, state)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number)
		local state = stateOf(instance)
		if templateId == kenta.mob.kenta and fieldId == field.cave1 then
			loseKenta(instance, state)
		elseif (templateId == kenta.mob.pianusLeft or templateId == kenta.mob.pianusRight) and fieldId == field.cave2 then
			defeatPianus(instance, state, templateId, killerId)
		end
	end,
	onFail = function(instance: Instance, reason: string)
		local state = stateOf(instance)
		state.failed = true
		instance:cancelTimer("wave")
		instance:cancelTimer("defence")
		logRun(instance, `failed ({reason}) at stage {instance.stage}, {state.bubbles} bubbles, defence {state.defence}`)
	end,
}
