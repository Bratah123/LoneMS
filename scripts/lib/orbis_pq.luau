--!strict
-- Remnant of the Goddess party quest (orbis_pq, Wonky the Fairy): the fields, mobs, rules and lines its scripts share
local orbisPq = {}

orbisPq.event = "orbis_pq"

orbisPq.field = {
	guestHouse = 910002010,
	preStage = 920010600,
	lounge = 920010400,
	storage = 920010300,
	walkway = 920010200,
	wayUp = 920010700,
	centralHall = 920010100,
	garden = 920010800,
	treasure = 920011100,
	wayOut = 920011200,
	blessing = 920011300,
}

orbisPq.stage = {
	preStage = 1,
	lounge = 2,
	storage = 3,
	walkway = 4,
	wayUp = 5,
	centralHall = 6,
	garden = 7,
	treasure = 8,
}

orbisPq.npc = {
	wonky = 2013000,
	eak = 2013001,
	minerva = 2013002,
}

orbisPq.mob = {
	cellion = 9300040,
	grupin = 9300042,
	lioner = 9300043,
	lunarPixie = 9300045,
	starPixie = 9300046,
	lusterPixie = 9300047,
	nependeath = 9300048,
	darkNependeath = 9300049,
	papaPixie = 9300039,
}

-- Papa Pixie's MobSkill 200 summons
orbisPq.papaSummons = { 9300054, 9300055, 9300056 }

orbisPq.reactor = {
	firstLpBox = 2002004,
	lastLpBox = 2002010,
	phonograph = 2008006,
	lever = 2008007,
	minerva = 2006001,
	pot = 2001000,
	papaPot = 2001001,
	bonusBox = 2002014,
}

orbisPq.item = {
	firstPiece = 4001046,
	secondPiece = 4001045,
	thirdPiece = 4001049,
	fourthPiece = 4001048,
	smallPiece = 4001050,
	strangeSeed = 4001053,
	evenStrangerSeed = 4001054,
	grassOfLife = 4001055,
	firstLp = 4001056,
	lastLp = 4001062,
}

-- The four statue holes of 920010100 by Map.wz name, each taking its piece (Reactor.wz type 9 click)
orbisPq.statueHoles = {
	scar1 = 4001046,
	scar6 = 4001045,
	scar2 = 4001049,
	scar5 = 4001048,
} :: { [string]: number }
orbisPq.statuePieces = 4

orbisPq.rules = {
	timeLimit = 1200,
	treasureSeconds = 60,
	levelMin = 70,
	memberMin = 3,
	memberMax = 6,
	stageExpPercent = 2,
	gardenExpPercent = 5,
	partyPoints = 100,
	-- Each kind of cat Eak asks the party to leave alive: 1 to this many of the 5
	storageTargetMax = 4,
	storageResets = 10,
	smallPieces = 30,
	pixieCalls = 5,
	lpReissues = 2,
	grassReissues = 3,
	-- One Storage check, reset, hand-in or reissue per run in this many seconds
	checkCooldownSeconds = 3,
}

-- The run items, stripped from every member who leaves
orbisPq.runItems = {
	4001045,
	4001046,
	4001048,
	4001049,
	4001050,
	4001053,
	4001054,
	4001055,
	4001056,
	4001057,
	4001058,
	4001059,
	4001060,
	4001061,
	4001062,
}

-- 920010300: the five invisible markers 2001002-2001006, one per floor
orbisPq.storageFloors = {
	{ x = -222, y = -520 },
	{ x = 140, y = -733 },
	{ x = -280, y = -928 },
	{ x = 164, y = -1136 },
	{ x = -222, y = -1326 },
}
orbisPq.storageCats = { orbisPq.mob.cellion, orbisPq.mob.lioner, orbisPq.mob.grupin }
orbisPq.catNames = {
	[orbisPq.mob.cellion] = "Cellion",
	[orbisPq.mob.lioner] = "Lioner",
	[orbisPq.mob.grupin] = "Grupin",
}

