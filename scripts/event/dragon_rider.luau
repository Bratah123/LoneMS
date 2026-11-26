--!strict
-- Dragon Rider party quest (PQuest.img 1210): five Crimson Sky stages, the Dragon Rider and the job box
local dragonRider = require("lib/dragon_rider")

local field = dragonRider.field
local stage = dragonRider.stage
local rules = dragonRider.rules

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] {dragonRider.event}: {text}`)
end

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.ready ~= true then
		state.ready = true
		state.dragonoirSpawned = false
		state.finishPolling = false
		state.riderSummoned = false
		state.riderDown = false
		state.rewarded = {}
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

local function fieldMessage(instance: Instance, fieldId: number, text: string)
	local copy = instance:field(fieldId)
	if copy == nil then
		return
	end
	for _, member in copy:users() do
		instance:message(member.id, text)
	end
end

local function spawnDragonoir(instance: Instance, state: { [string]: any })
	if state.dragonoirSpawned == true then
		return
	end
	state.dragonoirSpawned = true
	local spawned = instance:spawnMobs(field.edge, dragonRider.mob.dragonoir, rules.dragonoirX, rules.dragonoirY)
	if #spawned == 0 then
		logRun(instance, "Dragonoir was refused a spawn")
		instance:fail("dragonoir")
		return
	end
	logRun(instance, "Dragonoir spawned")
end

-- Stage 4 clears from the server's own positions once every living member stands in the finish area
local function checkFinish(instance: Instance, state: { [string]: any })
	if instance.stage ~= stage.trap or state.failed == true then
		state.finishPolling = false
		return
	end
	local copy = instance:field(field.trap)
	if copy == nil then
		state.finishPolling = false
		return
	end
	local inside: { [number]: boolean } = {}
	for _, id in copy:areaUsers()[dragonRider.finishArea] or {} do
		inside[id] = true
	end
	local living = 0
	local arrived = 0
	for _, member in copy:users() do
		if member.alive then
			living += 1
			if inside[member.id] == true then
				arrived += 1
			end
		end
	end
	if living > 0 and arrived == living then
		state.finishPolling = false
		logRun(instance, `{arrived} members reached the end of the Nest Entrance`)
		instance:clearStage()
		return
	end
	instance:setTimer("finish", rules.finishPollSeconds)
end

local function summonRider(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= stage.nest or state.failed == true or state.riderSummoned == true or state.riderDown == true then
		return
	end
	if not standsIn(instance, characterId, field.nest) then
		return
	end
	state.riderSummoned = true
	local spawned = instance:spawnMobs(field.nest, dragonRider.mob.rider, rules.riderX, rules.riderY)
	if #spawned == 0 then
		logRun(instance, "the Dragon Rider was refused a spawn")
		instance:fail("rider")
		return
	end
	fieldMessage(instance, field.nest, dragonRider.riderLine)
	logRun(instance, `the Dragon Rider summoned by {characterId}`)
end

-- The clear's side effects run here so a !pq clear takes the same path as the kill
local function endRider(instance: Instance, state: { [string]: any })
	state.riderDown = true
	instance:removeMobs(field.nest)
	local copy = instance:field(field.nest)
	if copy ~= nil then
		if copy:spawnNpc(dragonRider.npc.nestDoorway, rules.nestDoorwayX, rules.nestDoorwayY) == 0 then
			logRun(instance, "the Nest Doorway was refused a spawn")
		end
		if copy:spawnNpc(dragonRider.npc.repentant, rules.repentantX, rules.repentantY) == 0 then
			logRun(instance, "the repentant Dragon Rider was refused a spawn")
		end
	end
	fieldMessage(instance, field.nest, dragonRider.riderDownLine)
end

return {
	fields = {
		field.sky1,
		field.sky2,
		field.edge,
		field.trap,
		field.nest,
		field.skyRevive,
		field.caveRevive,
	},
	-- Map.wz returnMap of each stage, the revive rooms whose out00 leads back in
	deathReturns = {
		[field.sky1] = field.skyRevive,
		[field.sky2] = field.skyRevive,
		[field.edge] = field.skyRevive,
		[field.trap] = field.caveRevive,
		[field.nest] = field.caveRevive,
	},
	-- Started from the Guest House the run ends there instead
	returnField = field.dock,
	showClock = true,
	partyQuest = {
		pquest = dragonRider.pquest,
		pqEntry = dragonRider.event,
		entryFields = { field.guestHouse, field.dock },
		leaderOnly = true,
		closeBelowMin = false,
		pullParty = true,
		returnToEntryField = true,
		leaderLeave = "continue",
		mobScaling = "party",
		clearRecord = dragonRider.pquest,
		partyPoints = rules.partyPoints,
	},
	stages = {
		{
			field = field.sky1,
			expPercent = rules.stageExpPercent,
			clear = { kind = "kill" },
			exit = { portal = "next00", to = field.sky2 },
		},
		{
			field = field.sky2,
			expPercent = rules.stageExpPercent,
			clear = { kind = "kill" },
			exit = { portal = "next00", to = field.edge },
		},
		{
			field = field.edge,
			expPercent = rules.stageExpPercent,
			clear = { kind = "script" },
			exit = { portal = "next00", to = field.trap },
		},
		{
			field = field.trap,
			expPercent = rules.stageExpPercent,
			clear = { kind = "script" },
			exit = { portal = "boss00", to = field.nest },
		},
		{
			field = field.nest,
			expPercent = rules.stageExpPercent,
			clear = { kind = "script" },
			stayAfterClear = true,
		},
	},
	onStart = function(instance: Instance)
		stateOf(instance)
	end,
	onStageEnter = function(instance: Instance, _user: User, stageIndex: number)
		local state = stateOf(instance)
		if stageIndex == stage.edge then
			spawnDragonoir(instance, state)
		elseif stageIndex == stage.trap and state.finishPolling ~= true then
			state.finishPolling = true
			instance:setTimer("finish", rules.finishPollSeconds)
		end
	end,
	onStageClear = function(instance: Instance, stageIndex: number)
		local state = stateOf(instance)
		if stageIndex == stage.trap then
			state.finishPolling = false
			fieldMessage(instance, field.trap, dragonRider.trapClearLine)
		elseif stageIndex == stage.nest then
			endRider(instance, state)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		local state = stateOf(instance)
		if name == "finish" then
			checkFinish(instance, state)
		end
	end,
	onSignal = function(instance: Instance, name: string, characterId: number)
		if characterId <= 0 then
			return
		end
		local state = stateOf(instance)
		if name == "summon" then
			summonRider(instance, state, characterId)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number)
		local state = stateOf(instance)
		if state.failed == true then
			return
		end
		if fieldId == field.edge and templateId == dragonRider.mob.dragonoir and instance.stage == stage.edge then
			logRun(instance, `Dragonoir defeated by {killerId}`)
			instance:clearStage()
		elseif fieldId == field.nest and templateId == dragonRider.mob.rider and state.riderDown ~= true then
			logRun(instance, `the Dragon Rider defeated by {killerId}`)
			instance:clearStage()
		end
	end,
	onFail = function(instance: Instance, reason: string)
		local state = stateOf(instance)
		state.failed = true
		logRun(instance, `failed ({reason}) at stage {instance.stage}`)
	end,
}
