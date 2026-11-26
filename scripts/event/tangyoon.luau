--!strict
-- Cooking with Tangyoon (PQuest.img 1327): five ingredient rounds, the Tasteburners, the taste game, the boss and the exits
local tangyoon = require("lib/tangyoon")

local field = tangyoon.field
local mob = tangyoon.mob
local rules = tangyoon.rules
local line = tangyoon.line
local notice = tangyoon.notice

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] {tangyoon.event}: {text}`)
end

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.ready ~= true then
		state.ready = true
		state.started = false
		state.dish = 0
		state.round = 0
		state.mistakes = 0
		state.phase = "idle"
		state.offer = {}
		state.right = 0
		state.waveMob = 0
		state.chooser = 0
		state.tasteTarget = 0
		state.tasters = {}
		state.levels = {}
		state.owed = {}
		state.claimed = {}
		state.perfect = false
		state.failed = false
	end
	return state
end

local function cauldronUsers(instance: Instance): { number }
	local ids: { number } = {}
	local copy = instance:field(field.cauldron)
	if copy == nil then
		return ids
	end
	for _, member in copy:users() do
		table.insert(ids, member.id)
	end
	return ids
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

local function cauldronNotice(instance: Instance, text: string)
	local copy = instance:field(field.cauldron)
	if copy ~= nil then
		copy:weatherNotice(text, notice.type, notice.ms)
	end
end

local function dishName(state: { [string]: any }): string
	return tangyoon.dishes[state.dish + 1]
end

-- The leader picks while in the cauldron, else the first cook there
local function chooserOf(instance: Instance): number
	local ids = cauldronUsers(instance)
	for _, id in ids do
		if instance:isLeader(id) then
			return id
		end
	end
	return ids[1] or 0
end

local function sendOffer(instance: Instance, state: { [string]: any }, chooser: number)
	local copy = instance:field(field.cauldron)
	if copy == nil or not copy:openCookRecipes(chooser, state.dish, state.offer) then
		logRun(instance, `round {state.round}: the recipe window for {chooser} was refused`)
		return
	end
	instance:message(chooser, string.format(line.chooser, state.round, state.round, dishName(state)))
end

local function offerRecipes(instance: Instance, state: { [string]: any })
	state.chooser = chooserOf(instance)
	if state.chooser ~= 0 then
		sendOffer(instance, state, state.chooser)
	end
end

local function buildOffer(state: { [string]: any }): { number }
	local right = tangyoon.ingredient(state.dish, state.round)
	local pool: { number } = {}
	for id = mob.firstIngredient, mob.firstIngredient + tangyoon.ingredientCount - 1 do
		if id ~= right then
			table.insert(pool, id)
		end
	end
	local offer = { right }
	for _ = 1, 4 do
		table.insert(offer, table.remove(pool, math.random(1, #pool)) :: number)
	end
	for index = #offer, 2, -1 do
		local other = math.random(1, index)
		offer[index], offer[other] = offer[other], offer[index]
	end
	state.right = right
	return offer
end

local function nextRound(instance: Instance, state: { [string]: any })
	state.round += 1
	state.phase = "offer"
	state.waveMob = 0
	state.offer = buildOffer(state)
	instance:staticScreenMessage(0, `{dishName(state)}: ingredient {state.round} / {tangyoon.roundCount}`)
	cauldronNotice(instance, string.format(line.choose, state.round, state.round, dishName(state)))
	offerRecipes(instance, state)
end

local function spawnWave(instance: Instance, state: { [string]: any })
	if state.phase ~= "wave" or state.failed == true then
		return
	end
	for _, spot in tangyoon.rimSpots do
		local room = rules.waveCap - instance:mobCount(field.cauldron, state.waveMob)
		if room > 0 then
			instance:spawnMobs(field.cauldron, state.waveMob, spot.x, spot.y, math.min(rules.wavePerSpot, room))
		end
	end
	instance:setTimer("wave", rules.waveTick)
end

local function spawnTasteburners(instance: Instance)
	for index = 1, rules.tasteburners do
		local spot = tangyoon.floorSpots[(index - 1) % #tangyoon.floorSpots + 1]
		instance:spawnMobs(field.cauldron, mob.tasteburner, spot.x, spot.y, 1)
	end
	cauldronNotice(instance, line.tasteburners)
	logRun(instance, `{rules.tasteburners} Tasteburners spawned`)
end

local function spawnBoss(instance: Instance, state: { [string]: any })
	if state.phase ~= "taste" or state.failed == true then
		return
	end
	state.phase = "boss"
	instance:cancelTimer("tasteWait")
	local template = if state.mistakes == 0 then mob.mrChomps else mob.trashCan
	local spawned = instance:spawnMobs(field.cauldron, template, tangyoon.bossSpot.x, tangyoon.bossSpot.y, 1)
	if #spawned == 0 then
		logRun(instance, `boss {template} was refused a spawn`)
		instance:fail("bossSpawn")
		return
	end
	cauldronNotice(instance, if state.mistakes == 0 then line.mrChomps else line.trashCan)
	logRun(instance, `boss {template} with {state.mistakes} mistakes`)
end

local function tasteDone(instance: Instance, state: { [string]: any })
	for _, pending in state.tasters do
		if pending == true then
			return
		end
	end
	spawnBoss(instance, state)
end

-- Each cook in the cauldron plays once; the boss waits for every answer, or the server's 30 s timeout
local function startTaste(instance: Instance, state: { [string]: any })
	if state.phase ~= "tasteWait" or state.failed == true then
		return
	end
	if instance:mobCount(field.cauldron) > 0 then
		instance:setTimer("tasteWait", rules.bossPoll)
		return
	end
	state.phase = "taste"
	state.tasters = {}
	local copy = instance:field(field.cauldron)
	if copy ~= nil then
		for _, id in cauldronUsers(instance) do
			if copy:openCookTaste(id, state.tasteTarget) then
				state.tasters[id] = true
			end
		end
	end
	cauldronNotice(instance, line.taste)
	logRun(instance, `taste target {state.tasteTarget}`)
	tasteDone(instance, state)
end

local function finishCooking(instance: Instance, state: { [string]: any })
	if instance:mobCount(field.cauldron, mob.tasteburner) > 0 then
		if rules.tasteburnersFail then
			cauldronNotice(instance, line.burned)
			logRun(instance, "the Tasteburners burned the dish")
			instance:fail("burned")
			return
		end
		state.mistakes += 1
		local copy = instance:field(field.cauldron)
		if copy ~= nil then
			copy:removeMobs(mob.tasteburner)
		end
	end
	state.phase = "tasteWait"
	startTaste(instance, state)
end

local function endRound(instance: Instance, state: { [string]: any })
	instance:cancelTimer("clearPoll")
	if state.round == 3 then
		spawnTasteburners(instance)
	end
	if state.round >= tangyoon.roundCount then
		finishCooking(instance, state)
	else
		nextRound(instance, state)
	end
end

local function checkClear(instance: Instance, state: { [string]: any }): boolean
	if state.phase ~= "clearing" or state.failed == true then
		return false
	end
	if instance:mobCount(field.cauldron, state.waveMob) > 0 then
		return false
	end
	endRound(instance, state)
	return true
end

local function endWave(instance: Instance, state: { [string]: any })
	if state.phase ~= "wave" then
		return
	end
	state.phase = "clearing"
	instance:cancelTimer("wave")
	cauldronNotice(instance, line.clear)
	if not checkClear(instance, state) then
		instance:setTimer("clearPoll", rules.clearPoll)
	end
end

local function onPick(instance: Instance, state: { [string]: any }, characterId: number, mobId: number)
	if state.phase ~= "offer" or characterId ~= state.chooser or state.failed == true then
		return
	end
	if table.find(state.offer, mobId) == nil or not standsIn(instance, characterId, field.cauldron) then
		return
	end
	local right = mobId == state.right
	if not right then
		state.mistakes += 1
	end
	logRun(instance, `dish {state.dish}, round {state.round} pick {mobId} {if right then "right" else "wrong"}`)
	state.phase = "wave"
	state.waveMob = mobId
	cauldronNotice(instance, line.picked)
	instance:setTimer("waveEnd", rules.waveSeconds)
	spawnWave(instance, state)
end

local function onTaste(instance: Instance, state: { [string]: any }, characterId: number, seconds: number, won: number)
	if state.phase ~= "taste" or state.tasters[characterId] ~= true then
		return
	end
	state.tasters[characterId] = false
	logRun(instance, `taste {characterId} {seconds} s / {state.tasteTarget} {if won == 1 then "won" else "lost"}`)
	if won == 1 and instance:applyItemEffect(characterId, tangyoon.item.gourmandPower) then
		instance:message(characterId, line.tasted)
	end
	tasteDone(instance, state)
end

-- The clear's exit: what each cook in the cauldron is owed, then the exit room. A !pq clear lands here too
local function leaveCauldron(instance: Instance, state: { [string]: any })
	if state.phase == "done" then
		return
	end
	state.phase = "done"
	for _, name in { "wave", "waveEnd", "clearPoll", "tasteWait" } do
		instance:cancelTimer(name)
	end
	instance:removeMobs(field.cauldron)
	state.perfect = state.mistakes == 0
	local ids = cauldronUsers(instance)
	local total = 0
	for _, id in ids do
		total += state.levels[id] or 0
	end
	local average = if #ids > 0 then total / #ids else 0
	for _, id in ids do
		state.owed[id] = {
			exp = tangyoon.expFor(state.levels[id] or 0, average),
			certificates = if state.perfect then rules.perfectCertificates else rules.certificates,
			perfect = state.perfect,
		}
	end
	logRun(instance, `cooked dish {state.dish} with {state.mistakes} mistakes, {#ids} cooks owed`)
	instance:setReturnField(field.kitchen)
	instance:warpAll(if state.perfect then field.perfectExit else field.exit)
	instance:setTimer("exit", rules.exitSeconds)
end

local function claim(instance: Instance, state: { [string]: any }, characterId: number)
	local owed = state.owed[characterId]
	if owed == nil or state.failed == true then
		return
	end
	if not standsIn(instance, characterId, field.perfectExit) and not standsIn(instance, characterId, field.exit) then
		return
	end
	state.owed[characterId] = nil
	state.claimed[characterId] = true
	instance:giveItem(characterId, tangyoon.item.certificate, owed.certificates)
	instance:gainExp(characterId, owed.exp)
	local counted = ""
	if owed.perfect and instance:questState(characterId, tangyoon.quest.approved) == tangyoon.kQuestStarted then
		local done = tonumber(instance:questRecord(characterId, tangyoon.quest.perfectCount)) or 0
		if done < tangyoon.perfectDishesNeeded then
			instance:setQuestRecord(characterId, tangyoon.quest.perfectCount, tostring(done + 1))
			counted = `, perfect dish {done + 1} / {tangyoon.perfectDishesNeeded}`
		end
	end
	instance:message(characterId, `You received {owed.certificates} Chef Certificate(s) and {owed.exp} EXP.`)
	logRun(instance, `claim {characterId}: {owed.certificates} certificates, {owed.exp} EXP{counted}`)
end

return {
	fields = { field.cauldron, field.perfectExit, field.exit },
	returnField = field.kitchen,
	showClock = true,
	partyQuest = {
		pquest = tangyoon.pquest,
		pqEntry = tangyoon.event,
		entryFields = { field.guestHouse },
		leaderOnly = true,
		levelMin = rules.levelMin,
		levelMax = rules.levelMax,
		closeBelowMin = false,
		pullParty = true,
		leaderLeave = "continue",
		mobScaling = "party",
		clearRecord = tangyoon.pquest,
		partyPoints = rules.partyPoints,
		timeLimit = rules.timeLimit,
	},
	stages = {
		{ field = field.cauldron, clear = { kind = "script" }, stayAfterClear = true },
	},
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = stateOf(instance)
		if fieldId == field.cauldron then
			state.levels[user.id] = user.level
			user:weatherNotice(line.welcome, notice.type, notice.ms)
		elseif fieldId == field.perfectExit or fieldId == field.exit then
			user:weatherNotice(line.cooked, notice.type, notice.ms)
		end
	end,
	onStageEnter = function(instance: Instance, user: User, stage: number)
		local state = stateOf(instance)
		if stage ~= 1 or state.started == true then
			return
		end
		state.started = true
		state.dish = math.random(0, tangyoon.dishCount - 1)
		state.tasteTarget = math.random(rules.tasteMin, rules.tasteMax)
		local copy = instance:field(field.cauldron)
		if copy ~= nil then
			copy:setMobRespawn(false)
		end
		logRun(instance, `dish {state.dish} ({dishName(state)}), taste target {state.tasteTarget}`)
		nextRound(instance, state)
	end,
	onStageClear = function(instance: Instance, stage: number)
		if stage == 1 then
			leaveCauldron(instance, stateOf(instance))
		end
	end,
	onSignal = function(instance: Instance, name: string, characterId: number, a: number?, b: number?)
		if characterId <= 0 then
			return
		end
		local state = stateOf(instance)
		if name == "cookPick" and a ~= nil then
			onPick(instance, state, characterId, a)
		elseif name == "cookTaste" and a ~= nil and b ~= nil then
			onTaste(instance, state, characterId, a, b)
		elseif name == "recipe" then
			if state.phase == "offer" and characterId == state.chooser and standsIn(instance, characterId, field.cauldron) then
				sendOffer(instance, state, characterId)
			end
		elseif name == "claim" then
			claim(instance, state, characterId)
		end
	end,
	onLeave = function(instance: Instance, characterId: number, fieldId: number)
		local state = stateOf(instance)
		if fieldId == field.cauldron then
			if state.tasters[characterId] == true then
				state.tasters[characterId] = false
				tasteDone(instance, state)
			end
			if state.phase == "offer" and characterId == state.chooser then
				offerRecipes(instance, state)
			end
		else
			state.owed[characterId] = nil
		end
	end,
	onTimer = function(instance: Instance, name: string)
		local state = stateOf(instance)
		if name == "wave" then
			spawnWave(instance, state)
		elseif name == "waveEnd" then
			endWave(instance, state)
		elseif name == "clearPoll" then
			if not checkClear(instance, state) and state.phase == "clearing" then
				instance:setTimer("clearPoll", rules.clearPoll)
			end
		elseif name == "tasteWait" then
			startTaste(instance, state)
		elseif name == "exit" then
			instance:finish()
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number)
		local state = stateOf(instance)
		if state.failed == true or fieldId ~= field.cauldron then
			return
		end
		if templateId == state.waveMob and state.phase == "clearing" then
			checkClear(instance, state)
		elseif (templateId == mob.mrChomps or templateId == mob.trashCan) and state.phase == "boss" then
			logRun(instance, `boss {templateId} defeated by {killerId}`)
			instance:clearStage()
		end
	end,
	onFail = function(instance: Instance, reason: string)
		local state = stateOf(instance)
		state.failed = true
		for _, name in { "wave", "waveEnd", "clearPoll", "tasteWait", "exit" } do
			instance:cancelTimer(name)
		end
		logRun(instance, `failed ({reason}) in round {state.round}, phase {state.phase}, {state.mistakes} mistakes`)
	end,
}