-- 920010200: one Map.wz placement of each pixie kind on each side, for Eak's call-back
orbisPq.pixieSpots = {
	{ mob = orbisPq.mob.lunarPixie, x = 1276, y = -808 },
	{ mob = orbisPq.mob.starPixie, x = -1041, y = -329 },
	{ mob = orbisPq.mob.lusterPixie, x = 1287, y = -1298 },
	{ mob = orbisPq.mob.lunarPixie, x = -1109, y = -747 },
	{ mob = orbisPq.mob.starPixie, x = 1251, y = -320 },
	{ mob = orbisPq.mob.lusterPixie, x = -1035, y = -1164 },
}
orbisPq.walkwayPixies = { orbisPq.mob.lunarPixie, orbisPq.mob.starPixie, orbisPq.mob.lusterPixie }

-- 920010400: Eak's spot, where a reissued set of LPs lands
orbisPq.lpReissueSpot = { x = -1216, y = -143 }

-- 920010800: the bottom floor (y 563 from x -1030 to 490), where Papa Pixie comes
orbisPq.papaSpot = { x = -400, y = 563 }

-- 920010700: 8 rows (1 bottom) of 4 platforms, portal rp0<row><col> on each, glow obj an<row><col> over it.
-- Rows 1-4 are the first section, 5-8 the second. The Map.wz lookup portals np00-np07 name where the right
-- platform of each row lifts the user, np16 where a wrong one drops them
orbisPq.platformRows = 8
orbisPq.platformCols = 4
orbisPq.sectionRows = 4
orbisPq.platformFail = { first = "r6fail", second = "pt00" }
orbisPq.platformNext = { "rp024", "rp034", "rp044", "pt00", "rp061", "rp071", "rp081", "pt01" }
orbisPq.leverNames = { "1", "2", "3" }

-- The LP of the server's weekday: 4001056 (Sunday) to 4001062 (Saturday), as each LP's description names
function orbisPq.dayLp(): number
	local now = os.date("*t")
	return orbisPq.item.firstLp + (now.wday - 1)
end

function orbisPq.isLp(itemId: number): boolean
	return itemId >= orbisPq.item.firstLp and itemId <= orbisPq.item.lastLp
end

-- LP box 2002004 + k drops LP 4001056 + k
function orbisPq.boxLp(templateId: number): number?
	if templateId < orbisPq.reactor.firstLpBox or templateId > orbisPq.reactor.lastLpBox then
		return nil
	end
	return orbisPq.item.firstLp + (templateId - orbisPq.reactor.firstLpBox)
end

-- Row and column of an rp0<row><col> platform portal, nil for any other name
function orbisPq.parsePlatform(name: string): (number?, number?)
	local row, col = string.match(name, "^rp0(%d)(%d)$")
	if row == nil or col == nil then
		return nil, nil
	end
	local r = tonumber(row) :: number
	local c = tonumber(col) :: number
	if r < 1 or r > orbisPq.platformRows or c < 1 or c > orbisPq.platformCols then
		return nil, nil
	end
	return r, c
end

-- Row 1 is open from the floor; a higher row once the row below it glows. Row 5 is reached only from pt00,
-- where the lit row 4 lifts the user
function orbisPq.rowReachable(lit: any, row: number): boolean
	return row == 1 or (type(lit) == "table" and lit[row - 1] == true)
end

function orbisPq.rollPlatforms(): { number }
	local answers: { number } = {}
	for row = 1, orbisPq.platformRows do
		answers[row] = math.random(1, orbisPq.platformCols)
	end
	return answers
end

-- The up levers as a mask: lever "1" is bit 1, "2" bit 2, "3" bit 4
function orbisPq.leverMask(states: { number }): number
	local mask = 0
	for index, value in states do
		if value == 1 then
			mask += bit32.lshift(1, index - 1)
		end
	end
	return mask
end

function orbisPq.leversUp(mask: number): number
	local count = 0
	for index = 0, #orbisPq.leverNames - 1 do
		if bit32.band(mask, bit32.lshift(1, index)) ~= 0 then
			count += 1
		end
	end
	return count
end

