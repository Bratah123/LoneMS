--!strict
-- Romeo and Juliet party quest (PQuest.img 1205): both sides' fields, NPCs, mobs, items, rolls and lines
local partyQuest = require("lib/party_quest")

local romeoJuliet = {}

romeoJuliet.pquest = 1205
romeoJuliet.pqEntry = "romeo_juliet"

romeoJuliet.guestHouse = {
	beginner = 910002000,
	intermediate = 910002010,
}

romeoJuliet.stage = {
	lab = 1,
	tunnel = 2,
	beakers = 3,
	special = 4,
	office = 5,
	units = 6,
	center = 7,
	traces = 8,
}

-- Every run field is the side's base id plus one of these
local kFieldOffset = {
	lab = 0,
	tunnel = 1,
	beakers = 100,
	special = 200,
	darkLab1 = 201,
	darkLab2 = 202,
	office = 203,
	hub = 300,
	unit1 = 301,
	unit2 = 302,
	unit3 = 303,
	unit4 = 304,
	entrance = 400,
	center = 401,
	traces = 500,
	reward = 600,
	exit = 700,
}
local kLastFieldOffset = kFieldOffset.exit

romeoJuliet.item = {
	romeoLetter = 4001130,
	julietLetter = 4001131,
	liquid = 4001132,
	cardKey = 4001133,
	alcadnoFiles = 4001134,
	zenumistFiles = 4001135,
	zenumistMarble = 4001159,
	alcadnoMarble = 4001160,
	romeoPendant = 1122116,
	julietPendant = 1122117,
	symbol = 1122118,
}

-- Stripped from a member on every exit; the marbles are the reward and stay
romeoJuliet.runItems = {
	romeoJuliet.item.romeoLetter,
	romeoJuliet.item.julietLetter,
	romeoJuliet.item.liquid,
	romeoJuliet.item.cardKey,
	romeoJuliet.item.alcadnoFiles,
	romeoJuliet.item.zenumistFiles,
}

romeoJuliet.npc = {
	julietStart = 2112003,
	romeoStart = 2112004,
	juliet = 2112005,
	romeo = 2112006,
}

romeoJuliet.reactor = {
	beaker = 2618000,
	zenumistFilesBox = 2612001,
	alcadnoFilesBox = 2612002,
	junkBox = 2612003,
}

romeoJuliet.mob = {
	ironMutae = 9300143,
	mithrilMutae = 9300144,
}

export type Point = { x: number, y: number }

export type Side = {
	key: string,
	event: string,
	base: number,
	prefix: string,
	helperName: string,
	protectedName: string,
	notice: number,
	field: { [string]: number },
	npc: {
		entry: number,
		helper: number,
		partner: number,
		look: number,
		yuleteMad: number,
		yuleteDead: number,
		yuleteWise: number,
	},
	mob: { lover: number, boss: number, angryBoss: number },
	item: { letter: number, marble: number, pendant: number },
	loverSpot: Point,
}

local function fieldsFrom(base: number): { [string]: number }
	local fields: { [string]: number } = {}
	for name, offset in kFieldOffset do
		fields[name] = base + offset
	end
	return fields
end

romeoJuliet.sides = {
	romeo = {
		key = "romeo",
		event = "romeo_juliet_romeo",
		base = 926100000,
		prefix = "rnj",
		helperName = "Romeo",
		protectedName = "Juliet",
		-- UI/UIWindow.img/FloatNotice/30, RomeoNPC by the v176 enum
		notice = 30,
		field = fieldsFrom(926100000),
		npc = {
			entry = 2112004,
			helper = 2112006,
			partner = 2112005,
			look = 2112007,
			yuleteMad = 2112000,
			yuleteDead = 2112001,
			yuleteWise = 2112002,
		},
		mob = { lover = 9300137, boss = 9300139, angryBoss = 9300140 },
		item = {
			letter = romeoJuliet.item.julietLetter,
			marble = romeoJuliet.item.zenumistMarble,
			pendant = romeoJuliet.item.romeoPendant,
		},
		-- Juliet 9300137's Map.wz spot in 926100401
		loverSpot = { x = -414, y = -116 },
	},
	juliet = {
		key = "juliet",
		event = "romeo_juliet_juliet",
		base = 926110000,
		prefix = "jnr",
		helperName = "Juliet",
		protectedName = "Romeo",
		-- UI/UIWindow.img/FloatNotice/31, JulietNPC by the v176 enum
		notice = 31,
		field = fieldsFrom(926110000),
		npc = {
			entry = 2112003,
			helper = 2112005,
			partner = 2112006,
			look = 2112013,
			yuleteMad = 2112010,
			yuleteDead = 2112011,
			yuleteWise = 2112012,
		},
		mob = { lover = 9300138, boss = 9300151, angryBoss = 9300152 },
		item = {
			letter = romeoJuliet.item.romeoLetter,
			marble = romeoJuliet.item.alcadnoMarble,
			pendant = romeoJuliet.item.julietPendant,
		},
		-- Romeo 9300138's Map.wz spot in 926110401
		loverSpot = { x = -412, y = -126 },
	},
} :: { [string]: Side }

