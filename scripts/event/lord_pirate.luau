--!strict
-- Guon's Lord Pirate party quest (PQuest.img 1204): the run's stages and their content
local lordPirate = require("lib/lord_pirate")

local field = lordPirate.field
local item = lordPirate.item

local kBossStage = 4
local kRewardStage = 5
local kMarkStage = 2
local kDeckStage = 3
local kShoreStage = 1

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.ready ~= true then
		state.ready = true
		state.boxes = 0
		state.openedBoxes = {}
		state.chests = 0
		state.phase = 1
		state.marks = 0
		state.doors = 0
		state.closedDoors = {}
		state.openedChests = {}
		state.bossDown = false
		state.wuYang = false
		state.rewarded = {}
	end
	return state
end

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] {lordPirate.event}: {text}`)
end

local function copyOf(instance: Instance, fieldId: number): Field?
	return instance:field(fieldId)
end

local function clearShoreWhenDone(instance: Instance, state: { [string]: any })
	if instance.stage == kShoreStage and state.boxes >= lordPirate.box.count and instance:mobCount(field.step1) == 0 then
		instance:clearStage()
	end
end

local function openBox(instance: Instance, state: { [string]: any }, name: string)
	if state.openedBoxes[name] == true then
		return
	end
	state.openedBoxes[name] = true
	state.boxes += 1
	local copy = copyOf(instance, field.step1)
	local box = if copy ~= nil then copy:reactorByName(name) else nil
	if box ~= nil then
		for _, wave in lordPirate.box.ambush do
			instance:spawnMobs(field.step1, wave.mob, box.x, box.y, wave.count)
		end
	end
	instance:message(0, `A box has been opened. ({state.boxes} / {lordPirate.box.count})`)
	clearShoreWhenDone(instance, state)
end

local function dropChestLoot(instance: Instance, fieldId: number, name: string)
	local copy = copyOf(instance, fieldId)
	local chest = if copy ~= nil then copy:reactorByName(name) else nil
	if copy == nil or chest == nil then
		return
	end
	local loot = lordPirate.chest
	local x = chest.x - loot.spread * 2
	copy:dropItemAt(item.hatFragment, x, chest.y, loot.fragments)
	for index = 1, loot.potionCount do
		local potion = loot.potions[math.random(1, #loot.potions)]
		copy:dropItemAt(potion, x + loot.spread * index, chest.y)
	end
	copy:dropMesoAt(math.random(loot.mesoMin, loot.mesoMax), x + loot.spread * (loot.potionCount + 1), chest.y)
end

local function openChest(instance: Instance, state: { [string]: any }, fieldId: number, name: string)
	if state.openedChests[name] == true then
		return
	end
	state.openedChests[name] = true
	dropChestLoot(instance, fieldId, name)
	if state.bossChosen == true then
		logRun(instance, `chest {name} opened after the boss was chosen, not counted`)
		return
	end
	state.chests += 1
	instance:message(0, "The Lord Pirate's chest has been opened. That will certainly make him upset.")
	logRun(instance, `chest {name} opened, {state.chests} chests`)
end

local function clearDeckWhenDone(instance: Instance, state: { [string]: any })
	if instance.stage == kDeckStage and state.doors >= #lordPirate.doors and instance:mobCount(field.step3) == 0 then
		instance:clearStage()
	end
end

local function closeDoor(instance: Instance, state: { [string]: any }, name: string)
	if table.find(lordPirate.doors, name) == nil or state.closedDoors[name] == true then
		return
	end
	local copy = copyOf(instance, field.step3)
	local door = if copy ~= nil then copy:reactorByName(name) else nil
	if copy == nil or door == nil then
		return
	end
	state.closedDoors[name] = true
	state.doors += 1
	local reach = lordPirate.doorReach
	copy:setSpawnRect(door.x - reach.x, door.y - reach.y, door.x + reach.x, door.y + reach.y, false)
	instance:message(0, `A door has been closed. ({state.doors} / {#lordPirate.doors})`)
	if state.doors >= #lordPirate.doors then
		copy:setMobRespawn(false)
	end
	clearDeckWhenDone(instance, state)
end

local function releaseWuYang(instance: Instance, state: { [string]: any })
	if state.wuYang == true or instance.stage ~= kBossStage then
		return
	end
	state.wuYang = true
	instance:cancelTimer("wuYang")
	local copy = copyOf(instance, field.step4)
	if copy ~= nil then
		copy:spawnNpc(lordPirate.wuYang, lordPirate.wuYangSpawn.x, lordPirate.wuYangSpawn.y)
	end
end

local function startMarkPhase(instance: Instance, phase: number)
	local copy = copyOf(instance, field.step2)
	if copy == nil then
		return
	end
	copy:setRespawnTemplates({ lordPirate.markPhases[phase].mob })
	for index, other in lordPirate.markPhases do
		if index ~= phase then
			copy:removeMobs(other.mob)
		end
	end
end

local function handInMarks(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= kMarkStage or state.phase > #lordPirate.markPhases then
		return
	end
	local phase = lordPirate.markPhases[state.phase]
	local taken = instance:takeItem(characterId, phase.mark, lordPirate.marksPerPhase - state.marks)
	if taken <= 0 then
		instance:message(characterId, `You have no {phase.name} to hand in.`)
		return
	end
	state.marks += taken
	instance:message(characterId, `{state.marks} / {lordPirate.marksPerPhase} {phase.name} handed in.`)
	if state.marks < lordPirate.marksPerPhase then
		return
	end
	state.phase += 1
	state.marks = 0
	local upcoming = lordPirate.markPhases[state.phase]
	if upcoming ~= nil then
		startMarkPhase(instance, state.phase)
		instance:message(0, `Excellent! Now hunt me {lordPirate.marksPerPhase} {upcoming.medal} Medals.`)
		return
	end
	local copy = copyOf(instance, field.step2)
	if copy ~= nil then
		copy:setMobRespawn(false)
	end
	instance:removeMobs(field.step2)
	instance:message(0, "Excellent! Now let us go.")
	instance:clearStage()
end

local function reward(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= kRewardStage or state.rewarded[characterId] == true then
		return
	end
	state.rewarded[characterId] = true
	local percent = lordPirate.finalExpPercent[math.clamp(state.chests, 0, 2)]
	instance:gainExpPercent(characterId, percent)
	local kills = instance:killCount(characterId)
	local fragments = math.min(kills // lordPirate.killsPerFragment, lordPirate.maxFragments)
	if fragments > 0 then
		instance:giveItem(characterId, item.hatFragment, fragments)
	end
	logRun(instance, `character {characterId} rewarded: {percent}% EXP, {fragments} fragments for {kills} kills`)
end

return {
	fields = { field.step1, field.step2, field.step3, field.step4, field.reward },
	returnField = field.exit,
	showClock = true,
	partyQuest = {
		pquest = 1204,
		pqEntry = "lord_pirate",
		entryFields = { 910002000, 910002010 },
		leaderOnly = true,
		closeBelowMin = false,
		pullParty = true,
		leaderLeave = "continue",
		mobScaling = "party",
		items = { 4001117, 4001120, 4001121, 4001122, 4001123, 4001074 },
		clearRecord = 1204,
		partyPoints = 100,
	},
	stages = {
		{
			field = 925100000,
			expPercent = 2,
			clear = { kind = "script" },
			exit = { portal = "next00", to = 925100100 },
		},
		{
			field = 925100100,
			expPercent = 2,
			clear = { kind = "script" },
			exit = { portal = "next00", to = 925100400 },
			revealReactors = { { name = "treasure1", state = 1 } },
		},
		{
			field = 925100400,
			expPercent = 2,
			clear = { kind = "script" },
			exit = { portal = "next00", to = 925100500 },
			revealReactors = { { name = "treasure2", state = 1 } },
		},
		{ field = 925100500, expPercent = 2, clear = { kind = "script" } },
		{ field = 925100600, reward = true },
	},
	onStart = function(instance: Instance)
		stateOf(instance)
	end,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local notice = lordPirate.stageNotice[fieldId]
		if notice ~= nil then
			instance:message(user.id, notice)
		end
	end,
	onStageEnter = function(instance: Instance, user: User, stage: number)
		local state = stateOf(instance)
		if stage == kMarkStage then
			startMarkPhase(instance, state.phase)
		elseif stage == kBossStage then
			state.bossChosen = true
			local boss = lordPirate.bossFor(state.chests)
			local spawned = instance:spawnMobs(field.step4, boss, lordPirate.bossSpawn.x, lordPirate.bossSpawn.y)
			if #spawned == 0 then
				logRun(instance, `boss {boss} was refused a spawn, the stage cannot clear`)
				return
			end
			logRun(instance, `boss {boss} for {state.chests} chests`)
		end
	end,
	onReactorHit = function(instance: Instance, templateId: number, name: string, fieldId: number, characterId: number, reactorState: number)
		local state = stateOf(instance)
		if templateId == lordPirate.box.template and fieldId == field.step1 then
			openBox(instance, state, name)
		elseif templateId == lordPirate.chest.template and (fieldId == field.step2 or fieldId == field.step3) then
			openChest(instance, state, fieldId, name)
		elseif fieldId == field.step3 then
			closeDoor(instance, state, name)
		elseif templateId == lordPirate.wuYangReactor.template and fieldId == field.step4 then
			releaseWuYang(instance, state)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		local state = stateOf(instance)
		if fieldId == field.step1 then
			clearShoreWhenDone(instance, state)
		elseif fieldId == field.step3 then
			clearDeckWhenDone(instance, state)
		elseif fieldId == field.step4 and lordPirate.isBoss(templateId) and state.bossDown ~= true then
			state.bossDown = true
			instance:removeMobs(field.step4)
			instance:message(0, "As Lord Pirate dies, Wu Yang is released!")
			local copy = copyOf(instance, field.step4)
			local spot = lordPirate.wuYangReactor
			if copy ~= nil then
				copy:dropItemAt(item.wuYangSummon, spot.x, spot.y)
			end
			instance:setTimer("wuYang", lordPirate.wuYangFallbackSeconds)
			instance:clearStage()
			logRun(instance, `boss {templateId} defeated by {killerId}`)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "wuYang" then
			releaseWuYang(instance, stateOf(instance))
		end
	end,
	onSignal = function(instance: Instance, name: string, characterId: number)
		local state = stateOf(instance)
		if characterId <= 0 then
			return
		end
		if name == "marks" then
			handInMarks(instance, state, characterId)
		elseif name == "leave" then
			if instance.stage == kBossStage and state.wuYang == true and state.left ~= true then
				state.left = true
				instance:warpAll(field.reward)
			end
		elseif name == "reward" then
			reward(instance, state, characterId)
		end
	end,
	onFail = function(instance: Instance, reason: string)
		logRun(instance, `failed ({reason}) with {stateOf(instance).chests} chests`)
	end,
}
