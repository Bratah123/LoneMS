--!strict
-- The Ice Knight's Curse (PQuest.img 1218): two escort stages, the boss room (Iceman, Ice Knight) and the revive room
local iceKnightPq = require("lib/ice_knight_pq")

local field = iceKnightPq.field
local mob = iceKnightPq.mob
local line = iceKnightPq.line
local notice = iceKnightPq.notice

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] {iceKnightPq.event}: {text}`)
end

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.ready ~= true then
		state.ready = true
		state.escortMobId = 0
		state.escortFieldId = 0
		state.escortArrived = false
		state.escortRested = false
		state.aloneSeconds = nil
		state.phase = "walk"
		state.cleared = false
		state.junSpawned = false
		state.fragmentsGiven = false
		state.failed = false
	end
	return state
end

local function fieldNotice(instance: Instance, fieldId: number, text: string)
	local copy = instance:field(fieldId)
	if copy ~= nil then
		copy:weatherNotice(text, notice.type, notice.ms)
	end
end

local function cancelRunTimers(instance: Instance)
	instance:cancelTimer("escortCheck")
	instance:cancelTimer("escortMinTime")
	instance:cancelTimer("bossSwap")
end

local function isEscortStage(stage: number): boolean
	return stage == 1 or stage == 2
end

local function startEscortStage(instance: Instance, state: { [string]: any }, stage: number)
	cancelRunTimers(instance)
	local fieldId = iceKnightPq.stageField[stage]
	local spot = iceKnightPq.escortSpawn[fieldId]
	local copy = instance:field(fieldId)
	if copy == nil or spot == nil then
		return
	end
	local spawned = instance:spawnMobs(fieldId, mob.escortIceman, spot.x, spot.y, 1)
	if #spawned == 0 then
		logRun(instance, `Iceman failed to spawn in field {fieldId}`)
		instance:fail("escortSpawnFailed")
		return
	end
	local mobId = spawned[1]
	state.escortMobId = mobId
	state.escortFieldId = fieldId
	state.escortArrived = false
	state.aloneSeconds = nil
	local route = if isEscortStage(stage) then { random = true } else nil
	local nodes = copy:startEscort(mobId, route)
	if nodes == 0 then
		logRun(instance, `Iceman failed to start escort in field {fieldId}`)
		instance:fail("escortRouteFailed")
		return
	end
	logRun(instance, `Iceman spawned in field {fieldId} on a route of {nodes} nodes`)
	local minTime = copy:escortMinTime()
	if minTime > 0 then
		state.escortRested = false
		instance:setTimer("escortMinTime", minTime)
	else
		state.escortRested = true
	end
	if isEscortStage(stage) then
		instance:setTimer("escortCheck", iceKnightPq.proximity.checkSeconds)
	end
end

local function checkEscortProximity(instance: Instance, state: { [string]: any })
	if state.escortArrived == true or state.escortMobId <= 0 or not isEscortStage(instance.stage) then
		return
	end
	local copy = instance:field(state.escortFieldId)
	if copy == nil then
		return
	end
	local st = copy:escortState(state.escortMobId)
	if st == nil then
		logRun(instance, `Iceman {state.escortMobId} lost in field {state.escortFieldId}, proximity check stopped`)
		return
	end
	if st.arrived then
		return
	end
	local radius = iceKnightPq.proximity.radius
	local near = false
	for _, member in copy:users() do
		if member.alive and math.abs(member.x - st.x) <= radius and math.abs(member.y - st.y) <= radius then
			near = true
			break
		end
	end
	if near then
		state.aloneSeconds = nil
	elseif state.aloneSeconds == nil then
		state.aloneSeconds = 0
		copy:weatherNotice(line.abandonWarn, notice.type, notice.ms)
	else
		state.aloneSeconds += iceKnightPq.proximity.checkSeconds
		if state.aloneSeconds >= iceKnightPq.proximity.abandonSeconds then
			copy:weatherNotice(line.abandoned, notice.type, notice.ms)
			logRun(instance, `Iceman abandoned in field {state.escortFieldId}`)
			instance:fail("icemanAbandoned")
			return
		end
	end
	instance:setTimer("escortCheck", iceKnightPq.proximity.checkSeconds)
end

-- Both the arrival and EscortMinTime must have happened, in either order
local function advanceAfterWalk(instance: Instance, state: { [string]: any })
	if state.escortArrived ~= true or state.escortRested ~= true or state.cleared == true then
		return
	end
	if isEscortStage(instance.stage) then
		instance:clearStage()
	elseif instance.stage == 3 and state.phase == "walk" then
		instance:setTimer("bossSwap", iceKnightPq.bossSwapSeconds)
	end
end

local function swapToCursedIceman(instance: Instance, state: { [string]: any })
	if instance.stage ~= 3 or state.cleared == true or state.phase ~= "walk" then
		return
	end
	local copy = instance:field(field.bossRoom)
	if copy == nil then
		return
	end
	local spot = iceKnightPq.bossRoomEnd
	local st = if state.escortMobId > 0 then copy:escortState(state.escortMobId) else nil
	local x = if st ~= nil then st.x else spot.x
	local y = if st ~= nil then st.y else spot.y
	copy:removeMobs(mob.escortIceman)
	state.escortMobId = 0
	local spawned = instance:spawnMobs(field.bossRoom, mob.cursedIceman, x, y, 1)
	if #spawned == 0 then
		logRun(instance, "cursed Iceman failed to spawn in the boss room")
		instance:fail("bossSpawnFailed")
		return
	end
	state.phase = "iceman"
	copy:weatherNotice(line.icemanPhase, notice.type, notice.ms)
	logRun(instance, `cursed Iceman spawned at ({x}, {y})`)
end

local function removeBossRoomMobs(instance: Instance)
	local copy = instance:field(field.bossRoom)
	if copy == nil then
		return
	end
	copy:removeMobs(mob.escortIceman)
	copy:removeMobs(mob.cursedIceman)
	copy:removeMobs(mob.iceKnight)
end

local function spawnJun(instance: Instance, state: { [string]: any })
	if state.junSpawned == true then
		return
	end
	state.junSpawned = true
	local copy = instance:field(field.bossRoom)
	if copy == nil then
		logRun(instance, "boss room copy missing, Jun not spawned")
		return
	end
	local spot = iceKnightPq.junSpot
	if copy:spawnNpc(iceKnightPq.npc.jun, spot.x, spot.y) == 0 then
		logRun(instance, "Jun was refused a spawn in the boss room")
		return
	end
	logRun(instance, "Jun spawned in the boss room")
end

local function giveFragments(instance: Instance, state: { [string]: any })
	if state.fragmentsGiven == true then
		return
	end
	state.fragmentsGiven = true
	local rewarded = 0
	for _, member in instance:members() do
		if instance:giveItem(member, iceKnightPq.item.fragment, iceKnightPq.clearFragments) then
			rewarded += 1
		end
	end
	logRun(instance, `{rewarded} members received {iceKnightPq.clearFragments} Cold Ice Fragments`)
end

return {
	fields = {
		field.stage1,
		field.stage2,
		field.bossRoom,
		field.revive,
	},
	deathReturns = {
		[field.stage1] = field.revive,
		[field.stage2] = field.revive,
		[field.bossRoom] = field.revive,
	},
	returnField = field.exitRoom,
	showClock = true,
	partyQuest = {
		pquest = iceKnightPq.pquest,
		pqEntry = "ice_knight_pq",
		entryFields = { field.guestHouse },
		leaderOnly = true,
		closeBelowMin = true,
		pullParty = true,
		leaderLeave = "fail",
		mobScaling = "party",
		clearRecord = iceKnightPq.pquest,
		partyPoints = iceKnightPq.partyPoints,
	},
	stages = {
		{
			field = field.stage1,
			expPercent = iceKnightPq.stageExp[1],
			clear = { kind = "script" },
			exit = { portal = "out00", to = field.stage2 },
		},
		{
			field = field.stage2,
			expPercent = iceKnightPq.stageExp[2],
			clear = { kind = "script" },
			exit = { portal = "out00", to = field.bossRoom },
		},
		{
			field = field.bossRoom,
			expPercent = iceKnightPq.stageExp[3],
			clear = { kind = "script" },
			stayAfterClear = true,
		},
	},
	onStart = function(instance: Instance)
		stateOf(instance)
	end,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = stateOf(instance)
		if user.fieldId ~= fieldId then
			return
		end
		local text: string? = nil
		if fieldId == field.stage1 then
			text = line.stage1
		elseif fieldId == field.stage2 then
			text = line.stage2
		elseif fieldId == field.bossRoom then
			text = iceKnightPq.bossRoomLine[state.phase]
		elseif fieldId == field.revive then
			text = line.revive
		end
		if text ~= nil then
			user:weatherNotice(text, notice.type, notice.ms)
		end
	end,
	onStageEnter = function(instance: Instance, _user: User, stage: number)
		local state = stateOf(instance)
		if state.failed == true then
			return
		end
		logRun(instance, `stage {stage} starts`)
		startEscortStage(instance, state, stage)
	end,
	onEscort = function(instance: Instance, mobId: number, _index: number, arrived: number)
		local state = stateOf(instance)
		if state.failed == true or state.cleared == true or mobId ~= state.escortMobId then
			return
		end
		if arrived == 1 and state.escortArrived ~= true then
			state.escortArrived = true
			instance:cancelTimer("escortCheck")
			logRun(instance, `Iceman arrived in stage {instance.stage}`)
			if state.escortRested ~= true then
				logRun(instance, `Iceman reached the end of stage {instance.stage} before EscortMinTime`)
			end
			advanceAfterWalk(instance, state)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		local state = stateOf(instance)
		if state.failed == true then
			return
		end
		if name == "escortCheck" then
			checkEscortProximity(instance, state)
		elseif name == "escortMinTime" then
			state.escortRested = true
			advanceAfterWalk(instance, state)
		elseif name == "bossSwap" then
			swapToCursedIceman(instance, state)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number)
		local state = stateOf(instance)
		if state.failed == true or state.cleared == true then
			return
		end
		if templateId == mob.escortIceman then
			if not isEscortStage(instance.stage) or fieldId ~= state.escortFieldId or state.escortArrived == true then
				return
			end
			cancelRunTimers(instance)
			fieldNotice(instance, fieldId, line.icemanDied)
			logRun(instance, `Iceman died in field {fieldId}`)
			instance:fail("icemanDied")
		elseif templateId == mob.cursedIceman and fieldId == field.bossRoom and state.phase == "iceman" then
			state.phase = "knight"
			fieldNotice(instance, field.bossRoom, line.knightPhase)
			logRun(instance, `cursed Iceman defeated by {killerId}, the Ice Knight revives`)
		elseif templateId == mob.iceKnight and fieldId == field.bossRoom and state.phase ~= "done" then
			state.phase = "done"
			logRun(instance, `Ice Knight defeated by {killerId}`)
			instance:clearStage()
		end
	end,
	onStageClear = function(instance: Instance, stage: number)
		local state = stateOf(instance)
		if isEscortStage(stage) then
			state.escortArrived = true
			cancelRunTimers(instance)
			local copy = instance:field(iceKnightPq.stageField[stage])
			if copy ~= nil then
				copy:removeMobs(mob.escortIceman)
			end
			state.escortMobId = 0
			logRun(instance, `stage {stage} cleared`)
		elseif stage == 3 then
			if state.cleared == true then
				return
			end
			state.cleared = true
			state.phase = "done"
			cancelRunTimers(instance)
			removeBossRoomMobs(instance)
			state.escortMobId = 0
			spawnJun(instance, state)
			giveFragments(instance, state)
			fieldNotice(instance, field.bossRoom, line.cleared)
			logRun(instance, "stage 3 cleared")
		end
	end,
	onFail = function(instance: Instance, reason: string)
		local state = stateOf(instance)
		state.failed = true
		cancelRunTimers(instance)
		logRun(instance, `failed ({reason}) at stage {instance.stage}`)
	end,
}
