--!strict
-- Remnant of the Goddess party quest (Orbis PQ, 920010100-920011100): the pre-stage, the four piece rooms, the
-- statue, the Garden, freeing Minerva and the Treasure Storage
local orbisPq = require("lib/orbis_pq")

local field = orbisPq.field
local stage = orbisPq.stage
local mob = orbisPq.mob
local reactor = orbisPq.reactor
local item = orbisPq.item
local rules = orbisPq.rules
local notice = orbisPq.notice

local runFields = {
	field.preStage,
	field.lounge,
	field.storage,
	field.walkway,
	field.wayUp,
	field.centralHall,
	field.garden,
	field.treasure,
}

-- 920010100 still holds the old tower's room doors and the pit portals to the jails
local closedDoors = { "in00", "in01", "in02", "in05", "hiden00", "hiden01", "hiden02", "hiden03", "hiden04", "hiden05" }

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] {orbisPq.event}: {text}`)
end

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.ready ~= true then
		state.ready = true
		state.cleared = {}
		state.boxOpened = {}
		state.lpReissues = 0
		state.storageResets = 0
		state.catsSpawned = false
		state.pixieCalls = 0
		state.lit = {}
		state.placed = {}
		state.pieces = 0
		state.darkSpawned = false
		state.papaSpawned = false
		state.papaDown = false
		state.grassReissues = 0
		state.freed = false
		state.failed = false
		state.lastCheckAt = 0
	end
	if type(state.dayLp) ~= "number" then
		state.dayLp = orbisPq.dayLp()
		logRun(instance, `day LP {state.dayLp}`)
	end
	if type(state.storageTarget) ~= "table" then
		local target: { number } = {}
		for index = 1, #orbisPq.storageCats do
			target[index] = math.random(1, rules.storageTargetMax)
		end
		state.storageTarget = target
		logRun(instance, `storage target {table.concat(target, " ")} (Cellion Lioner Grupin)`)
	end
	if type(state.platform) ~= "table" then
		local answers = orbisPq.rollPlatforms()
		state.platform = answers
		logRun(instance, `platforms {table.concat(answers, " ")}`)
	end
	if type(state.leverPattern) ~= "number" then
		state.leverPattern = math.random(1, bit32.lshift(1, #orbisPq.leverNames) - 1)
		logRun(instance, `lever pattern {state.leverPattern}`)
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

local function fieldNotice(instance: Instance, fieldId: number, text: string)
	local copy = instance:field(fieldId)
	if copy ~= nil then
		copy:weatherNotice(text, notice.type, notice.ms)
	end
end

local function runNotice(instance: Instance, text: string)
	for _, fieldId in runFields do
		fieldNotice(instance, fieldId, text)
	end
end

local function wrongEffect(instance: Instance, fieldId: number)
	if instance:field(fieldId) == nil then
		return
	end
	instance:fieldEffect(fieldId, "screen", "quest/party/wrong_kor")
	instance:fieldEffect(fieldId, "sound", "Party1/Failed")
end

-- A held talk key cannot flood the checks and their effects
local function coolingDown(state: { [string]: any }): boolean
	local now = os.time()
	if now - (state.lastCheckAt or 0) < rules.checkCooldownSeconds then
		return true
	end
	state.lastCheckAt = now
	return false
end

-- The piece goes to the leader; a leader who is not inside leaves it to a member in the stage's field
local function giveToLeader(instance: Instance, itemId: number, fieldId: number): number?
	local members = instance:members()
	for _, memberId in members do
		if instance:isLeader(memberId) and instance:giveItem(memberId, itemId, 1) then
			return memberId
		end
	end
	for _, memberId in members do
		if standsIn(instance, memberId, fieldId) and instance:giveItem(memberId, itemId, 1) then
			return memberId
		end
	end
	for _, memberId in members do
		if instance:giveItem(memberId, itemId, 1) then
			return memberId
		end
	end
	return nil
end

local function handOutPiece(instance: Instance, itemId: number, fieldId: number, ordinal: string)
	local receiver = giveToLeader(instance, itemId, fieldId)
	if receiver == nil then
		logRun(instance, `the {ordinal} piece {itemId} found no member inside`)
		return
	end
	instance:message(0, `Eak hands the leader the {ordinal} piece of the statue.`)
	logRun(instance, `{ordinal} piece {itemId} given to {receiver}`)
end

local function heldByMembers(instance: Instance, itemId: number): number
	local total = 0
	for _, memberId in instance:members() do
		total += instance:itemCount(memberId, itemId)
	end
	return total
end

-- Stage 2, the Lounge

local function openLpBox(instance: Instance, state: { [string]: any }, templateId: number, x: number, y: number)
	local lp = orbisPq.boxLp(templateId)
	if lp == nil or state.boxOpened[templateId] == true then
		return
	end
	state.boxOpened[templateId] = true
	local copy = instance:field(field.lounge)
	if copy == nil then
		return
	end
	for offset = -30, 30, 20 do
		copy:dropItemAt(lp, x + offset, y, 1)
	end
	logRun(instance, `LP box {templateId} opened, four of LP {lp}`)
end

local function dropLp(instance: Instance, state: { [string]: any }, user: User, itemId: number)
	if instance.stage ~= stage.lounge or state.cleared[stage.lounge] == true or user.fieldId ~= field.lounge then
		return
	end
	if itemId == state.dayLp then
		logRun(instance, `LP {itemId} dropped by {user.id}: right`)
		instance:clearStage()
		return
	end
	logRun(instance, `LP {itemId} dropped by {user.id}: wrong`)
	wrongEffect(instance, field.lounge)
	instance:message(user.id, "That is not the Goddess's record for today.")
end

local function reissueLps(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= stage.lounge or state.cleared[stage.lounge] == true then
		return
	end
	if not standsIn(instance, characterId, field.lounge) or coolingDown(state) then
		return
	end
	local opened = 0
	for _ in state.boxOpened do
		opened += 1
	end
	local boxes = reactor.lastLpBox - reactor.firstLpBox + 1
	if opened < boxes then
		instance:message(characterId, `Open every box first. {opened} of {boxes} are open.`)
		return
	end
	if state.lpReissues >= rules.lpReissues then
		instance:message(characterId, "Eak has no records left to give.")
		return
	end
	local copy = instance:field(field.lounge)
	if copy == nil then
		return
	end
	state.lpReissues += 1
	local spot = orbisPq.lpReissueSpot
	for lp = item.firstLp, item.lastLp do
		copy:dropItemAt(lp, spot.x + (lp - item.firstLp - 3) * 30, spot.y, 1)
	end
	instance:message(0, "Eak found one of each record.")
	logRun(instance, `LPs reissued for {characterId} ({state.lpReissues} / {rules.lpReissues})`)
end

-- Stage 3, the Storage

local function catCounts(instance: Instance): { number }
	local counts: { number } = {}
	for index, mobId in orbisPq.storageCats do
		counts[index] = instance:mobCount(field.storage, mobId)
	end
	return counts
end

local function showStorage(instance: Instance, state: { [string]: any })
	instance:staticScreenMessage(0, orbisPq.storageProgress(catCounts(instance), state.storageTarget))
end

local function spawnCats(instance: Instance, state: { [string]: any })
	instance:removeMobs(field.storage)
	for _, spot in orbisPq.storageFloors do
		for _, mobId in orbisPq.storageCats do
			instance:spawnMobs(field.storage, mobId, spot.x, spot.y)
		end
	end
	state.catsSpawned = true
	showStorage(instance, state)
end

local function checkStorage(instance: Instance, state: { [string]: any }, characterId: number)
	local counts = catCounts(instance)
	local target = state.storageTarget
	local over: { string } = {}
	local under = false
	for index, mobId in orbisPq.storageCats do
		if counts[index] > target[index] then
			table.insert(over, `{counts[index] - target[index]} {orbisPq.catNames[mobId]}`)
		elseif counts[index] < target[index] then
			under = true
		end
	end
	logRun(instance, `storage check by {characterId}: {table.concat(counts, " ")} for {table.concat(target, " ")}`)
	if under then
		wrongEffect(instance, field.storage)
		instance:message(0, "Too many cats fell. Ask Eak to bring them back.")
		return
	end
	if #over > 0 then
		instance:message(0, `There are still too many: {table.concat(over, ", ")}.`)
		return
	end
	instance:clearStage()
end

local function resetStorage(instance: Instance, state: { [string]: any }, characterId: number)
	if state.storageResets >= rules.storageResets then
		instance:message(0, "Eak: The cats will not come back again. Eek...")
		logRun(instance, `storage reset refused for {characterId}: none left`)
		instance:fail("storage")
		return
	end
	state.storageResets += 1
	spawnCats(instance, state)
	instance:message(0, `The cats are back. Resets left: {rules.storageResets - state.storageResets}`)
	logRun(instance, `storage reset {state.storageResets} by {characterId}`)
end

local function storageSignal(instance: Instance, state: { [string]: any }, characterId: number, reset: boolean)
	if instance.stage ~= stage.storage or state.cleared[stage.storage] == true or state.failed == true then
		return
	end
	if not instance:isLeader(characterId) or not standsIn(instance, characterId, field.storage) then
		return
	end
	if coolingDown(state) then
		return
	end
	if reset then
		resetStorage(instance, state, characterId)
	else
		checkStorage(instance, state, characterId)
	end
end

-- Stage 4, the Walkway

local function showPieces(instance: Instance)
	local held = heldByMembers(instance, item.smallPiece)
	instance:staticScreenMessage(0, `Small pieces collected: {math.min(held, rules.smallPieces)} / {rules.smallPieces}`)
end

local function pixiesAlive(instance: Instance): number
	local alive = 0
	for _, mobId in orbisPq.walkwayPixies do
		alive += instance:mobCount(field.walkway, mobId)
	end
	return alive
end

local function callPixies(instance: Instance, state: { [string]: any }, characterId: number, missing: number)
	if pixiesAlive(instance) > 0 then
		instance:message(characterId, `There are still pixies on the Walkway. Bring me {rules.smallPieces} small pieces.`)
		return
	end
	if state.pixieCalls >= rules.pixieCalls then
		instance:message(characterId, "Eak: The pixies will not come back again. Eek...")
		return
	end
	state.pixieCalls += 1
	local spots = orbisPq.pixieSpots
	for index = 1, math.min(missing, rules.smallPieces) do
		local spot = spots[(index - 1) % #spots + 1]
		instance:spawnMobs(field.walkway, spot.mob, spot.x, spot.y)
	end
	instance:message(0, `Eak calls {missing} pixies back to the Walkway.`)
	logRun(instance, `pixies called back for {characterId}: {missing} ({state.pixieCalls} / {rules.pixieCalls})`)
end

local function handInPieces(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= stage.walkway or state.cleared[stage.walkway] == true or state.failed == true then
		return
	end
	if not instance:isLeader(characterId) or not standsIn(instance, characterId, field.walkway) then
		return
	end
	if coolingDown(state) then
		return
	end
	local held = heldByMembers(instance, item.smallPiece)
	if held < rules.smallPieces then
		instance:message(characterId, `Bring me {rules.smallPieces} small pieces. You have {held}.`)
		callPixies(instance, state, characterId, rules.smallPieces - held)
		return
	end
	local needed = rules.smallPieces
	for _, memberId in instance:members() do
		if needed <= 0 then
			break
		end
		needed -= instance:takeItem(memberId, item.smallPiece, needed)
	end
	logRun(instance, `small pieces handed in by {characterId} ({rules.smallPieces - needed} taken)`)
	if needed > 0 then
		instance:message(characterId, "Some pieces were lost on the way. Bring me the rest.")
		return
	end
	instance:clearStage()
end

-- Stage 5, On the Way Up

local function lightPlatform(instance: Instance, state: { [string]: any }, characterId: number, row: any, col: any)
	if instance.stage ~= stage.wayUp or type(row) ~= "number" or type(col) ~= "number" then
		return
	end
	if row < 1 or row > orbisPq.platformRows or state.platform[row] ~= col then
		return
	end
	if state.lit[row] == true or not orbisPq.rowReachable(state.lit, row) then
		return
	end
	if not standsIn(instance, characterId, field.wayUp) then
		return
	end
	state.lit[row] = true
	instance:setObjectState(field.wayUp, `an{row}{col}`, 0)
	logRun(instance, `row {row} lit at {col} by {characterId}`)
end

local function checkLevers(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= stage.wayUp or state.cleared[stage.wayUp] == true or state.failed == true then
		return
	end
	if state.lit[orbisPq.platformRows] ~= true then
		return
	end
	local copy = instance:field(field.wayUp)
	if copy == nil then
		return
	end
	local states: { number } = {}
	for index, name in orbisPq.leverNames do
		local lever = copy:reactorByName(name)
		states[index] = if lever ~= nil then lever.state or 0 else 0
	end
	local mask = orbisPq.leverMask(states)
	if mask ~= state.leverPattern then
		return
	end
	logRun(instance, `levers matched {mask} by {characterId}`)
	instance:clearStage()
end

-- Stage 6, the Central Hall

local function placePiece(instance: Instance, state: { [string]: any }, name: string, characterId: number)
	if instance.stage ~= stage.centralHall or state.cleared[stage.centralHall] == true or state.placed[name] == true then
		return
	end
	state.placed[name] = true
	state.pieces += 1
	local copy = instance:field(field.centralHall)
	if copy ~= nil then
		copy:setReactorState("minerva", state.pieces)
	end
	instance:staticScreenMessage(0, `Pieces placed {state.pieces} / {orbisPq.statuePieces}`)
	logRun(instance, `piece {name} placed by {characterId} ({state.pieces} / {orbisPq.statuePieces})`)
	if state.pieces >= orbisPq.statuePieces then
		instance:clearStage()
	end
end

-- Stage 7, the Garden

local function plantSeed(instance: Instance, state: { [string]: any }, templateId: number, characterId: number, x: number, y: number)
	if state.failed == true then
		return
	end
	if templateId == reactor.papaPot and state.darkSpawned ~= true then
		state.darkSpawned = true
		local spawned = instance:spawnMobs(field.garden, mob.darkNependeath, x, y)
		if #spawned == 0 then
			logRun(instance, "the Dark Nependeath was refused a spawn")
			instance:fail("darkNependeath")
			return
		end
		fieldNotice(instance, field.garden, "A dark Nependeath sprouts from the pot!")
		logRun(instance, `Dark Nependeath from the pot planted by {characterId}`)
		return
	end
	instance:spawnMobs(field.garden, mob.nependeath, x, y)
	logRun(instance, `pot planted by {characterId}`)
end

local function spawnPapa(instance: Instance, state: { [string]: any })
	if state.failed == true or state.papaSpawned == true then
		return
	end
	state.papaSpawned = true
	local spot = orbisPq.papaSpot
	local spawned = instance:spawnMobs(field.garden, mob.papaPixie, spot.x, spot.y)
	if #spawned == 0 then
		logRun(instance, "Papa Pixie was refused a spawn")
		instance:fail("papa")
		return
	end
	fieldNotice(instance, field.garden, "Papa Pixie appears at the bottom of the Garden!")
	logRun(instance, "Papa Pixie spawned")
end

local function endPapa(instance: Instance, state: { [string]: any }, killerId: number)
	if state.failed == true or state.papaDown == true then
		return
	end
	state.papaDown = true
	local copy = instance:field(field.garden)
	if copy ~= nil then
		for _, summonId in orbisPq.papaSummons do
			copy:removeMobs(summonId)
		end
	end
	fieldNotice(instance, field.garden, "Bring the Even Stranger Seed to Eak.")
	logRun(instance, `Papa Pixie defeated by {killerId}`)
end

local function giveGrass(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= stage.garden or state.freed == true or state.failed == true then
		return
	end
	if not (standsIn(instance, characterId, field.garden) or standsIn(instance, characterId, field.centralHall)) then
		return
	end
	if coolingDown(state) then
		return
	end
	local cleared = state.cleared[stage.garden] == true
	if not cleared and state.papaDown ~= true then
		instance:message(characterId, "Defeat Papa Pixie first. Plant the seeds in the pots to find him.")
		return
	end
	if instance:takeItem(characterId, item.evenStrangerSeed, 1) > 0 then
		instance:giveItem(characterId, item.grassOfLife, 1)
		logRun(instance, `Grass of Life given to {characterId}`)
	elseif heldByMembers(instance, item.evenStrangerSeed) > 0 or heldByMembers(instance, item.grassOfLife) > 0 then
		instance:message(characterId, "Someone in your party holds what the Goddess needs.")
		return
	elseif state.grassReissues < rules.grassReissues then
		state.grassReissues += 1
		instance:giveItem(characterId, item.grassOfLife, 1)
		logRun(instance, `Grass of Life reissued to {characterId} ({state.grassReissues} / {rules.grassReissues})`)
	else
		instance:message(characterId, "Eak: There is no Grass of Life left. Eek...")
		return
	end
	if not cleared then
		instance:clearStage()
	end
end

local function freeMinerva(instance: Instance, state: { [string]: any }, characterId: number)
	if state.freed == true or state.failed == true then
		return
	end
	if instance.stage ~= stage.garden or state.cleared[stage.garden] ~= true then
		-- The Grass came early (a command): the statue waits for the Garden again
		local copy = instance:field(field.centralHall)
		if copy ~= nil then
			copy:setReactorState("minerva", orbisPq.statuePieces)
		end
		instance:giveItem(characterId, item.grassOfLife, 1)
		instance:message(characterId, "The Goddess is not ready. Return from the Garden first.")
		logRun(instance, `Minerva clicked by {characterId} before the Garden cleared`)
		return
	end
	state.freed = true
	instance:setReturnField(field.blessing)
	runNotice(instance, "Minerva is free! The Goddess thanks you.")
	logRun(instance, `Minerva freed by {characterId}`)
	instance:warpAll(field.treasure)
end

local function dropBonusLoot(instance: Instance, x: number, y: number)
	local copy = instance:field(field.treasure)
	if copy == nil then
		return
	end
	local loot = orbisPq.rollBonusLoot()
	if loot.meso ~= nil then
		copy:dropMesoAt(loot.meso, x, y)
	elseif loot.item ~= nil then
		copy:dropItemAt(loot.item, x, y, loot.count)
	end
end

local stageExits = {
	[stage.preStage] = { portal = "in02", to = field.lounge },
	[stage.lounge] = { portal = "st00", to = field.storage },
	[stage.storage] = { portal = "st00", to = field.walkway },
	[stage.walkway] = { portal = "st00", to = field.wayUp },
	[stage.wayUp] = { portal = "st00", to = field.centralHall },
	[stage.centralHall] = { portal = "in06", to = field.garden },
	-- The Garden leads back to the Central Hall, where the freed statue starts the Treasure Storage
	[stage.garden] = { portal = "in00", to = field.centralHall },
}

return {
	fields = runFields,
	returnField = field.wayOut,
	-- The platform portals act on the server's position of the user, not the point a CP 244 claims
	strictPortals = true,
	partyQuest = {
		pqEntry = orbisPq.event,
		timeLimit = rules.timeLimit,
		levelMin = rules.levelMin,
		memberMin = rules.memberMin,
		memberMax = rules.memberMax,
		entryFields = { field.guestHouse },
		leaderOnly = true,
		closeBelowMin = false,
		pullParty = true,
		leaderLeave = "continue",
		mobScaling = "party",
		partyPoints = rules.partyPoints,
		items = orbisPq.runItems,
	},
	stages = {
		{ field = field.preStage, clear = { kind = "script" }, silentClear = true, exit = stageExits[stage.preStage] },
		{ field = field.lounge, expPercent = rules.stageExpPercent, clear = { kind = "script" }, exit = stageExits[stage.lounge] },
		{ field = field.storage, expPercent = rules.stageExpPercent, clear = { kind = "script" }, exit = stageExits[stage.storage] },
		{ field = field.walkway, expPercent = rules.stageExpPercent, clear = { kind = "script" }, exit = stageExits[stage.walkway] },
		{ field = field.wayUp, expPercent = rules.stageExpPercent, clear = { kind = "script" }, exit = stageExits[stage.wayUp] },
		{
			field = field.centralHall,
			expPercent = rules.stageExpPercent,
			clear = { kind = "script" },
			exit = stageExits[stage.centralHall],
		},
		{ field = field.garden, expPercent = rules.gardenExpPercent, clear = { kind = "script" }, exit = stageExits[stage.garden] },
		{ field = field.treasure, reward = true, timeLimit = rules.treasureSeconds },
	},
	onStart = function(instance: Instance)
		stateOf(instance)
		for _, door in closedDoors do
			if not instance:closePortal(field.centralHall, door) then
				logRun(instance, `door {door} could not be closed`)
			end
		end
	end,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = stateOf(instance)
		if user.fieldId ~= fieldId then
			return
		end
		local text = orbisPq.stageNotice[fieldId]
		if fieldId == field.storage then
			text = orbisPq.storageTargetLine(state.storageTarget)
		elseif fieldId == field.centralHall then
			if state.cleared[stage.garden] == true then
				text = "Bring the Grass of Life to the Goddess's statue."
			elseif state.cleared[stage.centralHall] == true then
				text = "The statue is whole, but the Goddess still sleeps. The Grass of Life grows in the Garden."
			else
				text = `Place the four pieces of the statue. Pieces placed {state.pieces} / {orbisPq.statuePieces}`
			end
		end
		if text ~= nil then
			user:weatherNotice(text, notice.type, notice.ms)
		end
	end,
	onStageEnter = function(instance: Instance, user: User, stageIndex: number)
		local state = stateOf(instance)
		if stageIndex == stage.preStage then
			instance:clearStage()
		elseif stageIndex == stage.storage and state.catsSpawned ~= true then
			spawnCats(instance, state)
		end
	end,
	onStageClear = function(instance: Instance, stageIndex: number)
		local state = stateOf(instance)
		state.cleared[stageIndex] = true
		if stageIndex == stage.lounge then
			handOutPiece(instance, item.firstPiece, field.lounge, "1st")
		elseif stageIndex == stage.storage then
			handOutPiece(instance, item.secondPiece, field.storage, "2nd")
		elseif stageIndex == stage.walkway then
			handOutPiece(instance, item.thirdPiece, field.walkway, "3rd")
		elseif stageIndex == stage.wayUp then
			handOutPiece(instance, item.fourthPiece, field.wayUp, "4th")
		elseif stageIndex == stage.centralHall then
			-- A !pq clear skips the pieces; the statue still takes the Grass
			local copy = instance:field(field.centralHall)
			if copy ~= nil then
				copy:setReactorState("minerva", orbisPq.statuePieces)
			end
			fieldNotice(
				instance,
				field.centralHall,
				"The statue is whole, but the Goddess still sleeps. Eak says the Grass of Life grows in the Garden."
			)
		elseif stageIndex == stage.garden then
			runNotice(instance, "Bring the Grass of Life to the Goddess's statue.")
		end
	end,
	onSignal = function(instance: Instance, name: string, characterId: number, first: any, second: any)
		if characterId <= 0 then
			return
		end
		local state = stateOf(instance)
		if name == "lps" then
			reissueLps(instance, state, characterId)
		elseif name == "storage" then
			storageSignal(instance, state, characterId, false)
		elseif name == "storageReset" then
			storageSignal(instance, state, characterId, true)
		elseif name == "pieces" then
			handInPieces(instance, state, characterId)
		elseif name == "platform" then
			lightPlatform(instance, state, characterId, first, second)
		elseif name == "grass" then
			giveGrass(instance, state, characterId)
		end
	end,
	onItemDrop = function(instance: Instance, user: User, reactorTemplateId: number, itemId: number)
		if reactorTemplateId ~= reactor.phonograph or not orbisPq.isLp(itemId) then
			return
		end
		dropLp(instance, stateOf(instance), user, itemId)
	end,
	onPickUp = function(instance: Instance, user: User, itemId: number, fromMob: number)
		if itemId ~= item.smallPiece or instance.stage ~= stage.walkway or user.fieldId ~= field.walkway then
			return
		end
		showPieces(instance)
	end,
	onReactorHit = function(
		instance: Instance,
		templateId: number,
		name: string,
		fieldId: number,
		characterId: number,
		reactorState: number,
		x: number,
		y: number
	)
		local state = stateOf(instance)
		if fieldId == field.lounge then
			if reactorState == 1 and orbisPq.boxLp(templateId) ~= nil then
				openLpBox(instance, state, templateId, x, y)
			end
		elseif fieldId == field.wayUp then
			if templateId == reactor.lever and characterId > 0 then
				checkLevers(instance, state, characterId)
			end
		elseif fieldId == field.centralHall then
			if characterId <= 0 then
				return
			end
			if reactorState == 1 and orbisPq.statueHoles[name] ~= nil then
				placePiece(instance, state, name, characterId)
			elseif templateId == reactor.minerva and reactorState == orbisPq.statuePieces + 1 then
				freeMinerva(instance, state, characterId)
			end
		elseif fieldId == field.garden then
			if reactorState == 1 and characterId > 0 and (templateId == reactor.pot or templateId == reactor.papaPot) then
				plantSeed(instance, state, templateId, characterId, x, y)
			end
		end
	end,
	onReactorDestroy = function(instance: Instance, templateId: number, name: string, fieldId: number, characterId: number, x: number, y: number)
		if fieldId == field.treasure and templateId == reactor.bonusBox then
			dropBonusLoot(instance, x, y)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number)
		local state = stateOf(instance)
		if fieldId == field.storage then
			if instance.stage == stage.storage and state.cleared[stage.storage] ~= true then
				showStorage(instance, state)
			end
		elseif fieldId == field.garden then
			if templateId == mob.darkNependeath then
				spawnPapa(instance, state)
			elseif templateId == mob.papaPixie then
				endPapa(instance, state, killerId)
			end
		end
	end,
	onFail = function(instance: Instance, reason: string)
		local state = stateOf(instance)
		state.failed = true
		logRun(instance, `failed ({reason}) at stage {instance.stage}`)
	end,
}
