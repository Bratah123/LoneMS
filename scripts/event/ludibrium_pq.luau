--!strict
-- Dimensional Schism party quest (PQuest.img 1202): the six QuestInfo steps, the bonus room and the way out
local ludibriumPq = require("lib/ludibrium_pq")

local field = ludibriumPq.field
local stage = ludibriumPq.stage
local rules = ludibriumPq.rules
local notice = ludibriumPq.notice

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] {ludibriumPq.event}: {text}`)
end

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.ready ~= true then
		state.ready = true
		state.rooms = {}
		state.roomsCleared = 0
		state.lit = {}
		state.quiz = nil
		state.lastAnswerAt = 0
		state.alisharSpawned = false
		state.alisharDown = false
		state.bonus = false
		state.failed = false
	end
	if type(state.boxAnswer) ~= "table" then
		local answers = ludibriumPq.rollBoxAnswers()
		state.boxAnswer = answers
		logRun(instance, `box answers {table.concat(answers, " ")}`)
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

local function fieldNotice(instance: Instance, fieldId: number, text: string, ms: number)
	local copy = instance:field(fieldId)
	if copy ~= nil then
		copy:weatherNotice(text, notice.type, ms)
	end
end

local function countRoom(instance: Instance, state: { [string]: any }, fieldId: number)
	if state.rooms[fieldId] == true or instance:mobCount(fieldId) > 0 then
		return
	end
	state.rooms[fieldId] = true
	state.roomsCleared += 1
	local line = `Rooms cleared {state.roomsCleared} / {#ludibriumPq.rooms}`
	instance:staticScreenMessage(0, line)
	fieldNotice(instance, fieldId, ludibriumPq.roomClearLine, notice.ms)
	logRun(instance, `room {fieldId} cleared ({state.roomsCleared} / {#ludibriumPq.rooms})`)
	if state.roomsCleared >= #ludibriumPq.rooms and instance.stage == stage.doors then
		instance:clearStage()
	end
end

local function lightBox(instance: Instance, state: { [string]: any }, characterId: number, row: any, col: any)
	if instance.stage ~= stage.boxes or type(row) ~= "number" or type(col) ~= "number" then
		return
	end
	if row < 0 or row >= ludibriumPq.boxRows or state.boxAnswer[row + 1] ~= col then
		return
	end
	if not standsIn(instance, characterId, field.boxes) then
		return
	end
	if state.lit[row + 1] == true or not ludibriumPq.rowReachable(state.lit, row) then
		return
	end
	state.lit[row + 1] = true
	instance:setObjectState(field.boxes, `an{row}{col}`, 0)
	logRun(instance, `box {row} {col} lit by {characterId}`)
	if row == ludibriumPq.boxRows - 1 then
		instance:clearStage()
	end
end

local function rollQuiz(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= stage.quiz or state.failed == true or state.quizDone == true then
		return
	end
	if not standsIn(instance, characterId, field.quiz) then
		return
	end
	local quiz = ludibriumPq.makeQuiz(livingUsers(instance, field.quiz))
	state.quiz = quiz
	fieldNotice(instance, field.quiz, quiz.text, notice.quizMs)
	logRun(instance, `quiz for {characterId}: {quiz.text} (answer {quiz.answer})`)
end

local function checkAnswer(instance: Instance, state: { [string]: any }, characterId: number)
	local quiz = state.quiz
	if instance.stage ~= stage.quiz or type(quiz) ~= "table" or state.failed == true or state.quizDone == true then
		return
	end
	if not standsIn(instance, characterId, field.quiz) then
		return
	end
	local now = os.time()
	if now - (state.lastAnswerAt or 0) < rules.answerCooldownSeconds then
		return
	end
	state.lastAnswerAt = now
	local copy = instance:field(field.quiz)
	if copy == nil then
		return
	end
	local standing: { [number]: boolean } = {}
	local occupied = 0
	for name in copy:areaUsers() do
		local digit = ludibriumPq.areaDigit(name)
		if digit ~= nil and standing[digit] ~= true then
			standing[digit] = true
			occupied += 1
		end
	end
	local correct = occupied == #quiz.digits
	for _, digit in quiz.digits do
		correct = correct and standing[digit] == true
	end
	local held: { string } = {}
	for digit = 1, 9 do
		if standing[digit] == true then
			table.insert(held, tostring(digit))
		end
	end
	logRun(instance, `answer by {characterId}: boxes [{table.concat(held, " ")}] for {quiz.answer}, {if correct then "right" else "wrong"}`)
	if correct then
		instance:clearStage()
		return
	end
	instance:fieldEffect(field.quiz, "screen", "quest/party/wrong_kor")
	instance:fieldEffect(field.quiz, "sound", "Party1/Failed")
end

local function spawnAlishar(instance: Instance, state: { [string]: any })
	if state.alisharSpawned == true then
		return
	end
	state.alisharSpawned = true
	local spot = ludibriumPq.alisharSpot
	local spawned = instance:spawnMobs(field.alishar, ludibriumPq.mob.alishar, spot.x, spot.y)
	if #spawned == 0 then
		logRun(instance, "Alishar was refused a spawn")
		instance:fail("alishar")
		return
	end
	fieldNotice(instance, field.alishar, ludibriumPq.alisharLine, notice.ms)
	logRun(instance, "Alishar spawned")
end

-- The clear's side effects run here so a !pq clear takes the same path as the kill
local function endAlishar(instance: Instance, state: { [string]: any })
	state.alisharDown = true
	instance:removeMobs(field.alishar)
	instance:setReturnField(field.arturo)
	fieldNotice(instance, field.alishar, ludibriumPq.alisharDownLine, notice.ms)
end

local function goToBonus(instance: Instance, state: { [string]: any }, characterId: number)
	if instance.stage ~= stage.alishar or state.alisharDown ~= true or state.bonus == true then
		return
	end
	if not standsIn(instance, characterId, field.alishar) then
		return
	end
	state.bonus = true
	logRun(instance, `bonus room opened by {characterId}`)
	instance:warp(characterId, field.bonus)
end

local function dropBonusLoot(instance: Instance, x: number, y: number)
	local copy = instance:field(field.bonus)
	if copy == nil then
		return
	end
	local loot = ludibriumPq.rollBonusLoot()
	if loot.meso ~= nil then
		copy:dropMesoAt(loot.meso, x, y)
	elseif loot.item ~= nil then
		copy:dropItemAt(loot.item, x, y, loot.count)
	end
end

return {
	fields = {
		field.ratz,
		field.doors,
		922010401,
		922010402,
		922010403,
		922010404,
		922010405,
		field.boxes,
		field.rombad,
		field.quiz,
		field.alishar,
		field.bonus,
	},
	returnField = field.exit,
	showClock = true,
	-- The box portals act on the server's position of the user, not the point a CP 244 claims
	strictPortals = true,
	partyQuest = {
		pquest = ludibriumPq.pquest,
		pqEntry = ludibriumPq.event,
		entryFields = { field.guestHouse },
		leaderOnly = true,
		closeBelowMin = false,
		pullParty = true,
		leaderLeave = "continue",
		mobScaling = "party",
		clearRecord = ludibriumPq.pquest,
		partyPoints = rules.partyPoints,
	},
	stages = {
		{
			field = field.ratz,
			expPercent = rules.stageExpPercent,
			clear = { kind = "kill" },
			gateObjs = { "gate" },
			exit = { portal = "next00", to = field.doors },
		},
		{
			field = field.doors,
			expPercent = rules.stageExpPercent,
			clear = { kind = "script" },
			gateObjs = { "gate" },
			exit = { portal = "next00", to = field.boxes },
		},
		{
			field = field.boxes,
			expPercent = rules.stageExpPercent,
			clear = { kind = "script" },
			exit = { portal = "next00", to = field.rombad },
		},
		{
			field = field.rombad,
			expPercent = rules.stageExpPercent,
			clear = { kind = "kill" },
			gateObjs = { "gate" },
			exit = { portal = "next00", to = field.quiz },
		},
		{
			field = field.quiz,
			expPercent = rules.stageExpPercent,
			clear = { kind = "script" },
			gateObjs = { "gate" },
			exit = { portal = "next00", to = field.alishar },
		},
		{ field = field.alishar, expPercent = rules.alisharExpPercent, clear = { kind = "script" } },
		{ field = field.bonus, reward = true, timeLimit = rules.bonusSeconds },
	},
	onStart = function(instance: Instance)
		stateOf(instance)
	end,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		stateOf(instance)
		if user.fieldId ~= fieldId then
			return
		end
		local text = ludibriumPq.stageNotice[fieldId]
		if ludibriumPq.isRoom(fieldId) then
			text = ludibriumPq.roomLine(instance:mobCount(fieldId))
		end
		if text ~= nil then
			user:weatherNotice(text, notice.type, notice.ms)
		end
	end,
	onStageEnter = function(instance: Instance, user: User, stageIndex: number)
		local state = stateOf(instance)
		if stageIndex == stage.alishar then
			spawnAlishar(instance, state)
		end
	end,
	onStageClear = function(instance: Instance, stageIndex: number)
		local state = stateOf(instance)
		if stageIndex == stage.quiz then
			state.quiz = nil
			state.quizDone = true
		elseif stageIndex == stage.alishar then
			endAlishar(instance, state)
		end
	end,
	onSignal = function(instance: Instance, name: string, characterId: number, row: any, col: any)
		if characterId <= 0 then
			return
		end
		local state = stateOf(instance)
		if name == "box" then
			lightBox(instance, state, characterId, row, col)
		elseif name == "quiz" then
			rollQuiz(instance, state, characterId)
		elseif name == "answer" then
			checkAnswer(instance, state, characterId)
		elseif name == "bonus" then
			goToBonus(instance, state, characterId)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number)
		local state = stateOf(instance)
		if ludibriumPq.isRoom(fieldId) then
			countRoom(instance, state, fieldId)
		elseif fieldId == field.alishar and templateId == ludibriumPq.mob.alishar then
			if state.failed == true or state.alisharDown == true then
				return
			end
			logRun(instance, `Alishar defeated by {killerId}`)
			instance:clearStage()
		end
	end,
	onReactorDestroy = function(instance: Instance, templateId: number, name: string, fieldId: number, characterId: number, x: number, y: number)
		if fieldId == field.bonus and templateId == ludibriumPq.reactor.bonusBox then
			dropBonusLoot(instance, x, y)
		end
	end,
	onFail = function(instance: Instance, reason: string)
		local state = stateOf(instance)
		state.failed = true
		logRun(instance, `failed ({reason}) at stage {instance.stage}, {state.roomsCleared} rooms`)
	end,
}
