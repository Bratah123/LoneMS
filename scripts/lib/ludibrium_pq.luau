--!strict
-- Dimensional Schism party quest (PQuest.img 1202, ludibrium_pq): the fields, mobs, rules and lines its scripts share
local ludibriumPq = {}

ludibriumPq.event = "ludibrium_pq"
ludibriumPq.pquest = 1202

ludibriumPq.field = {
	guestHouse = 910002000,
	exit = 922010000,
	ratz = 922010100,
	doors = 922010400,
	room1 = 922010401,
	room5 = 922010405,
	boxes = 922010600,
	rombad = 922010700,
	quiz = 922010800,
	alishar = 922010900,
	bonus = 922011000,
	arturo = 922011100,
}

ludibriumPq.rooms = { 922010401, 922010402, 922010403, 922010404, 922010405 }

ludibriumPq.stage = {
	ratz = 1,
	doors = 2,
	boxes = 3,
	rombad = 4,
	quiz = 5,
	alishar = 6,
	bonus = 7,
}

ludibriumPq.npc = {
	redSign = 2040034,
	arturo = 2040035,
	violetBalloon = 2040044,
	pinkBalloon = 2040045,
	anderson = 2040047,
}

ludibriumPq.mob = {
	alishar = 9300012,
}

ludibriumPq.reactor = {
	bonusBox = 2202004,
}

ludibriumPq.item = {
	brokenGlasses = 1022073,
}

ludibriumPq.rules = {
	stageExpPercent = 2,
	alisharExpPercent = 5,
	partyPoints = 100,
	bonusSeconds = 60,
	-- QuestInfo 1202 "Final Reward": the Broken Glasses, once, after this many clears
	glassesClears = 35,
	-- One quiz check per run in this many seconds, so a held talk key cannot flood the wrong-answer effect
	answerCooldownSeconds = 3,
	maxQuizDigits = 3,
}

-- QuestEx 1202: cmp counts the clears (engine clearRecord), have marks the glasses given
ludibriumPq.record = { clears = "cmp", have = "have" }

-- 922010900's floor is y 184 from x -310 to 1210; Alishar waits on the right
ludibriumPq.alisharSpot = { x = 900, y = 184 }

-- 922010600: 10 rows (0 bottom) of 3 boxes, portal pt<row><col> on each, glow obj an<row><col> over it.
-- The Map.wz lookup portals np0<row> name where the right box leads: pt<row+1>0, and success above row 9
ludibriumPq.boxRows = 10
ludibriumPq.boxCols = 3
ludibriumPq.boxFailPortal = "st00"
ludibriumPq.boxTopPortal = "success"

-- The portal the right box of a row leads to
function ludibriumPq.boxNext(row: number): string
	if row >= ludibriumPq.boxRows - 1 then
		return ludibriumPq.boxTopPortal
	end
	return `pt{row + 1}0`
end

-- Row and column of a pt<row><col> box portal, nil for any other name
function ludibriumPq.parseBox(name: string): (number?, number?)
	local row, col = string.match(name, "^pt(%d)(%d)$")
	if row == nil or col == nil then
		return nil, nil
	end
	local r = tonumber(row) :: number
	local c = tonumber(col) :: number
	if r >= ludibriumPq.boxRows or c >= ludibriumPq.boxCols then
		return nil, nil
	end
	return r, c
end

-- One right column per row, rolled at the run's start; index row + 1
function ludibriumPq.rollBoxAnswers(): { number }
	local answers: { number } = {}
	for row = 1, ludibriumPq.boxRows do
		answers[row] = math.random(0, ludibriumPq.boxCols - 1)
	end
	return answers
end

-- Row 0 is open from the floor; a higher row once the row below it glows. lit is indexed row + 1
function ludibriumPq.rowReachable(lit: any, row: number): boolean
	return row == 0 or (type(lit) == "table" and lit[row] == true)
end

-- The 30 box portals of 922010600 (party2_rp): a right box lifts the user one row and tells the event,
-- a wrong one drops the user to the bottom
function ludibriumPq.takeBox(user: User, portal: Portal)
	local run = user.partyQuest
	if run == nil or user.fieldId ~= ludibriumPq.field.boxes or run.stage ~= ludibriumPq.stage.boxes then
		return
	end
	local answers = run.state.boxAnswer
	if type(answers) ~= "table" then
		return
	end
	local row, col = ludibriumPq.parseBox(portal.name)
	if row == nil or col == nil then
		return
	end
	-- A row is reached only through the lit box below it; the strict portal check alone reaches two rows up
	if not ludibriumPq.rowReachable(run.state.lit, row) then
		return
	end
	if answers[row + 1] ~= col then
		user:teleport(ludibriumPq.boxFailPortal)
		user:staticScreenMessage("That was not the right box.")
		return
	end
	user:teleport(ludibriumPq.boxNext(row))
	run:signal("box", row, col)
