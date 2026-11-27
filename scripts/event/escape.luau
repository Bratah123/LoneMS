--!strict
-- Jenn's Escape party quest (PQuest.img 1215): the run's stages, the Dark Tower maze, the Aerial Prison and Ani
local escape = require("lib/escape")

local field = escape.field
local reactor = escape.reactor

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] {escape.event}: {text}`)
end

-- Each room's four targets shuffled over miro0..miro3, once per run
local function rollMaze(): { [number]: { number } }
	local doors: { [number]: { number } } = {}
	for room, targets in escape.maze do
		local shuffled = table.clone(targets)
		for index = #shuffled, 2, -1 do
			local other = math.random(1, index)
			shuffled[index], shuffled[other] = shuffled[other], shuffled[index]
		end
		doors[room] = shuffled
	end
	return doors
end

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.ready ~= true then
		state.ready = true
		state.doors = rollMaze()
		state.explorers = {}
		state.gates = 0
		state.aniSpawned = false
		state.aniDown = false
		state.prisonFree = false
	end
	return state
end

local function describeMaze(doors: { [number]: { number } }): string
	local rooms: { string } = {}
	for room = field.darkTower1, field.darkTower6, 10 do
		local targets = doors[room]
		if targets ~= nil then
			table.insert(rooms, `{room % 1000}: {table.concat(targets, " ")}`)
		end
	end
	return table.concat(rooms, ", ")
end

-- A queued door signal is stale once its sender left the room (a pull to Dark Tower 6)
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

local function spawnExplorer(instance: Instance, state: { [string]: any }, fieldId: number)
	local spot = escape.explorerSpot[fieldId]
	if spot == nil or state.explorers[fieldId] == true then
		return
	end
	local copy = instance:field(fieldId)
	if copy == nil then
		return
	end
	state.explorers[fieldId] = true
	copy:spawnNpc(escape.npc.capturedExplorer, spot.x, spot.y)
end

local function spawnAni(instance: Instance, state: { [string]: any })
	if state.aniSpawned == true then
		return
	end
	state.aniSpawned = true
	local spawned = instance:spawnMobs(field.guardRoom, escape.mob.ani, escape.aniSpawn.x, escape.aniSpawn.y)
	if #spawned == 0 then
		logRun(instance, "Prison Guard Ani was refused a spawn, the stage cannot clear")
		return
	end
	logRun(instance, "Prison Guard Ani spawned")
end

local function takeDoor(instance: Instance, state: { [string]: any }, characterId: number, fieldId: any, door: any)
	if type(fieldId) ~= "number" or type(door) ~= "number" or instance.stage > escape.stage.maze then
		return
	end
	local targets = state.doors[fieldId]
	if targets == nil or door ~= math.floor(door) or door < 0 or door >= escape.doorCount then
		return
	end
	if not standsIn(instance, characterId, fieldId) then
		return
	end
	instance:warp(characterId, targets[door + 1])
end

local function openMobBox(instance: Instance, state: { [string]: any }, fieldId: number, x: number, y: number)
	if instance.stage ~= escape.stage.prison or state.prisonFree == true then
		return
	end
	instance:spawnMobs(fieldId, escape.mob.boar, x, y, escape.ambushCount)
	local copy = instance:field(fieldId)
	if copy ~= nil then
		copy:weatherNotice(escape.ambushLine, escape.notice.type, escape.notice.ms)
	end
end

local function openKeyBox(instance: Instance, fieldId: number, x: number, y: number)
	local copy = instance:field(fieldId)
	if copy ~= nil then
		copy:dropItemAt(escape.item.prisonKey, x, y)
	end
end

local function openGate(instance: Instance, state: { [string]: any }, fieldId: number, characterId: number)
	if state.gates >= reactor.gateCount then
		return
	end
	state.gates += 1
	local copy = instance:field(fieldId)
	if copy ~= nil then
		copy:setReactorState(reactor.breakName, state.gates)
	end
	instance:staticScreenMessage(0, `Prison doors opened: {state.gates} / {reactor.gateCount}`)
	logRun(instance, `gate {state.gates} / {reactor.gateCount} opened by {characterId}`)
end

local function freePrison(instance: Instance, state: { [string]: any })
	if state.prisonFree == true then
		return
	end
	state.prisonFree = true
	local copy = instance:field(field.aerialPrison)
	if copy ~= nil then
		copy:setMobRespawn(false)
		copy:weatherNotice(escape.prisonFreeLine, escape.notice.type, escape.notice.ms)
	end
	instance:removeMobs(field.aerialPrison)
end

-- A failed run keeps its fields open for the grace, so Ani can still die in it
local function defeatAni(instance: Instance, state: { [string]: any }, killerId: number)
	if state.aniDown == true or state.failed == true then
		return
	end
	state.aniDown = true
	local copy = instance:field(field.guardRoom)
	if copy ~= nil then
		copy:removeMobs(escape.mob.boar)
	end
	local rewarded = 0
	for _, member in instance:members() do
		if instance:giveItem(member, escape.item.guardKey, 1) then
			rewarded += 1
		end
	end
	instance:gainPartyExpPercent(escape.finalExpPercent, field.guardRoom)
	if copy ~= nil then
		copy:weatherNotice(escape.aniDownLine, escape.notice.type, escape.notice.ms)
	end
	logRun(instance, `Prison Guard Ani defeated by {killerId}, {rewarded} members got a Prison Guard Key`)
	instance:clearStage()
end

return {
	fields = {
		field.hiddenTower,
		field.path,
		921160300,
		921160310,
		921160320,
		921160330,
		921160340,
		field.darkTower6,
		field.secretDoor,
		field.lastTrap,
		field.aerialPrison,
		field.guardRoom,
	},
	returnField = field.exit,
	showClock = true,
	partyQuest = {
		pquest = 1215,
		pqEntry = "escape",
		entryFields = { 910002000, 910002020 },
		leaderOnly = true,
		closeBelowMin = false,
		pullParty = true,
		leaderLeave = "continue",
		mobScaling = "party",
		items = { 4001528 },
		clearRecord = 1215,
		partyPoints = 100,
	},
	stages = {
		{
			field = 921160100,
			expPercent = 1,
			clear = { kind = "script" },
			exit = { portal = "next00", to = 921160200 },
		},
		{
			field = 921160200,
			expPercent = 1,
			clear = { kind = "kill" },
			exit = { portal = "next00", to = 921160300 },
		},
		{
			field = 921160350,
			expPercent = 1,
			clear = { kind = "script" },
			exit = { portal = "next00", to = 921160400 },
		},
		{
			field = 921160400,
			expPercent = 1,
			clear = { kind = "kill" },
			exit = { portal = "next00", to = 921160500 },
		},
		{
			field = 921160500,
			expPercent = 1,
			clear = { kind = "script" },
			exit = { portal = "next00", to = 921160600 },
		},
		{
			field = 921160600,
			expPercent = 1,
			clear = { kind = "reactor", template = 9218000, state = 1, count = 4 },
			exit = { portal = "next00", to = 921160700 },
		},
		{ field = 921160700, clear = { kind = "script" }, stayAfterClear = true },
	},
	onStart = function(instance: Instance)
		local state = stateOf(instance)
		logRun(instance, `maze {describeMaze(state.doors)}`)
	end,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local notice = escape.stageNotice[fieldId]
		if notice ~= nil then
			user:weatherNotice(notice, escape.notice.type, escape.notice.ms)
		end
	end,
	onStageEnter = function(instance: Instance, user: User, stage: number)
		local state = stateOf(instance)
		local fieldId = user.fieldId
		spawnExplorer(instance, state, fieldId)
		if stage == escape.stage.maze then
			instance:clearStage()
		elseif stage == escape.stage.ani then
			spawnAni(instance, state)
		end
	end,
	onStageClear = function(instance: Instance, stage: number)
		local state = stateOf(instance)
		if stage == escape.stage.maze then
			local copy = instance:field(field.darkTower6)
			if copy ~= nil then
				copy:weatherNotice(escape.foundLine, escape.notice.type, escape.notice.ms)
			end
		elseif stage == escape.stage.prison then
			freePrison(instance, state)
		end
	end,
	onSignal = function(instance: Instance, name: string, characterId: number, fieldId: any, door: any)
		if name == "door" and characterId > 0 then
			takeDoor(instance, stateOf(instance), characterId, fieldId, door)
		end
	end,
	onReactorHit = function(instance: Instance, templateId: number, name: string, fieldId: number, characterId: number, reactorState: number, x: number, y: number)
		if fieldId ~= field.aerialPrison then
			return
		end
		local state = stateOf(instance)
		if templateId == reactor.mobBox then
			openMobBox(instance, state, fieldId, x, y)
		elseif templateId == reactor.keyBox then
			openKeyBox(instance, fieldId, x, y)
		elseif templateId == reactor.gate and reactorState == reactor.gateOpen then
			openGate(instance, state, fieldId, characterId)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number)
		if templateId == escape.mob.ani and fieldId == field.guardRoom then
			defeatAni(instance, stateOf(instance), killerId)
		end
	end,
	onFail = function(instance: Instance, reason: string)
		local state = stateOf(instance)
		state.failed = true
		logRun(instance, `failed ({reason}) at stage {instance.stage}, {state.gates} gates open`)
	end,
}