romeoJuliet.rules = {
	partyPoints = 100,
	tunnelExp = 10000,
	stageExp = 20000,
	rewardSeconds = 300,
	doorSeconds = 15,
	beakers = 3,
	-- The beaker's last state (2618000 state 7, full): the leak timer stops there
	beakerFull = 7,
	labSpots = 26,
	officeSpots = 5,
	spotExp = 500,
	spotMeso = 500,
	units = 4,
	unitRows = 5,
	unitColumns = 4,
	pendantPrice = 2,
	noticeMs = 7000,
}

-- Stage 1 spot weights for the spots that are neither the switch nor the letter
romeoJuliet.spotWeights = {
	{ kind = "nothing", weight = 40 },
	{ kind = "exp", weight = 30 },
	{ kind = "meso", weight = 30 },
}

-- Floor spots: Yulete and the boss on each side's footholds, the Mutae across the office floor
romeoJuliet.spot = {
	officeYulete = { x = -300, y = 243 },
	centerYulete = { x = 100, y = 150 },
	boss = { x = -38, y = 150 },
	tracesYulete = { x = -250, y = 150 },
	rewardHelper = { x = 0, y = 128 },
	rewardPartner = { x = 60, y = 128 },
	partnerOffset = 60,
	mutae = {
		{ x = -450, y = 243 },
		{ x = -200, y = 243 },
		{ x = -100, y = 243 },
		{ x = 150, y = 188 },
		{ x = 250, y = 188 },
		{ x = 350, y = 243 },
	},
}

-- 2612003's junk: one roll per box
romeoJuliet.junk = {
	{ item = 2000002, count = 5 },
	{ item = 2000006, count = 5 },
	{ meso = { min = 300, max = 1000 } },
}

-- The event's partyQuest table; both sides share PQuest 1205 and one daily count
function romeoJuliet.partyQuest(side: Side): { [string]: any }
	return {
		pquest = romeoJuliet.pquest,
		pqEntry = romeoJuliet.pqEntry,
		entryFields = { romeoJuliet.guestHouse.beginner, romeoJuliet.guestHouse.intermediate },
		items = romeoJuliet.runItems,
		leaderOnly = true,
		closeBelowMin = false,
		pullParty = true,
		leaderLeave = "continue",
		mobScaling = "party",
		clearRecord = romeoJuliet.pquest,
		partyPoints = romeoJuliet.rules.partyPoints,
	}
end

-- The side whose run owns the field, nil outside both runs
function romeoJuliet.sideOfField(fieldId: number): Side?
	for _, side in romeoJuliet.sides do
		local offset = fieldId - side.base
		if offset >= 0 and offset <= kLastFieldOffset then
			return side
		end
	end
	return nil
end

-- The run and side of a member standing in one of the side's fields
function romeoJuliet.runOf(user: User): (PartyQuest?, Side?)
	local run = user.partyQuest
	local side = romeoJuliet.sideOfField(user.fieldId)
	if run == nil or side == nil or run.name ~= side.event then
		return nil, nil
	end
	return run, side
end

-- Unit 1-4 of a Lab - Unit 101-104 field, nil for any other field
function romeoJuliet.unitOf(side: Side, fieldId: number): number?
	local unit = fieldId - side.field.hub
	if unit < 1 or unit > romeoJuliet.rules.units then
		return nil
	end
	return unit
end

function romeoJuliet.unitField(side: Side, unit: number): number
	return side.field.hub + unit
end

function romeoJuliet.reactorName(side: Side, suffix: string): string
	return side.prefix .. suffix
end