end

-- 922010800: Map.wz areas 0-8 sit on the digit boxes 1-9 (area n is digit n + 1, there is no 0 box)
function ludibriumPq.areaDigit(name: string): number?
	local area = tonumber(name)
	if area == nil or area < 0 or area > 8 or area % 1 ~= 0 then
		return nil
	end
	return area + 1
end

local function shuffledDigits(count: number): { number }
	local pool = { 1, 2, 3, 4, 5, 6, 7, 8, 9 }
	for index = #pool, 2, -1 do
		local other = math.random(1, index)
		pool[index], pool[other] = pool[other], pool[index]
	end
	return table.move(pool, 1, count, 1, {})
end

-- One equation whose result is answer: a + b, a - b or a x b + c
local function equationFor(answer: number): string
	local forms: { string } = {}
	if answer >= 2 then
		local a = math.random(1, answer - 1)
		table.insert(forms, `{a} + {answer - a}`)
	end
	local subtrahend = math.random(1, 99)
	table.insert(forms, `{answer + subtrahend} - {subtrahend}`)
	local factor = math.random(2, 9)
	local quotient = answer // factor
	if quotient >= 1 then
		table.insert(forms, `{quotient} x {factor} + {answer - quotient * factor}`)
	end
	return forms[math.random(1, #forms)]
end

-- A problem whose answer has digits distinct digits 1-9; the order the party stands in does not matter
function ludibriumPq.makeQuiz(digits: number): { text: string, digits: { number }, answer: number }
	local count = math.clamp(digits, 1, ludibriumPq.rules.maxQuizDigits)
	local picked = shuffledDigits(count)
	local answer = 0
	for _, digit in picked do
		answer = answer * 10 + digit
	end
	local plural = if count == 1 then "1 digit" else `{count} different digits`
	local text =
		`{equationFor(answer)} = ?  The answer has {plural}. Stand one person on each digit's box, then tell me. The order does not matter.`
	return { text = text, digits = picked, answer = answer }
end

type LootEntry = { item: number?, count: number?, meso: { min: number, max: number }?, weight: number }

-- Bonus box 2202004: one roll per broken box. No v162 table exists; the reactor's info names consumables
ludibriumPq.bonusLoot = {
	{ item = 2000002, count = 5, weight = 30 },
	{ item = 2000003, count = 5, weight = 30 },
	{ item = 2000006, count = 5, weight = 15 },
	{ item = 2000004, count = 2, weight = 10 },
	{ meso = { min = 500, max = 2000 }, weight = 15 },
} :: { LootEntry }

function ludibriumPq.rollBonusLoot(): { item: number?, count: number?, meso: number? }
	local total = 0
	for _, entry in ludibriumPq.bonusLoot do
		total += entry.weight
	end
	local roll = math.random(1, total)
	for _, entry in ludibriumPq.bonusLoot do
		roll -= entry.weight
		if roll <= 0 then
			if entry.meso ~= nil then
				return { meso = math.random(entry.meso.min, entry.meso.max) }
			end
			return { item = entry.item, count = entry.count }
		end
	end
	return {}
end

-- The LP 186 FloatNotice art: index 27, LudibriumPQ by the v176 enum
ludibriumPq.notice = { type = 27, ms = 7000, quizMs = 15000 }

-- QuestInfo 1202: the objective of each stage, by field
ludibriumPq.stageNotice = {
	[922010100] = "Eliminate all Ratz and Black Ratz.",
	[922010400] = "Eliminate all monsters behind the five doors.",
	[922010600] = "Find the right box in each row and press up on it to reach the top.",
	[922010700] = "Eliminate Rombad.",
	[922010800] = "Ask the Blue Balloon for a problem and solve it.",
	[922010900] = "Eliminate Alishar, the gatekeeper.",
	[922011000] = "Break the boxes for a bonus before time runs out!",
}
ludibriumPq.roomClearLine = "This room is clear."
ludibriumPq.alisharLine = "Alishar, the gatekeeper, appears! Head right."
ludibriumPq.alisharDownLine = "Alishar is defeated! Talk to the Violet Balloon."

function ludibriumPq.roomLine(remaining: number): string
	if remaining <= 0 then
		return ludibriumPq.roomClearLine
	end
	if remaining == 1 then
		return "1 monster remains in this room."
	end
	return `{remaining} monsters remain in this room.`
end

function ludibriumPq.isRoom(fieldId: number): boolean
	return fieldId >= ludibriumPq.field.room1 and fieldId <= ludibriumPq.field.room5
end

-- Sgt. Anderson's way out of a stage: this member leaves for the exit room, the party goes on
function ludibriumPq.askGiveUp(speaker: Npc, user: User)
	if speaker:askYesNo("Please don't tell me you're giving up already. Do you want to leave the Dimensional Crack?") then
		user:warp(ludibriumPq.field.exit)
	end
end

return ludibriumPq