-- The 32 platform portals of 920010700 (party3_r6pt): a right platform lifts the user one row and tells the
-- event, a wrong one drops the user to the bottom of the section
function orbisPq.takePlatform(user: User, portal: Portal)
	local run = user.partyQuest
	if run == nil or user.fieldId ~= orbisPq.field.wayUp or run.stage ~= orbisPq.stage.wayUp then
		return
	end
	local answers = run.state.platform
	if type(answers) ~= "table" then
		return
	end
	local row, col = orbisPq.parsePlatform(portal.name)
	if row == nil or col == nil then
		return
	end
	-- The strict portal check alone reaches about two rows up
	if not orbisPq.rowReachable(run.state.lit, row) then
		return
	end
	if answers[row] ~= col then
		user:teleport(if row <= orbisPq.sectionRows then orbisPq.platformFail.first else orbisPq.platformFail.second)
		user:staticScreenMessage("That was not the right platform.")
		return
	end
	user:teleport(orbisPq.platformNext[row])
	run:signal("platform", row, col)
end

type LootEntry = { item: number?, count: number?, meso: { min: number, max: number }?, weight: number }

-- Treasure Storage box 2002014: one roll per broken box. No v162 table exists; the four Blessings from Wonky
-- the Fairy have no other v162 source
orbisPq.bonusLoot = {
	{ item = 2022090, count = 1, weight = 5 },
	{ item = 2022091, count = 1, weight = 5 },
	{ item = 2022092, count = 1, weight = 5 },
	{ item = 2022093, count = 1, weight = 5 },
	{ item = 2000002, count = 5, weight = 22 },
	{ item = 2000003, count = 5, weight = 22 },
	{ item = 2000006, count = 5, weight = 12 },
	{ item = 2000004, count = 2, weight = 8 },
	{ meso = { min = 1000, max = 3000 }, weight = 16 },
} :: { LootEntry }

function orbisPq.rollBonusLoot(): { item: number?, count: number?, meso: number? }
	local total = 0
	for _, entry in orbisPq.bonusLoot do
		total += entry.weight
	end
	local roll = math.random(1, total)
	for _, entry in orbisPq.bonusLoot do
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

-- The LP 186 FloatNotice art: index 28, OrbisPQ by the v176 enum
orbisPq.notice = { type = 28, ms = 7000 }

-- The objective of each run field, by field
orbisPq.stageNotice = {
	[920010600] = "Enter the portal at the bottom right.",
	[920010400] = "Open the boxes, find the Goddess's record for today and drop it in front of the phonograph.",
	[920010300] = "Leave exactly the number of cats Eak asks for alive, then tell Eak.",
	[920010200] = "Defeat the pixies and bring Eak 30 small pieces.",
	[920010700] = "Find the right platform on each floor and press up. Then flip the switches at the top.",
	[920010100] = "Place the four pieces of the statue.",
	[920010800] = "Plant Strange Seeds in the pots, find Papa Pixie and bring Eak the Even Stranger Seed.",
	[920011100] = "Break the boxes for a bonus before time runs out!",
}

function orbisPq.storageTargetLine(target: any): string
	if type(target) ~= "table" then
		return orbisPq.stageNotice[orbisPq.field.storage]
	end
	return `Leave {target[1]} Cellion, {target[2]} Lioner and {target[3]} Grupin alive.`
end

-- Live counts against the target, in the order of storageCats
function orbisPq.storageProgress(counts: { number }, target: any): string
	local parts: { string } = {}
	for index, mobId in orbisPq.storageCats do
		local wanted = if type(target) == "table" then target[index] else "?"
		table.insert(parts, `{orbisPq.catNames[mobId]} {counts[index]} / {wanted}`)
	end
	return table.concat(parts, "  ")
end

-- Eak's way out of a stage: this member leaves for the exit room, the party goes on
function orbisPq.askLeave(speaker: Npc, user: User)
	if speaker:askYesNo("Eek! You're leaving the Goddess already? You won't be able to come back to this tower.") then
		user:leaveInstance()
	end
end

return orbisPq