-- Spot n of a click<nn> portal, nil out of 1..count
function romeoJuliet.parseSpot(name: string, count: number): number?
	local digits = string.match(name, "^click(%d%d)$")
	if digits == nil then
		return nil
	end
	local spot = tonumber(digits) :: number
	if spot < 1 or spot > count then
		return nil
	end
	return spot
end

-- Row (0 bottom) and column of a unit box portal pt<row><col>
function romeoJuliet.parseBox(name: string): (number?, number?)
	local row, col = string.match(name, "^pt(%d)(%d)$")
	if row == nil or col == nil then
		return nil, nil
	end
	local r = tonumber(row) :: number
	local c = tonumber(col) :: number
	if r >= romeoJuliet.rules.unitRows or c >= romeoJuliet.rules.unitColumns then
		return nil, nil
	end
	return r, c
end

-- The Map.wz lookup portals name pt<row+1>0, but 5 rows end at success
function romeoJuliet.boxNext(row: number): string
	if row >= romeoJuliet.rules.unitRows - 1 then
		return "success"
	end
	return `pt{row + 1}0`
end

function romeoJuliet.rowReachable(lit: any, row: number): boolean
	return row == 0 or (type(lit) == "table" and lit[row] == true)
end

local function shuffled(values: { number }): { number }
	local out = table.clone(values)
	for index = #out, 2, -1 do
		local other = math.random(1, index)
		out[index], out[other] = out[other], out[index]
	end
	return out
end

-- Stage 1: one switch, one letter, the rest by spotWeights; index spot n
function romeoJuliet.rollLabSpots(): { string }
	local count = romeoJuliet.rules.labSpots
	local order = {}
	for spot = 1, count do
		order[spot] = spot
	end
	order = shuffled(order)
	local total = 0
	for _, entry in romeoJuliet.spotWeights do
		total += entry.weight
	end
	local spots: { string } = {}
	for spot = 1, count do
		local roll = math.random(1, total)
		for _, entry in romeoJuliet.spotWeights do
			roll -= entry.weight
			if roll <= 0 then
				spots[spot] = entry.kind
				break
			end
		end
	end
	spots[order[1]] = "switch"
	spots[order[2]] = "letter"
	return spots
end

-- Stage 6: answers[unit][row + 1] is the right column; across the four units a row's answers are 0-3 once each
function romeoJuliet.rollUnitAnswers(): { { number } }
	local answers: { { number } } = {}
	for unit = 1, romeoJuliet.rules.units do
		answers[unit] = {}
	end
	for row = 1, romeoJuliet.rules.unitRows do
		local columns = shuffled({ 0, 1, 2, 3 })
		for unit = 1, romeoJuliet.rules.units do
			answers[unit][row] = columns[unit]
		end
	end
	return answers
end

