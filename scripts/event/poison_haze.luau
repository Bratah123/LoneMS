--!strict
-- Forest of Poison Haze party quest (Ellin PQ, 930000000-930000800): all nine stages and their hooks
local poisonHaze = require("lib/poison_haze")

local field = poisonHaze.field
local stage = poisonHaze.stage
local item = poisonHaze.item
local mob = poisonHaze.mob
local reactor = poisonHaze.reactor
local rules = poisonHaze.rules
local spot = poisonHaze.spot

local kSprightTimer = "sprights"

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] {poisonHaze.event}: {text}`)
end

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.ready ~= true then
		state.ready = true
		state.startedAt = os.time()
		state.mazeDone = false
		state.marbles = 0
		state.sprightsDone = false
		state.sprightCursor = 0
		state.captureSprite = false
		state.captureNext = false
		state.stoneBox = ""
		state.stoneDropped = false
		state.stoneReissues = 0
		state.stoneCleared = false
		state.golemSpawned = false
		state.golemDown = false
		state.rewarded = {}
		state.rewardLeft = false
		state.fountain = false
		state.failed = false
	end
	return state
end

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

local function anyMemberHolds(instance: Instance, itemId: number): boolean
	for _, memberId in instance:members() do
		if instance:itemCount(memberId, itemId) > 0 then
			return true
		end
	end
	return false
end

local function topUpSprights(instance: Instance, state: { [string]: any })
	if instance.stage ~= stage.capture or state.sprightsDone == true then
		return
	end
	local missing = rules.sprightCount - instance:mobCount(field.capture, mob.spright)
	if missing > 0 then
		local spawns = poisonHaze.sprightSpawns
		local cursor: number = state.sprightCursor or 0
		for _ = 1, missing do
			cursor = (cursor % #spawns) + 1
			local point = spawns[cursor]
			instance:spawnMobs(field.capture, mob.spright, point.x, point.y, 1)
		end
		state.sprightCursor = cursor
		logRun(instance, `topped up {missing} Poisoned Sprights`)
	end
	instance:setTimer(kSprightTimer, rules.sprightTopUpSeconds)
end

local function givePurificationMarbles(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= stage.capture or state.sprightsDone == true or not standsIn(instance, characterId, field.capture) then
		return
	end
	if instance:itemCount(characterId, item.purificationMarble) > 0 then
		instance:message(characterId, "You still have Purification Marbles.")
		return
	end
	instance:giveItem(characterId, item.purificationMarble, rules.purificationGrant)
	logRun(instance, `gave {rules.purificationGrant} Purification Marbles to {characterId}`)
end

local function handInMarbles(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= stage.capture or state.sprightsDone == true or not standsIn(instance, characterId, field.capture) then
		return
	end
	local needed = rules.marblesGoal - state.marbles
	if needed <= 0 then
		return
	end
	local taken = instance:takeItem(characterId, item.monsterMarble, needed)
	if taken <= 0 then
		return
	end
	state.marbles += taken
	instance:staticScreenMessage(0, `Monster Marbles: {state.marbles} / {rules.marblesGoal}`)
	logRun(instance, `character {characterId} handed in {taken} Monster Marbles ({state.marbles} / {rules.marblesGoal})`)
	if state.marbles >= rules.marblesGoal then
		state.sprightsDone = true
		instance:clearStage()
	end
end

local function checkStone(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= stage.jump or state.stoneCleared == true or not standsIn(instance, characterId, field.jump) then
		return
	end
	if anyMemberHolds(instance, item.purpleStone) then
		state.stoneCleared = true
		logRun(instance, `Purple Stone of Magic confirmed by {characterId}`)
		instance:clearStage()
		return
	end
	if state.stoneDropped == true then
		if state.stoneReissues < rules.maxStoneReissues then
			state.stoneReissues += 1
			local copy = instance:field(field.jump)
			if copy ~= nil then
				copy:dropItemAt(item.purpleStone, spot.jumpSprite.x, spot.jumpSprite.y)
			end
			instance:message(0, "The Purple Stone of Magic has been dropped by the Sprite.")
			logRun(instance, `re-issued Purple Stone of Magic ({state.stoneReissues} / {rules.maxStoneReissues})`)
			return
		end
		instance:message(characterId, "The Sprite cannot conjure any more Purple Stones of Magic.")
		return
	end
	instance:message(characterId, "Search the boxes up high.")
end

local function rewardMember(instance: Instance, state: { [string]: any }, user: User)
	if state.rewarded[user.id] == true then
		return
	end
	state.rewarded[user.id] = true
	local elapsed = os.time() - (state.startedAt or os.time())
	local fragments: number = state.fragments
		or (if elapsed < rules.fastClearSeconds then rules.fastFragments else rules.baseFragments)
	instance:gainExpPercent(user.id, rules.finalExpPercent)
	instance:giveItem(user.id, item.altaireFragment, fragments)
	logRun(instance, `character {user.id} rewarded: {rules.finalExpPercent}% EXP, {fragments} Altaire Fragments`)
end

return {
	fields = {
		field.entrance,
		field.trees,
		field.puddle,
		field.maze,
		field.capture,
		field.jump,
		field.boss,
		field.reward,
		field.exit,
	},
	returnField = field.guestHouse,
	showClock = true,
	partyQuest = {
		timeLimit = rules.timeLimit,
		showClock = true,
		levelMin = rules.levelMin,
		memberMin = rules.memberMin,
		memberMax = rules.memberMax,
		entryFields = { field.guestHouse, field.ellinForest },
		leaderOnly = true,
		daily = { limit = rules.dailyLimit },
		partyPoints = rules.partyPoints,
		closeBelowMin = false,
		pullParty = true,
		leaderLeave = "continue",
		mobScaling = "party",
		items = {
			item.purificationMarble,
			item.concentratedPoison,
			item.dilutedPoison,
			item.purpleStone,
			item.golemMarble,
			item.monsterMarble,
		},
	},
	stages = {
		{ field = field.entrance, clear = { kind = "script" }, silentClear = true, exit = { portal = "east00", to = field.trees } },
		{ field = field.trees, expPercent = rules.stageExpPercent, clear = { kind = "kill" }, exit = { portal = "east00", to = field.puddle } },
		{
			field = field.puddle,
			expPercent = rules.stageExpPercent,
			clear = { kind = "reactor", template = reactor.spine, state = 4 },
			exit = { portal = "east00", to = field.maze },
		},
		{ field = field.maze, expPercent = rules.stageExpPercent, clear = { kind = "script" } },
		{ field = field.capture, expPercent = rules.stageExpPercent, clear = { kind = "script" } },
		{ field = field.jump, expPercent = rules.stageExpPercent, clear = { kind = "script" } },
		{ field = field.boss, expPercent = rules.stageExpPercent, clear = { kind = "script" }, exit = { portal = "out00", to = field.reward } },
		{ field = field.reward, clear = { kind = "script" }, silentClear = true },
		{ field = field.exit, reward = true, exit = { portal = "east00", to = field.guestHouse, leaves = true } },
	},
	onStart = function(instance: Instance)
		stateOf(instance)
	end,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = stateOf(instance)
		if user.fieldId ~= fieldId then
			return
		end
		local notice = poisonHaze.stageNotice[fieldId]
		if notice ~= nil then
			user:weatherNotice(notice, poisonHaze.notice.type, poisonHaze.notice.ms)
		end
		if fieldId == field.reward then
			rewardMember(instance, state, user)
		end
	end,
	onStageEnter = function(instance: Instance, user: User, stageIndex: number)
		local state = stateOf(instance)
		if stageIndex == stage.entrance then
			instance:clearStage()
		elseif stageIndex == stage.maze then
			local maze = poisonHaze.rollMaze()
			state.maze = maze
			logRun(instance, `maze {poisonHaze.describeMaze(maze)}`)
		elseif stageIndex == stage.capture then
			instance:setTimer(kSprightTimer, rules.sprightTopUpSeconds)
		elseif stageIndex == stage.jump then
			local stoneBox = `an{math.random(1, rules.boxCount)}`
			state.stoneBox = stoneBox
			logRun(instance, `stone box {stoneBox}`)
		elseif stageIndex == stage.reward then
			local elapsed = os.time() - (state.startedAt or os.time())
			state.fragments = if elapsed < rules.fastClearSeconds then rules.fastFragments else rules.baseFragments
			logRun(instance, `reached reward in {elapsed}s ({state.fragments} fragments)`)
		end
	end,
	onStageClear = function(instance: Instance, stageIndex: number)
		local state = stateOf(instance)
		if stageIndex == stage.puddle then
			local copy = instance:field(field.puddle)
			if copy ~= nil then
				copy:setMobRespawn(false)
			end
			instance:removeMobs(field.puddle)
		elseif stageIndex == stage.maze then
			state.mazeDone = true
			instance:warpAll(field.capture)
		elseif stageIndex == stage.capture then
			state.sprightsDone = true
			instance:cancelTimer(kSprightTimer)
			instance:removeMobs(field.capture)
			if state.captureSprite ~= true then
				state.captureSprite = true
				local copy = instance:field(field.capture)
				if copy ~= nil then
					copy:spawnNpc(poisonHaze.npc.sprite, spot.captureSprite.x, spot.captureSprite.y)
				end
				instance:message(0, "The Sprite has come to guide you.")
			end
		elseif stageIndex == stage.jump then
			state.stoneCleared = true
			instance:warpAll(field.boss)
		elseif stageIndex == stage.boss then
			state.golemDown = true
			instance:removeMobs(field.boss)
			instance:message(0, "The forest is free of poison!")
		elseif stageIndex == stage.reward then
			state.rewardLeft = true
			instance:warpAll(field.exit)
		end
	end,
	onSignal = function(instance: Instance, name: string, characterId: number)
		if characterId <= 0 then
			return
		end
		local state = stateOf(instance)
		if name == "maze" then
			if instance.stage == stage.maze and state.mazeDone ~= true and standsIn(instance, characterId, field.maze) then
				state.mazeDone = true
				logRun(instance, `Ellin found in room 11 by {characterId}`)
				instance:clearStage()
			end
		elseif name == "purify" then
			givePurificationMarbles(instance, state, characterId)
		elseif name == "marbles" then
			handInMarbles(instance, state, characterId)
		elseif name == "next" then
			if instance.stage == stage.capture and state.sprightsDone == true and state.captureNext ~= true and standsIn(instance, characterId, field.capture) then
				state.captureNext = true
				instance:warpAll(field.jump)
			end
		elseif name == "stone" then
			checkStone(instance, state, characterId)
		elseif name == "leave" then
			if instance.stage == stage.reward and state.rewardLeft ~= true and standsIn(instance, characterId, field.reward) then
				state.rewardLeft = true
				instance:clearStage()
			end
		elseif name == "giveUp" then
			logRun(instance, `character {characterId} gave up`)
			instance:warp(characterId, field.guestHouse)
		end
	end,
	onReactorHit = function(instance: Instance, templateId: number, name: string, fieldId: number, characterId: number, reactorState: number, x: number, y: number)
		local state = stateOf(instance)
		if fieldId == field.puddle and templateId == reactor.puddle and reactorState == 1 then
			local copy = instance:field(field.puddle)
			if copy ~= nil then
				copy:dropItemAt(item.dilutedPoison, spot.puddleDrop.x, spot.puddleDrop.y)
			end
		elseif fieldId == field.jump and templateId == reactor.box and reactorState == 1 then
			if name == state.stoneBox and state.stoneDropped ~= true then
				state.stoneDropped = true
				local copy = instance:field(field.jump)
				if copy ~= nil then
					copy:dropItemAt(item.purpleStone, x, y)
				end
				instance:message(0, "The Purple Stone of Magic was in that box!")
				logRun(instance, `Purple Stone of Magic dropped from {name} at ({x}, {y})`)
			else
				instance:message(if characterId > 0 then characterId else 0, "This box is empty.")
			end
		elseif fieldId == field.boss and templateId == reactor.altar and reactorState == 1 then
			if state.golemSpawned ~= true and state.golemDown ~= true then
				state.golemSpawned = true
				local spawned = instance:spawnMobs(field.boss, mob.golem1, spot.golemSpawn.x, spot.golemSpawn.y)
				if #spawned == 0 then
					logRun(instance, "Poison Golem was refused a spawn, the stage cannot clear")
					return
				end
				instance:message(0, "The Poison Golem has awakened!")
				logRun(instance, "Poison Golem spawned")
			end
		elseif fieldId == field.exit and templateId == reactor.fountain and reactorState == 1 then
			if state.fountain ~= true then
				state.fountain = true
				instance:gainPartyExpPercent(rules.fountainExpPercent, field.exit)
				instance:message(0, "The fountain glows with the Golem's power.")
				logRun(instance, `fountain bonus +{rules.fountainExpPercent}% EXP triggered by {characterId}`)
			end
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number)
		if fieldId ~= field.boss then
			return
		end
		local state = stateOf(instance)
		if templateId == mob.golem1 then
			logRun(instance, `Poison Golem phase 1 defeated by {killerId}`)
		elseif templateId == mob.golem2 then
			logRun(instance, `Charged Poison Golem phase 2 defeated by {killerId}`)
		elseif templateId == mob.golem3 and state.golemDown ~= true and state.failed ~= true then
			state.golemDown = true
			logRun(instance, `Super-Charged Poison Golem phase 3 defeated by {killerId}`)
			instance:clearStage()
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == kSprightTimer then
			topUpSprights(instance, stateOf(instance))
		end
	end,
	onFail = function(instance: Instance, reason: string)
		local state = stateOf(instance)
		state.failed = true
		instance:cancelTimer(kSprightTimer)
		logRun(instance, `failed ({reason}) at stage {instance.stage}`)
	end,
}
