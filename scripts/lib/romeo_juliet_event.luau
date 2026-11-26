--!strict
-- Romeo and Juliet party quest: the event table of one side, its eight stages and every hook
local romeoJuliet = require("lib/romeo_juliet")

local stage = romeoJuliet.stage
local rules = romeoJuliet.rules
local spot = romeoJuliet.spot

-- Effect.wz quest/party/clear and Sound.wz Party1/Clear, the engine's stage clear pair
local kClearScreen = "quest/party/clear"
local kClearSound = "Party1/Clear"

type Side = romeoJuliet.Side
type State = { [string]: any }

return function(side: Side)
	local field = side.field

	local function logRun(instance: Instance, text: string)
		log(`[Instance {instance.id}] {side.event}: {text}`)
	end

	local function stateOf(instance: Instance): State
		local state = instance.state
		if state.ready ~= true then
			state.ready = true
			state.failed = false
			state.searched = {}
			state.letterGiven = false
			state.letter = false
			state.beakers = {}
			state.beakerCount = 0
			state.door = {}
			state.filesDone = false
			state.office = false
			state.officeDone = false
			state.angry = false
			state.unitOwner = {}
			state.lit = {}
			state.unitsDone = false
			state.bossDown = false
			state.lost = false
			state.levels = {}
			state.marbles = {}
		end
		if type(state.spots) ~= "table" then
			local spots = romeoJuliet.rollLabSpots()
			state.spots = spots
			logRun(instance, `lab spots {table.concat(spots, " ")}`)
		end
		if type(state.officeSwitch) ~= "number" then
			state.officeSwitch = math.random(1, rules.officeSpots)
			logRun(instance, `office switch click0{state.officeSwitch}`)
		end
		if type(state.units) ~= "table" then
			local units = romeoJuliet.rollUnitAnswers()
			state.units = units
			for unit, answers in units do
				logRun(instance, `unit {unit} answers {table.concat(answers, " ")}`)
			end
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

	local function memberIn(instance: Instance, characterId: number, fieldId: number): { id: number, x: number, y: number, alive: boolean }?
		local copy = instance:field(fieldId)
		if copy == nil then
			return nil
		end
		for _, member in copy:users() do
			if member.id == characterId then
				return member
			end
		end
		return nil
	end

	local function livingUsers(instance: Instance, fieldId: number): number
		local copy = instance:field(fieldId)
		if copy == nil then
			return 0
		end
		local count = 0
		for _, member in copy:users() do
			if member.alive then
				count += 1
			end
		end
		return count
	end

	local function fieldNotice(instance: Instance, fieldId: number, text: string)
		local copy = instance:field(fieldId)
		if copy ~= nil then
			copy:weatherNotice(text, side.notice, rules.noticeMs)
		end
	end

	local function setReactor(instance: Instance, fieldId: number, name: string, reactorState: number)
		local copy = instance:field(fieldId)
		if copy == nil or not copy:setReactorState(name, reactorState) then
			logRun(instance, `reactor {name} in {fieldId} could not be set to {reactorState}`)
		end
	end

	-- An instance copy exists only once someone entered it, and the object and effect bindings raise on a missing one
	local function setObject(instance: Instance, fieldId: number, name: string, objectState: number)
		if instance:field(fieldId) ~= nil then
			instance:setObjectState(fieldId, name, objectState)
		end
	end

	local function spawnNpc(instance: Instance, fieldId: number, templateId: number, at: romeoJuliet.Point): number
		local copy = instance:field(fieldId)
		if copy == nil then
			return 0
		end
		local objectId = copy:spawnNpc(templateId, at.x, at.y)
		if objectId == 0 then
			logRun(instance, `NPC {templateId} was refused a spawn in {fieldId}`)
		end
		return objectId
	end

	local function removeNpc(instance: Instance, fieldId: number, objectId: any)
		local copy = instance:field(fieldId)
		if copy ~= nil and type(objectId) == "number" and objectId ~= 0 then
			copy:removeNpc(objectId)
		end
	end

	local function isIndex(value: any, last: number): boolean
		return type(value) == "number" and value == math.floor(value) and value >= 1 and value <= last
	end

	local function labField(lab: number): number
		return if lab == 1 then field.darkLab1 else field.darkLab2
	end

	-- in00 (portal 1) and in01 (portal 2) of the Special Lab sit beside the doors
	local function labDoorPortal(lab: number): number
		return lab
	end

	local function search(instance: Instance, state: State, characterId: number, spotIndex: any, x: any, y: any)
		if instance.stage ~= stage.lab or not isIndex(spotIndex, rules.labSpots) then
			return
		end
		local member = memberIn(instance, characterId, field.lab)
		if member == nil or state.searched[spotIndex] == true then
			return
		end
		state.searched[spotIndex] = true
		local kind: string = state.spots[spotIndex] or "nothing"
		logRun(instance, `spot {spotIndex} -> {kind} for {characterId}`)
		local dropX: number = if type(x) == "number" then x else member.x
		local dropY: number = if type(y) == "number" then y else member.y
		if kind == "switch" then
			instance:clearStage()
		elseif kind == "letter" then
			if state.letterGiven == true then
				return
			end
			state.letterGiven = true
			if not instance:giveItem(characterId, side.item.letter, 1) then
				local copy = instance:field(field.lab)
				if copy ~= nil then
					copy:dropItemAt(side.item.letter, dropX, dropY)
				end
			end
		elseif kind == "exp" then
			instance:gainExp(characterId, rules.spotExp)
		elseif kind == "meso" then
			local copy = instance:field(field.lab)
			if copy ~= nil then
				copy:dropMesoAt(rules.spotMeso, dropX, dropY)
			end
		end
	end

	local function fillBeaker(instance: Instance, state: State, name: string)
		if instance.stage ~= stage.beakers or state.beakers[name] == true then
			return
		end
		state.beakers[name] = true
		state.beakerCount += 1
		local count: number = state.beakerCount
		setReactor(instance, field.beakers, romeoJuliet.reactorName(side, "2_door"), math.min(count, rules.beakers))
		instance:staticScreenMessage(0, `Beakers filled {count} / {rules.beakers}`)
		logRun(instance, `beaker {name} full ({count} / {rules.beakers})`)
		if count >= rules.beakers then
			instance:clearStage()
		end
	end

	local function openDoor(instance: Instance, state: State, lab: number)
		if instance.stage ~= stage.special then
			return
		end
		state.door[lab] = true
		if instance:field(labField(lab)) ~= nil then
			setReactor(instance, labField(lab), romeoJuliet.reactorName(side, `3{lab}_out`), 1)
		end
		instance:setTimer(`door{lab}`, rules.doorSeconds)
		logRun(instance, `dark lab {lab} door open`)
	end

	local function closeDoor(instance: Instance, state: State, lab: number)
		if state.door[lab] ~= true then
			return
		end
		state.door[lab] = false
		setReactor(instance, field.special, romeoJuliet.reactorName(side, `3_out{lab}`), 0)
		if instance:field(labField(lab)) ~= nil then
			setReactor(instance, labField(lab), romeoJuliet.reactorName(side, `3{lab}_out`), 0)
		end
		logRun(instance, `dark lab {lab} door closed`)
	end

	local function enterLab(instance: Instance, state: State, characterId: number, lab: any)
		if instance.stage ~= stage.special or state.filesDone == true or not isIndex(lab, 2) then
			return
		end
		if not standsIn(instance, characterId, field.special) then
			return
		end
		if state.door[lab] ~= true then
			instance:message(characterId, "The door is locked. Open it with a Card Key.")
			return
		end
		instance:warp(characterId, labField(lab), 0)
	end

	-- Nobody outside could open the door again, and speed and jump are capped inside, so an empty Special Lab lets them out
	local function leaveLab(instance: Instance, state: State, characterId: number, lab: any)
		if not isIndex(lab, 2) or not standsIn(instance, characterId, labField(lab)) then
			return
		end
		if state.door[lab] ~= true and livingUsers(instance, field.special) > 0 and state.filesDone ~= true then
			instance:message(characterId, "The door is locked from outside. Ask your party to open it with a Card Key.")
			return
		end
		instance:warp(characterId, field.special, labDoorPortal(lab))
	end

	local function dropFromBox(instance: Instance, templateId: number, fieldId: number, x: number, y: number)
		local copy = instance:field(fieldId)
		if copy == nil then
			return
		end
		if templateId == romeoJuliet.reactor.alcadnoFilesBox then
			copy:dropItemAt(romeoJuliet.item.alcadnoFiles, x, y)
			logRun(instance, `Alcadno's Experiment Files found in {fieldId}`)
		elseif templateId == romeoJuliet.reactor.zenumistFilesBox then
			copy:dropItemAt(romeoJuliet.item.zenumistFiles, x, y)
			logRun(instance, `Zenumist's Experiment Files found in {fieldId}`)
		elseif templateId == romeoJuliet.reactor.junkBox then
			local loot = romeoJuliet.rollJunk()
			if loot.meso ~= nil then
				copy:dropMesoAt(loot.meso, x, y)
			elseif loot.item ~= nil then
				copy:dropItemAt(loot.item, x, y, loot.count)
			end
		end
	end

	local function resolveOffice(instance: Instance, state: State, characterId: number, choice: any)
		if instance.stage ~= stage.office or state.office == true or state.failed == true then
			return
		end
		if not standsIn(instance, characterId, field.office) then
			return
		end
		state.office = true
		state.angry = choice == 1 and state.letter == true
		removeNpc(instance, field.office, state.officeYulete)
		state.officeYulete = nil
		local mutae = { romeoJuliet.mob.ironMutae, romeoJuliet.mob.mithrilMutae }
		for index, at in spot.mutae do
			instance:spawnMobs(field.office, mutae[(index - 1) % #mutae + 1], at.x, at.y)
		end
		fieldNotice(instance, field.office, "Yulete vanishes. His creations attack!")
		logRun(instance, `Yulete choice {if state.angry then "good" else "plain"} by {characterId}`)
	end

	local function findSwitch(instance: Instance, state: State, characterId: number, spotIndex: any)
		if instance.stage ~= stage.office or state.office ~= true or state.officeDone == true then
			return
		end
		if spotIndex ~= state.officeSwitch or not standsIn(instance, characterId, field.office) then
			return
		end
		logRun(instance, `office switch found by {characterId}`)
		instance:clearStage()
	end

	local function ownedUnit(state: State, characterId: number): number?
		for unit = 1, rules.units do
			if state.unitOwner[unit] == characterId then
				return unit
			end
		end
		return nil
	end

	local function takeUnit(instance: Instance, state: State, characterId: number, unit: any)
		if instance.stage ~= stage.units or state.unitsDone == true or not isIndex(unit, rules.units) then
			return
		end
		if not standsIn(instance, characterId, field.hub) then
			return
		end
		local owned = ownedUnit(state, characterId)
		if owned ~= nil and owned ~= unit then
			instance:message(characterId, "You already have a unit of your own.")
			return
		end
		local owner = state.unitOwner[unit]
		if owner ~= nil and owner ~= characterId then
			instance:message(characterId, "A party member is already in that unit.")
			return
		end
		state.unitOwner[unit] = characterId
		setObject(instance, field.hub, `r{unit}`, 0)
		logRun(instance, `unit {unit} owner {characterId}`)
		instance:warp(characterId, romeoJuliet.unitField(side, unit), 0)
	end

	local function passBox(instance: Instance, state: State, characterId: number, unit: any, row: any, col: any)
		if instance.stage ~= stage.units or state.unitsDone == true or not isIndex(unit, rules.units) then
			return
		end
		if type(row) ~= "number" or type(col) ~= "number" or row < 0 or row >= rules.unitRows then
			return
		end
		if state.unitOwner[unit] ~= characterId or state.units[unit][row + 1] ~= col then
			return
		end
		local unitField = romeoJuliet.unitField(side, unit)
		-- The top row's success point shares a spot with the unit's own exit, so the climber may be gone before this drains
		if row < rules.unitRows - 1 and not standsIn(instance, characterId, unitField) then
			return
		end
		if type(state.lit[unit]) ~= "table" then
			state.lit[unit] = {}
		end
		local lit = state.lit[unit]
		if lit[row + 1] == true or not romeoJuliet.rowReachable(lit, row) then
			return
		end
		lit[row + 1] = true
		setObject(instance, unitField, `an{row}{col}`, 0)
		logRun(instance, `box unit {unit} row {row} col {col} by {characterId}`)
		if row == rules.unitRows - 1 then
			instance:clearStage()
		end
	end

	local function standsInUnit(instance: Instance, characterId: number): boolean
		for unit = 1, rules.units do
			if standsIn(instance, characterId, romeoJuliet.unitField(side, unit)) then
				return true
			end
		end
		return false
	end

	local function summonBoss(instance: Instance, state: State, characterId: number)
		if instance.stage ~= stage.center or state.boss ~= nil or state.failed == true then
			return
		end
		if not standsIn(instance, characterId, field.center) then
			return
		end
		local boss = if state.angry == true then side.mob.angryBoss else side.mob.boss
		state.boss = boss
		removeNpc(instance, field.center, state.centerYulete)
		state.centerYulete = nil
		local spawned = instance:spawnMobs(field.center, boss, spot.boss.x, spot.boss.y)
		if #spawned == 0 then
			logRun(instance, `boss {boss} was refused a spawn`)
			instance:fail("boss")
			return
		end
		fieldNotice(instance, field.center, "Yulete unleashes his greatest work!")
		logRun(instance, `boss {boss} summoned by {characterId}`)
	end

	-- The clear's side effects run here so a !pq clear takes the same path as the kill
	local function endBoss(instance: Instance, state: State)
		state.bossDown = true
		local outcome = if state.lost == true then "lost" elseif state.angry == true then "angrySave" else "save"
		state.outcome = outcome
		local copy = instance:field(field.center)
		if copy ~= nil then
			copy:setMobRespawn(false)
		end
		instance:removeMobs(field.center)
		removeNpc(instance, field.center, state.centerYulete)
		state.centerYulete = nil
		for _, memberId in instance:members() do
			local level: number = state.levels[memberId] or 0
			if level > 0 then
				instance:gainExp(memberId, romeoJuliet.bossExp(level, outcome))
			end
		end
		local lover = side.loverSpot
		spawnNpc(instance, field.center, side.npc.helper, lover)
		if outcome ~= "lost" then
			spawnNpc(instance, field.center, side.npc.partner, { x = lover.x + spot.partnerOffset, y = lover.y })
		end
		fieldNotice(instance, field.center, `Talk to {side.helperName}.`)
		logRun(instance, `outcome {outcome}`)
	end

	local function spawnRewardNpcs(instance: Instance, state: State)
		if state.rewardNpcs == true then
			return
		end
		state.rewardNpcs = true
		spawnNpc(instance, field.reward, side.npc.helper, spot.rewardHelper)
		if state.outcome ~= "lost" then
			spawnNpc(instance, field.reward, side.npc.partner, spot.rewardPartner)
		end
	end

	local function freeUnit(instance: Instance, state: State, characterId: number, fieldId: number)
		local unit = romeoJuliet.unitOf(side, fieldId)
		if unit == nil or state.unitsDone == true or state.unitOwner[unit] ~= characterId then
			return
		end
		state.unitOwner[unit] = nil
		logRun(instance, `unit {unit} freed by {characterId}`)
	end

	local signals: { [string]: (Instance, State, number, any, any, any) -> () } = {
		search = search,
		lab = enterLab,
		leaveLab = leaveLab,
		letter = function(instance, state, characterId)
			if instance.stage ~= stage.special or state.letter == true or not standsIn(instance, characterId, field.special) then
				return
			end
			state.letter = true
			logRun(instance, `letter given by {characterId}`)
		end,
		files = function(instance, state, characterId)
			if instance.stage ~= stage.special or state.filesDone == true or not standsIn(instance, characterId, field.special) then
				return
			end
			logRun(instance, `Experiment Files given by {characterId}`)
			instance:clearStage()
		end,
		yulete = resolveOffice,
		switch = findSwitch,
		unit = takeUnit,
		box = passBox,
		toCenter = function(instance, state, characterId)
			if state.unitsDone == true and standsInUnit(instance, characterId) then
				instance:warp(characterId, field.entrance)
			end
		end,
		lab7 = function(instance, state, characterId)
			if state.unitsDone == true and standsIn(instance, characterId, field.entrance) then
				instance:warp(characterId, field.center, 0)
			end
		end,
		boss = summonBoss,
		traces = function(instance, state, characterId)
			if instance.stage ~= stage.center or state.bossDown ~= true or state.tracesOpened == true then
				return
			end
			if not standsIn(instance, characterId, field.center) then
				return
			end
			state.tracesOpened = true
			logRun(instance, `Traces of Yulete opened by {characterId}`)
			instance:warpAll(field.traces)
		end,
		reward = function(instance, state, characterId)
			if instance.stage == stage.traces and standsIn(instance, characterId, field.traces) then
				instance:warp(characterId, field.reward, 0)
			end
		end,
		marble = function(instance, state, characterId)
			if state.outcome == "lost" or state.marbles[characterId] == true then
				return
			end
			if standsIn(instance, characterId, field.reward) then
				state.marbles[characterId] = true
				logRun(instance, `marble paid to {characterId}`)
			end
		end,
	}

	return {
		fields = {
			field.lab,
			field.tunnel,
			field.beakers,
			field.special,
			field.darkLab1,
			field.darkLab2,
			field.office,
			field.hub,
			field.unit1,
			field.unit2,
			field.unit3,
			field.unit4,
			field.entrance,
			field.center,
			field.traces,
			field.reward,
		},
		returnField = field.exit,
		showClock = true,
		-- The spots and unit boxes act on the server's position of the user, not the point a CP 244 claims
		strictPortals = true,
		stages = {
			{ field = field.lab, clear = { kind = "script" }, exit = { portal = "pt00", to = field.tunnel } },
			{ field = field.tunnel, exp = rules.tunnelExp, clear = { kind = "kill" }, exit = { portal = "pt00", to = field.beakers } },
			{ field = field.beakers, exp = rules.stageExp, clear = { kind = "script" }, exit = { portal = "pt00", to = field.special } },
			{ field = field.special, clear = { kind = "script" }, exit = { portal = "pt00", to = field.office } },
			{ field = field.office, exp = rules.stageExp, clear = { kind = "script" }, exit = { portal = "out00", to = field.hub } },
			{ field = field.hub, clear = { kind = "script" } },
			{ field = field.center, clear = { kind = "script" } },
			{ field = field.traces, reward = true, timeLimit = rules.rewardSeconds },
		},
		onStart = function(instance: Instance)
			stateOf(instance)
		end,
		onEnter = function(instance: Instance, user: User, fieldId: number)
			local state = stateOf(instance)
			if user.fieldId ~= fieldId then
				return
			end
			state.levels[user.id] = user.level
			for lab = 1, 2 do
				if fieldId == labField(lab) and state.door[lab] == true then
					setReactor(instance, fieldId, romeoJuliet.reactorName(side, `3{lab}_out`), 1)
				end
			end
			local text = romeoJuliet.stageNotice(side, fieldId)
			if text ~= nil then
				user:weatherNotice(text, side.notice, rules.noticeMs)
			end
			if fieldId == field.reward then
				spawnRewardNpcs(instance, state)
			end
		end,
		onLeave = function(instance: Instance, characterId: number, fieldId: number)
			freeUnit(instance, stateOf(instance), characterId, fieldId)
		end,
		onStageEnter = function(instance: Instance, user: User, stageIndex: number)
			local state = stateOf(instance)
			if stageIndex == stage.office and state.office ~= true and state.officeYulete == nil then
				state.officeYulete = spawnNpc(instance, field.office, side.npc.yuleteMad, spot.officeYulete)
			elseif stageIndex == stage.center and state.boss == nil and state.centerYulete == nil then
				state.centerYulete = spawnNpc(instance, field.center, side.npc.yuleteMad, spot.centerYulete)
			elseif stageIndex == stage.traces then
				local yulete = if state.outcome == "angrySave" then side.npc.yuleteWise else side.npc.yuleteDead
				spawnNpc(instance, field.traces, yulete, spot.tracesYulete)
			end
		end,
		onStageClear = function(instance: Instance, stageIndex: number)
			local state = stateOf(instance)
			if stageIndex == stage.lab then
				setReactor(instance, field.lab, "d00", 1)
			elseif stageIndex == stage.beakers then
				setReactor(instance, field.beakers, romeoJuliet.reactorName(side, "2_door"), rules.beakers)
			elseif stageIndex == stage.special then
				state.filesDone = true
				setReactor(instance, field.special, romeoJuliet.reactorName(side, "3_out3"), 1)
				instance:gainPartyExp(rules.stageExp)
			elseif stageIndex == stage.office then
				state.officeDone = true
				state.office = true
				removeNpc(instance, field.office, state.officeYulete)
				state.officeYulete = nil
				setReactor(instance, field.office, romeoJuliet.reactorName(side, "6_out"), 1)
			elseif stageIndex == stage.units then
				state.unitsDone = true
				instance:gainPartyExp(rules.stageExp)
				for unit = 1, rules.units do
					local unitField = romeoJuliet.unitField(side, unit)
					if instance:field(unitField) ~= nil then
						instance:fieldEffect(unitField, "screen", kClearScreen)
						instance:fieldEffect(unitField, "sound", kClearSound)
					end
				end
				instance:warpAll(field.entrance)
			elseif stageIndex == stage.center then
				endBoss(instance, state)
			end
		end,
		onSignal = function(instance: Instance, name: string, characterId: number, a: any, b: any, c: any)
			if characterId <= 0 then
				return
			end
			local handler = signals[name]
			if handler == nil then
				logRun(instance, `ignored signal {name} from {characterId}`)
				return
			end
			handler(instance, stateOf(instance), characterId, a, b, c)
		end,
		onReactorHit = function(instance: Instance, templateId: number, name: string, fieldId: number, characterId: number, reactorState: number, x: number, y: number)
			if fieldId == field.beakers and templateId == romeoJuliet.reactor.beaker and reactorState == rules.beakerFull then
				fillBeaker(instance, stateOf(instance), name)
			end
		end,
		onReactorDestroy = function(instance: Instance, templateId: number, name: string, fieldId: number, characterId: number, x: number, y: number)
			local state = stateOf(instance)
			if fieldId == field.special then
				if name == romeoJuliet.reactorName(side, "3_out1") then
					openDoor(instance, state, 1)
				elseif name == romeoJuliet.reactorName(side, "3_out2") then
					openDoor(instance, state, 2)
				end
			elseif fieldId == field.darkLab1 or fieldId == field.darkLab2 then
				dropFromBox(instance, templateId, fieldId, x, y)
			end
		end,
		onTimer = function(instance: Instance, name: string)
			local state = stateOf(instance)
			if name == "door1" then
				closeDoor(instance, state, 1)
			elseif name == "door2" then
				closeDoor(instance, state, 2)
			end
		end,
		onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number)
			if fieldId ~= field.center then
				return
			end
			local state = stateOf(instance)
			if templateId == side.mob.lover then
				if state.bossDown == true or state.lost == true then
					return
				end
				state.lost = true
				fieldNotice(instance, field.center, `{side.protectedName} has fallen... {side.helperName}'s heart breaks.`)
				logRun(instance, `{side.protectedName} died`)
			elseif templateId == state.boss then
				if state.failed == true or state.bossDown == true then
					return
				end
				logRun(instance, `boss {templateId} defeated by {killerId}`)
				instance:clearStage()
			end
		end,
		onFail = function(instance: Instance, reason: string)
			local state = stateOf(instance)
			state.failed = true
			instance:cancelTimer("door1")
			instance:cancelTimer("door2")
			logRun(instance, `failed ({reason}) at stage {instance.stage}`)
		end,
	}
end