function romeoJuliet.rollJunk(): { item: number?, count: number?, meso: number? }
	local entry = romeoJuliet.junk[math.random(1, #romeoJuliet.junk)]
	if entry.meso ~= nil then
		return { meso = math.random(entry.meso.min, entry.meso.max) }
	end
	return { item = entry.item, count = entry.count }
end

-- Hidden Street's tiers: 105,000 for the save, 140,000 for the Angry save, 90,000 without the lover
local kOutcomeShare = { save = 105, angrySave = 140, lost = 90 }
local kOutcomeBase = 105
local kBossExpBase = 179400
local kBossExpGrowth = 1.037
local kBossExpLevelMin = 70
local kBossExpLevelMax = 99

-- The wiki's 179,400 x 1.037^(level - 70) up to level 99, then the outcome's share of the save
function romeoJuliet.bossExp(level: number, outcome: string): number
	local steps = math.clamp(level, kBossExpLevelMin, kBossExpLevelMax) - kBossExpLevelMin
	local share = kOutcomeShare[outcome] or kOutcomeShare.lost
	return math.floor(kBossExpBase * kBossExpGrowth ^ steps * share / kOutcomeBase)
end

-- QuestInfo 1205: the objective shown on entering each field
function romeoJuliet.stageNotice(side: Side, fieldId: number): string?
	local field = side.field
	local helper = side.helperName
	local protected = side.protectedName
	if fieldId == field.lab then
		return "Find the strange switch in the laboratory. Press up wherever something shines."
	elseif fieldId == field.tunnel then
		return "Eliminate every monster in the tunnel."
	elseif fieldId == field.beakers then
		return "Fill the three cracked beakers with Suspicious Liquid before it leaks out."
	elseif fieldId == field.special then
		return `Open the dark labs with a Card Key and bring both Experiment Files to {helper}.`
	elseif fieldId == field.darkLab1 or fieldId == field.darkLab2 then
		return "Search the boxes for the Experiment Files. The door will not stay open for long."
	elseif fieldId == field.office then
		return "Find the strange switch among Yulete's books."
	elseif fieldId == field.hub then
		return "One member to each door. Find the right platform in each row and climb to the top."
	elseif romeoJuliet.unitOf(side, fieldId) ~= nil then
		return "Find the right platform in each row and climb to the top."
	elseif fieldId == field.entrance then
		return "The Center Lab lies ahead."
	elseif fieldId == field.center then
		return `Protect {protected}! Talk to Yulete when you are ready.`
	elseif fieldId == field.traces then
		return "Talk to Yulete."
	elseif fieldId == field.reward then
		return `Talk to {helper}.`
	end
	return nil
end

-- The speaker of the hidden spots, an Investigation Result NPC that is never spawned
local function spotSay(user: User, side: Side, text: string)
	user:speaker(side.npc.look):sayOk(text)
end

local kSpotLines = {
	switch = "You found a hidden switch! Something opened nearby.",
	letter = "You found a letter tucked between the books.",
	exp = "You found some notes on alchemy and learned a thing or two.",
	meso = "Someone hid a few mesos here.",
	nothing = "There is nothing here.",
}

-- party5_click: the 26 spots of the Mysterious Lab and the 5 of Yulete's Office
function romeoJuliet.searchSpot(user: User, portal: Portal)
	local run, side = romeoJuliet.runOf(user)
	if run == nil or side == nil then
		return
	end
	local state = run.state
	local fieldId = user.fieldId
	if fieldId == side.field.lab then
		local spot = romeoJuliet.parseSpot(portal.name, romeoJuliet.rules.labSpots)
		if spot == nil or run.stage ~= romeoJuliet.stage.lab or type(state.spots) ~= "table" then
			return
		end
		if type(state.searched) == "table" and state.searched[spot] == true then
			spotSay(user, side, "There is nothing more here.")
			return
		end
		local kind: string = state.spots[spot] or "nothing"
		run:signal("search", spot, portal.x, portal.y)
		spotSay(user, side, kSpotLines[kind] or kSpotLines.nothing)
	elseif fieldId == side.field.office then
		local spot = romeoJuliet.parseSpot(portal.name, romeoJuliet.rules.officeSpots)
		if spot == nil then
			return
		end
		if run.stage ~= romeoJuliet.stage.office or state.officeDone == true then
			spotSay(user, side, "There is nothing more here.")
			return
		end
		if state.office ~= true then
			spotSay(user, side, "Yulete is watching you.")
			return
		end
		if spot ~= state.officeSwitch then
			spotSay(user, side, "Just a pile of books.")
			return
		end
		run:signal("switch", spot)
		spotSay(user, side, kSpotLines.switch)
	end
end

-- rnj3_in0 / rnj3_in1: the Card Key doors of the Special Lab
function romeoJuliet.enterLab(user: User, lab: number)
	local run, side = romeoJuliet.runOf(user)
	if run == nil or side == nil or user.fieldId ~= side.field.special or run.stage ~= romeoJuliet.stage.special then
		return
	end
	run:signal("lab", lab)
end

-- rnj_201_0 / rnj_202: the dark labs' way out
function romeoJuliet.leaveLab(user: User, lab: number)
	local run, side = romeoJuliet.runOf(user)
	local labField = if side ~= nil then (if lab == 1 then side.field.darkLab1 else side.field.darkLab2) else 0
	if run == nil or side == nil or user.fieldId ~= labField then
		return
	end
	run:signal("leaveLab", lab)
end

-- rnj6_act (pt 9): walking past Yulete without the talk
function romeoJuliet.passYulete(user: User)
	local run, side = romeoJuliet.runOf(user)
	if run == nil or side == nil or user.fieldId ~= side.field.office or run.stage ~= romeoJuliet.stage.office then
		return
	end
	if run.state.office == true then
		return
	end
	run:signal("yulete", 0)
end

-- rnj4_r1-r4: one member per unit door
function romeoJuliet.takeUnit(user: User, unit: number)
	local run, side = romeoJuliet.runOf(user)
	if run == nil or side == nil or user.fieldId ~= side.field.hub or run.stage ~= romeoJuliet.stage.units then
		return
	end
	if run.state.unitsDone == true then
		return
	end
	run:signal("unit", unit)
end

-- rnj5_rp: the 20 boxes of a unit; a right box lifts the user a row, a wrong one drops them to the bottom
function romeoJuliet.takeBox(user: User, portal: Portal)
	local run, side = romeoJuliet.runOf(user)
	if run == nil or side == nil or run.stage ~= romeoJuliet.stage.units then
		return
	end
	local unit = romeoJuliet.unitOf(side, user.fieldId)
	local state = run.state
	if unit == nil or type(state.units) ~= "table" or state.unitsDone == true then
		return
	end
	local row, col = romeoJuliet.parseBox(portal.name)
	if row == nil or col == nil then
		return
	end
	local lit = if type(state.lit) == "table" then state.lit[unit] else nil
	-- A row is reached only through the lit box below it; the strict portal check alone reaches two rows down
	if not romeoJuliet.rowReachable(lit, row) then
		return
	end
	if state.units[unit][row + 1] ~= col then
		user:teleport("fail")
		user:staticScreenMessage("That platform gave way.")
		return
	end
	user:teleport(romeoJuliet.boxNext(row))
	run:signal("box", unit, row, col)
end

-- rnj_out300: a unit's top after the climb
function romeoJuliet.leaveUnit(user: User)
	local run, side = romeoJuliet.runOf(user)
	if run == nil or side == nil or romeoJuliet.unitOf(side, user.fieldId) == nil then
		return
	end
	if run.state.unitsDone ~= true then
		return
	end
	run:signal("toCenter")
end

-- rnj12_in: Entrance to Center Lab into Center Lab, from the units' clear on
function romeoJuliet.enterCenter(user: User)
	local run, side = romeoJuliet.runOf(user)
	if run == nil or side == nil or user.fieldId ~= side.field.entrance then
		return
	end
	if run.state.unitsDone ~= true then
		return
	end
	run:signal("lab7")
end

-- rnj_exit, both Exit rooms: to the Intermediate Guest House
function romeoJuliet.leaveExit(user: User)
	user:warp(romeoJuliet.guestHouse.intermediate)
	return
end

-- This member alone leaves for the side's Exit; the party goes on
function romeoJuliet.askLeave(npc: Npc, user: User, side: Side)
	if npc:askYesNo("Do you want to leave the party quest? Your party will go on without you.") then
		user:warp(side.field.exit)
		return
	end
end

local function exchangePendant(npc: Npc, user: User, side: Side)
	local marble = side.item.marble
	local pendant = side.item.pendant
	local price = romeoJuliet.rules.pendantPrice
	if user:itemCount(marble) < price then
		npc:sayOk(`Bring me #b{price} #t{marble}##k and I will give you #b#t{pendant}##k.`)
		return
	end
	if not npc:askYesNo(`Will you trade #b{price} #t{marble}##k for #b#t{pendant}##k?`) then
		return
	end
	if not user:exchange({ [marble] = -price, [pendant] = 1 }) then
		npc:sayOk("Make room in your Equip inventory first.")
		return
	end
	npc:sayOk(`Here is #t{pendant}#. May it keep you safe.`)
end

local function exchangeSymbol(npc: Npc, user: User)
	local item = romeoJuliet.item
	if not user:hasItem(item.romeoPendant) or not user:hasItem(item.julietPendant) then
		npc:sayOk(
			`Bring me both #b#t{item.romeoPendant}##k and #b#t{item.julietPendant}##k, not worn, and I will join them into #b#t{item.symbol}##k.`
		)
		return
	end
	if not npc:askYesNo(`Will you give #t{item.romeoPendant}# and #t{item.julietPendant}# for #b#t{item.symbol}##k?`) then
		return
	end
	if not user:exchange({ [item.romeoPendant] = -1, [item.julietPendant] = -1, [item.symbol] = 1 }) then
		npc:sayOk("Make room in your Equip inventory first.")
		return
	end
	npc:sayOk(`Here is #t{item.symbol}#. Our love will never fade.`)
end

local function explain(npc: Npc, user: User, side: Side)
	npc:sayNext(
		`Yulete has taken {side.protectedName} to his laboratory. A party of #bexactly 4 members of level 70 or above#k can go after them.`
	)
	npc:sayOk(
		`Search the lab for the switch, fill the beakers, open the dark labs for the Experiment Files, climb the units and defeat Frankenroid within 20 minutes. Each clear gives #b#t{side.item.marble}##k, and {romeoJuliet.rules.pendantPrice} of them buy #t{side.item.pendant}#. You may enter {user:partyQuestLimit(side.event)} times a day, on either side.`
	)
end

local function stageHint(npc: Npc, user: User, side: Side, run: PartyQuest)
	local stage = romeoJuliet.stage
	local hints = {
		[stage.lab] = "Something in this lab opens the way. Search everywhere that shines.",
		[stage.tunnel] = "Yulete's creations block the tunnel. Defeat them all.",
		[stage.beakers] = "Bring Suspicious Liquid from the Homunculus to the cracked beakers. They leak, so be quick.",
		[stage.special] = "A Card Key opens a dark lab, but only for a short while.",
		[stage.office] = "Yulete's office... Be careful.",
		[stage.units] = "Each of you takes one door. Only one platform in each row holds.",
		[stage.center] = `Please... protect {side.protectedName}.`,
	}
	local text = hints[run.stage] or "Please hurry."
	local choice = npc:askMenu(text, { "Continue", "Leave the party quest" })
	if choice == 1 then
		romeoJuliet.askLeave(npc, user, side)
	end
end

-- Romeo 2112004 / Juliet 2112003: the entry and the exchanges in a Guest House, hints inside the run
function romeoJuliet.talkEntry(npc: Npc, user: User, side: Side, greeting: string)
	local run, runSide = romeoJuliet.runOf(user)
	if run ~= nil and runSide ~= nil then
		stageHint(npc, user, runSide, run)
		return
	end
	if user.fieldId ~= romeoJuliet.guestHouse.beginner and user.fieldId ~= romeoJuliet.guestHouse.intermediate then
		npc:sayOk(greeting)
		return
	end
	local text = greeting
	local daily = partyQuest.dailyLine(user, side.event)
	if daily ~= "" then
		text ..= "\r\n" .. daily
	end
	local choice = npc:askMenu(text, {
		`Help {side.helperName} (enter)`,
		`#t{side.item.pendant}#`,
		`#t{romeoJuliet.item.symbol}#`,
		"About the party quest",
	})
	if choice == 0 then
		partyQuest.start(npc, user, side.event)
	elseif choice == 1 then
		exchangePendant(npc, user, side)
	elseif choice == 2 then
		exchangeSymbol(npc, user)
	elseif choice == 3 then
		explain(npc, user, side)
	end
end

local function helperInSpecialLab(npc: Npc, user: User, side: Side, run: PartyQuest)
	local state = run.state
	local files = { romeoJuliet.item.alcadnoFiles, romeoJuliet.item.zenumistFiles }
	if run.stage ~= romeoJuliet.stage.special or state.filesDone == true then
		npc:sayOk("Thank you. Hurry, Yulete's office is ahead.")
		return
	end
	if state.letter ~= true and user:hasItem(side.item.letter) then
		npc:sayNext(`This is from {side.protectedName}! #t{side.item.letter}#... I will keep it close.`)
		if user:exchange({ [side.item.letter] = -1 }) then
			run:signal("letter")
			npc:sayOk("It says Yulete was cast out by both Zenumist and Alcadno. Maybe he can still be reached...")
		end
		return
	end
	if user:hasItem(files[1]) and user:hasItem(files[2]) then
		if user:exchange({ [files[1]] = -1, [files[2]] = -1 }) then
			run:signal("files")
			npc:sayOk("Both Experiment Files! With these I can open the way to Yulete's office.")
		end
		return
	end
	npc:sayOk(
		`Yulete's records are in the dark labs: #b#t{files[1]}##k and #b#t{files[2]}##k. A Card Key from the Neo Huroid opens a lab door for a short while.`
	)
end

local function helperInCenter(npc: Npc, user: User, side: Side, run: PartyQuest)
	if run.stage ~= romeoJuliet.stage.center or run.state.bossDown ~= true then
		npc:sayOk(`Please... protect {side.protectedName}.`)
		return
	end
	if npc:askYesNo("It is over... Yulete is gone from here. Shall we follow his traces?") then
		local after = user.partyQuest
		if after ~= nil then
			after:signal("traces")
		end
	end
end

local function helperInReward(npc: Npc, user: User, side: Side, run: PartyQuest)
	local state = run.state
	local exit = side.field.exit
	if state.outcome == "lost" then
		npc:sayNext(`{side.protectedName}... I could not protect you...`)
		npc:sayOk("Thank you for coming this far. Please, leave me for now.")
		user:warp(exit)
		return
	end
	local paid = type(state.marbles) == "table" and state.marbles[user.id] == true
	if paid then
		npc:sayOk(`Thank you. {side.protectedName} and I will never forget this.`)
		user:warp(exit)
		return
	end
	local marble = side.item.marble
	if not user:canHold(marble, 1) then
		npc:sayOk("Make room in your Etc inventory and talk to me again.")
		return
	end
	npc:sayNext(`Thank you. {side.protectedName} and I will never forget this. Please take #b#t{marble}##k.`)
	local after = user.partyQuest
	if after == nil or (type(after.state.marbles) == "table" and after.state.marbles[user.id] == true) then
		return
	end
	if not user:exchange({ [marble] = 1 }) then
		npc:sayOk("Make room in your Etc inventory and talk to me again.")
		return
	end
	after:signal("marble")
	user:warp(exit)
	return
end

-- Romeo 2112006 / Juliet 2112005: the side's helper acts, the protected lover only speaks
function romeoJuliet.talkLover(npc: Npc, user: User, lover: string)
	local run, side = romeoJuliet.runOf(user)
	if run == nil or side == nil then
		npc:sayOk("I need your help... Heartily...")
		return
	end
	if side.key ~= lover then
		npc:sayOk(`Thank you for saving me. {side.helperName} has something for you.`)
		return
	end
	local fieldId = user.fieldId
	if fieldId == side.field.special then
		helperInSpecialLab(npc, user, side, run)
	elseif fieldId == side.field.center then
		helperInCenter(npc, user, side, run)
	elseif fieldId == side.field.reward then
		helperInReward(npc, user, side, run)
	else
		npc:sayOk("I need your help... Heartily...")
	end
end

-- Yulete 2112000 / 2112010: the office choice, then the boss in the Center Lab
function romeoJuliet.talkYuleteMad(npc: Npc, user: User)
	local run, side = romeoJuliet.runOf(user)
	if run == nil or side == nil then
		npc:sayOk("Neither Zenumist nor Alcadno will accept me, so...")
		return
	end
	local state = run.state
	if user.fieldId == side.field.office and run.stage == romeoJuliet.stage.office and state.office ~= true then
		if state.letter == true then
			local choice = npc:askMenu(
				"Neither Zenumist nor Alcadno will accept me, so... I will make them accept me. What do you want?",
				{ "Your alchemy could still be used for good.", "Stand aside, Yulete!" }
			)
			local after = user.partyQuest
			if after ~= nil then
				after:signal("yulete", if choice == 0 then 1 else 0)
			end
			return
		end
		npc:sayNext("Heheheh... Heh. You have come a long way for nothing.")
		local after = user.partyQuest
		if after ~= nil then
			after:signal("yulete", 0)
		end
		return
	end
	if user.fieldId == side.field.center and run.stage == romeoJuliet.stage.center and state.boss == nil then
		if npc:askYesNo("So you made it here. Shall I show you my greatest work?") then
			local after = user.partyQuest
			if after ~= nil then
				after:signal("boss")
			end
		end
		return
	end
	npc:sayOk("Heheheh... Heh.")
end

-- Yulete 2112001 / 2112002 (and 2112011 / 2112012) in Traces of Yulete: the ending, then the reward room
function romeoJuliet.talkYuleteEnding(npc: Npc, user: User, wise: boolean)
	local run, side = romeoJuliet.runOf(user)
	if run == nil or side == nil or user.fieldId ~= side.field.traces then
		npc:sayOk("...")
		return
	end
	if wise then
		npc:sayNext("Where did this problem begin? I wanted them to see my alchemy... and I made monsters of it.")
		npc:sayNext("Is it possible to fix it now? Perhaps. I will start again, away from Zenumist and Alcadno.")
	else
		npc:sayNext("(Yulete lies unconscious among his broken flasks. His notes speak of nothing but revenge.)")
	end
	npc:sayOk(`{side.helperName} and {side.protectedName} are waiting for you.`)
	local after = user.partyQuest
	if after ~= nil then
		after:signal("reward")
	end
end

return romeoJuliet
