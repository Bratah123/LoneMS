--!strict
-- Resurrection of the Hoblin King (PQuest.img 1209): 4 stages (kill room, 2 escorts, Rex boss) and grave revive room
local shammos = require("lib/shammos")

local field = shammos.field

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] {shammos.event}: {text}`)
end

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.ready ~= true then
		state.ready = true
		state.stage1Cleared = false
		state.escortMobId = 0
		state.escortFieldId = 0
		state.escortArrived = false
		state.escortRested = false
		state.aloneSeconds = nil
		state.sealBroken = false
		state.rexSpawned = false
		state.rexDown = false
		state.marksAwarded = false
		state.failed = false
	end
	return state
end

local function cancelRunTimers(instance: Instance)
	instance:cancelTimer("escortCheck")
	instance:cancelTimer("escortMinTime")
	instance:cancelTimer("breakSeal")
	instance:cancelTimer("spawnRex")
end

local function clearStage4Mobs(instance: Instance)
	local copy = instance:field(field.stage4)
	if copy == nil then
		return
	end
	copy:removeMobs(shammos.mob.shammos)
	for _, mobId in shammos.hostileMobs do
		copy:removeMobs(mobId)
	end
end

local function startEscortStage(instance: Instance, state: { [string]: any }, fieldId: number, randomRoute: boolean)
	instance:cancelTimer("escortCheck")
	instance:cancelTimer("escortMinTime")
	local copy = instance:field(fieldId)
	local spot = shammos.escortSpawn[fieldId]
	if copy == nil or spot == nil then
		return
	end
	local spawned = instance:spawnMobs(fieldId, shammos.mob.shammos, spot.x, spot.y, 1)
	if #spawned == 0 then
		logRun(instance, `Shammos failed to spawn in field {fieldId}`)
		instance:fail("escortSpawnFailed")
		return
	end
	local mobId = spawned[1]
	state.escortMobId = mobId
	state.escortFieldId = fieldId
	state.escortArrived = false
	state.aloneSeconds = nil
	local route = if randomRoute then { random = true } else nil
	local nodes = copy:startEscort(mobId, route)
	if nodes == 0 then
		logRun(instance, `Shammos failed to start escort in field {fieldId}`)
		instance:fail("escortRouteFailed")
		return
	end
	local minTime = copy:escortMinTime()
	if minTime > 0 then
		state.escortRested = false
		instance:setTimer("escortMinTime", minTime)
	else
		state.escortRested = true
	end
	if fieldId == field.stage2 or fieldId == field.stage3 then
		instance:setTimer("escortCheck", shammos.proximity.checkSeconds)
	end
end

local function checkEscortProximity(instance: Instance, state: { [string]: any })
	if state.failed == true or state.escortArrived == true or state.escortMobId <= 0 then
		return
	end
	if instance.stage ~= 2 and instance.stage ~= 3 then
		return
	end
	local copy = instance:field(state.escortFieldId)
	if copy == nil then
		return
	end
	local st = copy:escortState(state.escortMobId)
	if st == nil or st.arrived then
		return
	end
	local radius = shammos.proximity.radius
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
		copy:weatherNotice(shammos.line.abandonWarn, shammos.notice.type, shammos.notice.ms)
	else
		state.aloneSeconds += shammos.proximity.checkSeconds
		if state.aloneSeconds >= shammos.proximity.abandonSeconds then
			copy:weatherNotice(shammos.line.abandoned, shammos.notice.type, shammos.notice.ms)
			logRun(instance, `Shammos abandoned in field {state.escortFieldId}`)
			instance:fail("shammosAbandoned")
			return
		end
	end
	instance:setTimer("escortCheck", shammos.proximity.checkSeconds)
end

local function awardStage4Marks(instance: Instance, state: { [string]: any })
	if state.marksAwarded == true then
		return
	end
	state.marksAwarded = true
	local rewarded = 0
	for _, member in instance:members() do
		if instance:giveItem(member, shammos.item.mark, shammos.clearMarks) then
			rewarded += 1
		end
	end
	local copy = instance:field(field.stage4)
	if copy ~= nil then
		copy:weatherNotice(shammos.line.rexDown, shammos.notice.type, shammos.notice.ms)
	end
	logRun(instance, `Stage 4 cleared, {rewarded} members received {shammos.clearMarks} Hobb Warrior Marks`)
end

return {
	fields = {
		field.stage1,
		field.stage2,
		field.stage3,
		field.stage4,
		field.grave,
	},
	deathReturns = {
		[field.stage1] = field.grave,
		[field.stage2] = field.grave,
		[field.stage3] = field.grave,
		[field.stage4] = field.grave,
	},
	returnField = field.result,
	showClock = true,
	partyQuest = {
		pquest = shammos.pquest,
		pqEntry = "shammos",
		entryFields = { field.guestHouse, field.guestHouseAdvanced, field.chiefResidence, field.lobby },
		leaderOnly = true,
		closeBelowMin = true,
		pullParty = true,
		leaderLeave = "fail",
		mobScaling = "party",
		clearRecord = shammos.pquest,
		partyPoints = shammos.partyPoints,
	},
	stages = {
		{
			field = field.stage1,
			expPercent = shammos.stageExp[1],
			clear = { kind = "kill" },
		},
		{
			field = field.stage2,
			expPercent = shammos.stageExp[2],
			clear = { kind = "script" },
			exit = { portal = "out00", to = field.stage3 },
		},
		{
			field = field.stage3,
			expPercent = shammos.stageExp[3],
			clear = { kind = "script" },
			exit = { portal = "out00", to = field.stage4 },
		},
		{
			field = field.stage4,
			expPercent = shammos.stageExp[4],
			clear = { kind = "script" },
			stayAfterClear = true,
		},
	},
	onStageEnter = function(instance: Instance, _user: User, stage: number)
		local state = stateOf(instance)
		if stage == 1 then
			local copy = instance:field(field.stage1)
			if copy ~= nil then
				copy:weatherNotice(shammos.line.stage1, shammos.notice.type, shammos.notice.ms)
			end
		elseif stage == 2 then
			local copy = instance:field(field.stage2)
			if copy ~= nil then
				copy:weatherNotice(shammos.line.stage2, shammos.notice.type, shammos.notice.ms)
			end
			startEscortStage(instance, state, field.stage2, true)
		elseif stage == 3 then
			local copy = instance:field(field.stage3)
			if copy ~= nil then
				copy:weatherNotice(shammos.line.stage3, shammos.notice.type, shammos.notice.ms)
			end
			startEscortStage(instance, state, field.stage3, true)
		elseif stage == 4 then
			local copy = instance:field(field.stage4)
			if copy ~= nil then
				copy:weatherNotice(shammos.line.stage4, shammos.notice.type, shammos.notice.ms)
			end
			startEscortStage(instance, state, field.stage4, false)
		end
	end,
	onEscort = function(instance: Instance, mobId: number, index: number, arrived: number)
		local state = stateOf(instance)
		if state.failed == true or mobId ~= state.escortMobId then
			return
		end
		if instance.stage == 2 or instance.stage == 3 then
			if arrived == 1 and state.escortArrived ~= true then
				state.escortArrived = true
				instance:cancelTimer("escortCheck")
				if state.escortRested == true then
					instance:clearStage()
				else
					logRun(instance, `Shammos reached end of stage {instance.stage} before EscortMinTime`)
				end
			end
		elseif instance.stage == 4 then
			if index == shammos.stage4.sealNodeIndex and state.sealBroken ~= true then
				state.sealBroken = true
				instance:setTimer("breakSeal", shammos.stage4.breakSealSeconds)
				instance:setTimer("spawnRex", shammos.stage4.spawnRexSeconds)
			end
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
			if (instance.stage == 2 or instance.stage == 3) and state.escortArrived == true then
				instance:clearStage()
			end
		elseif name == "breakSeal" then
			if instance.stage == 4 and state.rexDown ~= true then
				local copy = instance:field(field.stage4)
				if copy ~= nil then
					copy:setReactorState(shammos.reactor.bossLex, shammos.reactor.bossLexBroken)
				end
			end
		elseif name == "spawnRex" then
			if instance.stage == 4 and state.rexDown ~= true and state.rexSpawned ~= true then
				state.rexSpawned = true
				local spawned = instance:spawnMobs(field.stage4, shammos.mob.rex, shammos.rexSpawn.x, shammos.rexSpawn.y, 1)
				if #spawned == 0 then
					logRun(instance, "Rex failed to spawn in Stage 4")
					instance:fail("rexSpawnFailed")
					return
				end
				local copy = instance:field(field.stage4)
				if copy ~= nil then
					copy:weatherNotice(shammos.line.sealBroken, shammos.notice.type, shammos.notice.ms)
				end
				logRun(instance, "Rex spawned in Ancient Ice Cave")
			end
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number)
		local state = stateOf(instance)
		if state.failed == true then
			return
		end
		if templateId == shammos.mob.shammos and fieldId == state.escortFieldId then
			if state.rexDown == true or ((instance.stage == 2 or instance.stage == 3) and state.escortArrived == true) then
				return
			end
			cancelRunTimers(instance)
			local copy = instance:field(fieldId)
			if copy ~= nil then
				copy:weatherNotice(shammos.line.shammosDied, shammos.notice.type, shammos.notice.ms)
			end
			logRun(instance, `Shammos died in field {fieldId}`)
			instance:fail("shammosDied")
		elseif templateId == shammos.mob.rex and fieldId == field.stage4 and state.rexDown ~= true then
			state.rexDown = true
			clearStage4Mobs(instance)
			logRun(instance, `Rex defeated by {killerId}`)
			instance:clearStage()
		end
	end,
	onStageClear = function(instance: Instance, stage: number)
		local state = stateOf(instance)
		if stage == 1 then
			state.stage1Cleared = true
		elseif stage == 2 or stage == 3 then
			state.escortArrived = true
			instance:cancelTimer("escortCheck")
			instance:cancelTimer("escortMinTime")
		elseif stage == 4 then
			state.rexDown = true
			cancelRunTimers(instance)
			clearStage4Mobs(instance)
			awardStage4Marks(instance, state)
		end
	end,
	onSignal = function(instance: Instance, name: string, characterId: number)
		if characterId <= 0 then
			return
		end
		local state = stateOf(instance)
		if state.failed == true then
			return
		end
		if name == "advanceStage1" then
			if instance.stage == 1 and state.stage1Cleared == true and instance:isLeader(characterId) then
				instance:warpAll(field.stage2)
			end
		elseif name == "reviveReturn" then
			local target = shammos.stageField[instance.stage]
			if target ~= nil then
				instance:warp(characterId, target)
			end
		end
	end,
	onFail = function(instance: Instance, reason: string)
		local state = stateOf(instance)
		state.failed = true
		cancelRunTimers(instance)
		instance:setSessionValue(shammos.session.resultKey, shammos.session.failValue)
		logRun(instance, `failed ({reason}) at stage {instance.stage}`)
	end,
}
