--!strict
-- Dimension Invasion (PQuest 1322): five stages in the fieldType 49 arena, the meteor stage, then a hidden stage
local dimensionInvasion = require("lib/dimension_invasion")

local field = dimensionInvasion.field
local mob = dimensionInvasion.mob
local item = dimensionInvasion.item
local rules = dimensionInvasion.rules
local line = dimensionInvasion.line
local record = dimensionInvasion.record
local digit = dimensionInvasion.digit

local kTick = "tick"
local kFastBand = "fastBand"
local kSlowBand = "slowBand"

type Bonus = { kind: string, field: number, box: number, digit: number, line: string }

local bonuses: { [string]: Bonus } = {
	hilla = { kind = "hilla", field = field.hilla, box = item.hillaBox, digit = digit.hilla, line = line.hilla },
	hvsm = { kind = "hvsm", field = field.hvsm, box = item.hvsmBox, digit = digit.hvsm, line = line.hvsm },
	magnus = { kind = "magnus", field = field.magnus, box = item.magnusBox, digit = digit.magnus, line = line.magnus },
}
local bonusBySignal = { "hilla", "hvsm", "magnus" }

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] {dimensionInvasion.event}: {text}`)
end

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.ready ~= true then
		state.ready = true
		state.phase = "waiting"
		state.stage = 0
		state.wave = 0
		state.sinceWave = 0
		state.countdown = 0
		state.fastFired = false
		state.slowFired = false
		state.cleared = false
		state.failed = false
		state.bonus = nil
		state.forcedBonus = nil
		state.bonusStarted = false
	end
	return state
end

local function membersIn(instance: Instance, fieldId: number): { number }
	local copy = instance:field(fieldId)
	local ids = {}
	if copy == nil then
		return ids
	end
	for _, member in copy:users() do
		table.insert(ids, member.id)
	end
	return ids
end

local kEveryMember = 0

local function tellAll(instance: Instance, text: string)
	instance:staticScreenMessage(kEveryMember, text)
end

local function spawnGroup(instance: Instance, fieldId: number, group: dimensionInvasion.Group, gate: number)
	local x, y = dimensionInvasion.spawnPoint(group.at, gate)
	local spawned = instance:spawnMobs(fieldId, group.mob, x, y, group.count)
	if #spawned < group.count then
		logRun(instance, `{#spawned} of {group.count} x {group.mob} spawned in field {fieldId}`)
	end
end

local function spawnWave(instance: Instance, state: { [string]: any })
	local stage = dimensionInvasion.stages[state.stage]
	state.wave += 1
	state.sinceWave = 0
	local groups = if state.wave == stage.waves and stage.lastWave ~= nil then stage.lastWave else stage.groups
	local gate = math.random(1, #dimensionInvasion.position.gates)
	for _, group in groups do
		spawnGroup(instance, field.arena, group, gate)
	end
end

local function startStage(instance: Instance, state: { [string]: any }, index: number)
	local stage = dimensionInvasion.stages[index]
	local arena = instance:field(field.arena)
	if stage == nil or arena == nil then
		logRun(instance, `stage {index} cannot start, the arena copy is missing`)
		instance:fail("noArena")
		return
	end
	state.phase = "stage"
	state.stage = index
	state.wave = 0
	arena:setMultiStage(stage.index)
	arena:setMultiStageGauge(stage.limit)
	tellAll(instance, stage.line)
	if index == 5 then
		local centre = dimensionInvasion.position.centre
		instance:spawnMobs(field.arena, mob.obeliskShield, centre.x, centre.y, 1)
	end
	spawnWave(instance, state)
	logRun(instance, `stage {index} starts`)
end

local function payStage(instance: Instance, index: number, kind: string, box: number)
	local arena = instance:field(field.arena)
	if arena == nil then
		return
	end
	for _, member in membersIn(instance, field.arena) do
		local exp = dimensionInvasion.stageExp(index, instance:level(member))
		local _, gained = instance:gainExp(member, exp)
		arena:showMultiStageReward(member, kind, gained, box)
	end
end

local function clearWaveStage(instance: Instance, state: { [string]: any })
	if state.phase ~= "stage" then
		return
	end
	local index = state.stage
	logRun(instance, `stage {index} cleared`)
	if index == #dimensionInvasion.stages then
		if instance:clearStage() then
			state.phase = "clearing"
		else
			logRun(instance, "the stage 5 clear was refused, retried next tick")
		end
		return
	end
	payStage(instance, index, "exp", 0)
	state.phase = if index == 3 then "meteorWait" else "pause"
	state.countdown = rules.stagePause
end

local function rainMeteors(instance: Instance)
	local meteor = rules.meteor
	local atoms = {}
	for index = 1, meteor.perTick do
		local stone = meteor.stones[math.random(1, #meteor.stones)]
		atoms[index] = {
			type = stone.type,
			x = math.random(meteor.minX, meteor.maxX),
			y = meteor.skyY,
			speed = meteor.speed,
			speedFactor = meteor.speedFactor,
			radius = stone.radius,
			damagePercent = meteor.damagePercent,
			delay = math.random(0, meteor.staggerMs),
			distance = meteor.distance,
			angle = meteor.straightDown,
		}
	end
	instance:createObstacleAtoms(field.arena, atoms)
end

local function startMeteors(instance: Instance, state: { [string]: any })
	local arena = instance:field(field.arena)
	if arena ~= nil then
		arena:setMultiStage(dimensionInvasion.stages[4].index)
	end
	state.phase = "meteor"
	state.countdown = rules.meteor.seconds
	tellAll(instance, rules.meteor.line)
	logRun(instance, "meteor stage starts")
end

local function endMeteors(instance: Instance, state: { [string]: any })
	instance:clearObstacleAtoms(field.arena)
	local arena = instance:field(field.arena)
	if arena ~= nil then
		arena:setMultiStageGauge(0)
	end
	tellAll(instance, line.meteorOver)
	state.phase = "meteorRest"
	state.countdown = rules.meteor.pause
end

local function chooseBonus(state: { [string]: any }): string?
	if state.forcedBonus ~= nil then
		return state.forcedBonus
	end
	if not state.fastFired then
		return "hilla"
	end
	if not state.slowFired then
		return if math.random(1, 100) <= rules.bonus.hvsmChance then "hvsm" else nil
	end
	return "magnus"
end

local function recordStage5(instance: Instance)
	for _, member in membersIn(instance, field.arena) do
		local normal = tonumber(instance:questEx(member, record.quest, record.normal)) or 0
		instance:setQuestEx(member, record.quest, record.normal, tostring(normal + 1))
		local every = instance:questEx(member, record.quest, record.every)
		instance:setQuestEx(member, record.quest, record.every, dimensionInvasion.withDigit(every, digit.stage5))
	end
end

local function spawnBonusWave(instance: Instance, state: { [string]: any })
	state.wave += 1
	state.sinceWave = 0
	local position = dimensionInvasion.position
	if state.bonus == "hvsm" then
		local size = rules.hvsm.size
		instance:spawnMobs(field.hvsm, mob.commanderSpecter, position.specters.x, position.specters.y, size)
		instance:spawnMobs(field.hvsm, mob.generalBloodfang, position.bloodfangs.x, position.bloodfangs.y, size)
	elseif state.bonus == "magnus" then
		local centre = position.centre
		instance:spawnMobs(field.magnus, mob.specterShieldbearer, centre.x, centre.y, rules.magnus.size)
	end
end

local function startBonus(instance: Instance, state: { [string]: any })
	if state.bonusStarted then
		return
	end
	state.bonusStarted = true
	state.wave = 0
	local bonus = bonuses[state.bonus]
	tellAll(instance, bonus.line)
	if state.bonus == "hilla" then
		local centre = dimensionInvasion.position.centre
		instance:spawnMobs(field.hilla, mob.giantDarkheart, centre.x, centre.y, 1)
	else
		spawnBonusWave(instance, state)
	end
	logRun(instance, `hidden stage {state.bonus} starts`)
end

local function clearBonus(instance: Instance, state: { [string]: any })
	if state.phase ~= "bonus" then
		return
	end
	local bonus = bonuses[state.bonus]
	instance:removeMobs(bonus.field)
	local copy = instance:field(bonus.field)
	for _, member in membersIn(instance, bonus.field) do
		if instance:giveItem(member, bonus.box, 1, true) and copy ~= nil then
			copy:showMultiStageReward(member, "item", 0, bonus.box)
		end
		local every = instance:questEx(member, record.quest, record.every)
		instance:setQuestEx(member, record.quest, record.every, dimensionInvasion.withDigit(every, bonus.digit))
	end
	tellAll(instance, line.bonusCleared)
	state.phase = "finishing"
	state.countdown = rules.stagePause
	logRun(instance, `hidden stage {state.bonus} cleared`)
end

local function tickBonus(instance: Instance, state: { [string]: any })
	if not state.bonusStarted or state.bonus == "hilla" then
		return
	end
	state.sinceWave += 1
	local rule = if state.bonus == "hvsm" then rules.hvsm else rules.magnus
	local alive = instance:mobCount(bonuses[state.bonus].field)
	if state.bonus == "hvsm" then
		if state.sinceWave >= rule.interval then
			if state.wave < rule.waves then
				spawnBonusWave(instance, state)
			else
				clearBonus(instance, state)
			end
		end
	elseif state.wave < rule.waves then
		if alive == 0 or state.sinceWave >= rule.interval then
			spawnBonusWave(instance, state)
		end
	elseif alive == 0 then
		clearBonus(instance, state)
	end
end

local function tickStage(instance: Instance, state: { [string]: any })
	local arena = instance:field(field.arena)
	if arena == nil then
		return
	end
	local _, max, fullSeconds = arena:multiStageGauge()
	if max > 0 and fullSeconds >= rules.gaugeGrace then
		logRun(instance, `the gauge of stage {state.stage} stayed full`)
		instance:fail("gauge")
		return
	end
	local stage = dimensionInvasion.stages[state.stage]
	if stage.interval == 0 then
		return
	end
	state.sinceWave += 1
	local alive = instance:mobCount(field.arena)
	if state.wave < stage.waves then
		if alive == 0 or state.sinceWave >= stage.interval then
			spawnWave(instance, state)
		end
	elseif alive == 0 then
		clearWaveStage(instance, state)
	end
end

local function tickCountdown(instance: Instance, state: { [string]: any })
	state.countdown -= 1
	if state.phase == "meteor" then
		rainMeteors(instance)
		if state.countdown <= 0 then
			endMeteors(instance, state)
		end
		return
	end
	if state.countdown > 0 then
		return
	end
	if state.phase == "pause" then
		startStage(instance, state, state.stage + 1)
	elseif state.phase == "meteorWait" then
		startMeteors(instance, state)
	elseif state.phase == "meteorRest" then
		startStage(instance, state, 4)
	elseif state.phase == "bonusWait" then
		state.phase = "bonus"
		instance:warpAll(bonuses[state.bonus].field)
		instance:setTimeLimit(rules.bonus.seconds)
	elseif state.phase == "finishing" then
		state.phase = "done"
		instance:finish()
	end
end

local function onTick(instance: Instance, state: { [string]: any })
	if state.phase == "stage" then
		tickStage(instance, state)
	elseif state.phase == "bonus" then
		tickBonus(instance, state)
	elseif state.phase ~= "clearing" and state.phase ~= "waiting" then
		tickCountdown(instance, state)
	end
end

local function jumpToStage(instance: Instance, state: { [string]: any }, index: number)
	if state.cleared or index < 1 or index > #dimensionInvasion.stages then
		return
	end
	instance:removeMobs(field.arena)
	instance:clearObstacleAtoms(field.arena)
	logRun(instance, `jumped to stage {index}`)
	startStage(instance, state, index)
end

return {
	fields = { field.arena, field.hilla, field.hvsm, field.magnus },
	deathReturns = {
		[field.arena] = field.arena,
		[field.hilla] = field.hilla,
		[field.hvsm] = field.hvsm,
		[field.magnus] = field.magnus,
	},
	returnField = field.lobby,
	showClock = true,
	partyQuest = {
		pquest = dimensionInvasion.pquest,
		pqEntry = dimensionInvasion.event,
		entryFields = { field.lobby },
		leaderOnly = true,
		pullParty = true,
		leaderLeave = "continue",
		mobScaling = "party",
		clearRecord = dimensionInvasion.pquest,
		partyPoints = dimensionInvasion.partyPoints,
		timeLimit = rules.timeLimit,
		clearReward = { items = { [item.normalBox] = 1 } },
	},
	stages = {
		{ field = field.arena, clear = { kind = "script" }, stayAfterClear = true },
	},
	onStart = function(instance: Instance)
		stateOf(instance)
		instance:setTimer(kFastBand, rules.bonus.fastBand)
		instance:setTimer(kSlowBand, rules.bonus.slowBand)
	end,
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		local state = stateOf(instance)
		if state.bonus ~= nil and fieldId == bonuses[state.bonus].field and state.phase == "bonus" then
			startBonus(instance, state)
		end
	end,
	onStageEnter = function(instance: Instance, _user: User, stage: number)
		local state = stateOf(instance)
		if stage ~= 1 or state.phase ~= "waiting" or state.failed then
			return
		end
		startStage(instance, state, 1)
		instance:setTimer(kTick, rules.tickSeconds)
	end,
	onTimer = function(instance: Instance, name: string)
		local state = stateOf(instance)
		if state.failed or state.phase == "done" then
			return
		end
		if name == kFastBand then
			state.fastFired = true
		elseif name == kSlowBand then
			state.slowFired = true
		elseif name == kTick then
			instance:setTimer(kTick, rules.tickSeconds)
			onTick(instance, state)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, _killerId: number)
		local state = stateOf(instance)
		if state.failed then
			return
		end
		if templateId == mob.woodenHorse and fieldId == field.arena and state.phase == "stage" and state.stage == 2 then
			local arena = instance:field(field.arena)
			if arena ~= nil then
				arena:removeMobs(mob.horseSummon)
			end
			clearWaveStage(instance, state)
		elseif templateId == mob.giantDarkheart and fieldId == field.hilla and state.bonus == "hilla" then
			clearBonus(instance, state)
		end
	end,
	onStageClear = function(instance: Instance, stage: number)
		local state = stateOf(instance)
		if stage ~= 1 or state.cleared then
			return
		end
		state.cleared = true
		instance:removeMobs(field.arena)
		instance:clearObstacleAtoms(field.arena)
		local arena = instance:field(field.arena)
		if arena ~= nil then
			arena:setMultiStageGauge(0)
		end
		payStage(instance, #dimensionInvasion.stages, "expitem", item.normalBox)
		recordStage5(instance)
		tellAll(instance, line.cleared)
		state.bonus = chooseBonus(state)
		state.countdown = rules.stagePause
		if state.bonus == nil then
			state.phase = "finishing"
			tellAll(instance, line.noBonus)
		else
			state.phase = "bonusWait"
		end
		logRun(instance, `cleared, hidden stage {state.bonus or "none"}`)
	end,
	onSignal = function(instance: Instance, name: string, _characterId: number, number: number?)
		local state = stateOf(instance)
		if state.failed or number == nil then
			return
		end
		if name == "stage" then
			jumpToStage(instance, state, number)
		elseif name == "bonus" and bonusBySignal[number] ~= nil then
			state.forcedBonus = bonusBySignal[number]
			logRun(instance, `hidden stage forced to {state.forcedBonus}`)
		end
	end,
	onFail = function(instance: Instance, reason: string)
		local state = stateOf(instance)
		state.failed = true
		instance:cancelTimer(kTick)
		instance:clearObstacleAtoms(field.arena)
		logRun(instance, `failed ({reason}) at stage {state.stage}`)
	end,
}
