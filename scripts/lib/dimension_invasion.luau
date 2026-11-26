--!strict
-- Dimension Invasion (PQuest 1322): fields, mobs, the stage rules, the EXP formula and the four Dimensional Drops
local dimensionInvasion = {}

dimensionInvasion.event = "dimension_invasion"
dimensionInvasion.pquest = 1322
dimensionInvasion.partyPoints = 10
dimensionInvasion.kSharedInstance = 0

dimensionInvasion.field = {
	lobby = 940020000,
	arena = 940021000,
	hilla = 940022000,
	hvsm = 940023000,
	magnus = 940024000,
	scene = 940029000,
}

dimensionInvasion.npc = {
	piston = 9020009,
}

dimensionInvasion.mob = {
	vanguardBloodfang = 9300618,
	pikemanSkeleknight = 9300619,
	gargoyle = 9300620,
	gargoyleKnight = 9300621,
	woodenHorse = 9300622,
	horseSummon = 9300623,
	skeletrooper = 9300625,
	spearmanSkeleknight = 9300626,
	giantDarkheart = 9300627,
	generalBloodfang = 9300629,
	commanderSpecter = 9300631,
	specterShieldbearer = 9300633,
	obeliskShield = 9300634,
}

dimensionInvasion.item = {
	normalBox = 2431127,
	hillaBox = 2431128,
	hvsmBox = 2431129,
	magnusBox = 2431130,
	powerElixir = 2000005,
	elixir = 2000004,
	potentialScroll = 2049401,
	enhancementScroll = 2049301,
	masteryBook = 2290285,
	gloveScroll70 = 2040810,
	gloveScroll30 = 2040811,
	hillaMedal = 1142527,
	magnusMedal = 1142528,
	hvsmMedal = 1142529,
}

-- QuestEx 31844: normal counts stage 5 clears, every holds one digit per hidden stage
dimensionInvasion.record = {
	quest = 31844,
	normal = "normal",
	every = "every",
}

-- The digits of every, in this order: stage 5, Hilla, Hilla vs Magnus, Magnus
dimensionInvasion.digit = {
	stage5 = 1,
	hilla = 2,
	hvsm = 3,
	magnus = 4,
}

local position = {
	gates = {
		{ x = 1988, y = -451 },
		{ x = 2630, y = 29 },
		{ x = 3409, y = 29 },
	},
	centre = { x = 2650, y = 29 },
	left = { x = 1900, y = 29 },
	bottomLeft = { minX = 1750, maxX = 2100, y = 29 },
	specters = { x = 1750, y = 29 },
	bloodfangs = { x = 3550, y = 29 },
}
dimensionInvasion.position = position

local mob = dimensionInvasion.mob

export type Group = { mob: number, count: number, at: string }

export type Stage = {
	index: number,
	limit: number,
	waves: number,
	interval: number,
	groups: { Group },
	lastWave: { Group }?,
	line: string,
}

-- LP 918 stages are zero-based: index 2 draws the three gates
dimensionInvasion.stages = {
	{
		index = 0,
		limit = 50,
		waves = 7,
		interval = 30,
		groups = {
			{ mob = mob.pikemanSkeleknight, count = 30, at = "centre" },
			{ mob = mob.vanguardBloodfang, count = 3, at = "centre" },
		},
		line = "Stage 1: The invaders are pouring in. Hold the line!",
	},
	{
		index = 1,
		limit = 30,
		waves = 1,
		interval = 0,
		groups = {
			{ mob = mob.woodenHorse, count = 1, at = "left" },
		},
		line = "Stage 2: Bring down the Wooden Horse. Its riders shield it while they live!",
	},
	{
		index = 2,
		limit = 100,
		waves = 10,
		interval = 20,
		groups = {
			{ mob = mob.skeletrooper, count = 30, at = "gate" },
		},
		lastWave = {
			{ mob = mob.skeletrooper, count = 30, at = "gate1" },
			{ mob = mob.skeletrooper, count = 30, at = "gate2" },
			{ mob = mob.skeletrooper, count = 30, at = "gate3" },
		},
		line = "Stage 3: Enemies are coming through the Interdimensional Portals!",
	},
	{
		index = 3,
		limit = 50,
		waves = 30,
		interval = 5,
		groups = {
			{ mob = mob.gargoyle, count = 15, at = "bottomLeft" },
			{ mob = mob.gargoyleKnight, count = 5, at = "bottomLeft" },
		},
		line = "Stage 4: Flying invaders! Don't let them swarm Pantheon!",
	},
	{
		index = 4,
		limit = 100,
		waves = 7,
		interval = 10,
		groups = {
			{ mob = mob.spearmanSkeleknight, count = 15, at = "centre" },
		},
		line = "Stage 5: Destroy the Obelisk Shield, then the Skeleknights it protects!",
	},
} :: { Stage }

dimensionInvasion.rules = {
	timeLimit = 60 * 60,
	stageExp = { 157500, 237300, 315000, 392700, 472500 },
	expGrowth = 1.025,
	expBaseLevel = 120,
	expCapLevel = 200,
	gaugeGrace = 8,
	stagePause = 5,
	tickSeconds = 1,
	meteor = {
		seconds = 30,
		perTick = 4,
		damagePercent = 90,
		pause = 5,
		-- Effect/BasicEff.img/ObtacleAtom 1, 6 and 8: Magnus's Heliseum stones, small to large
		stones = {
			{ type = 1, radius = 36 },
			{ type = 6, radius = 68 },
			{ type = 8, radius = 99 },
		},
		minX = 1670,
		maxX = 3640,
		skyY = -1291,
		distance = 1320,
		speed = 300,
		speedFactor = 1,
		straightDown = 0,
		staggerMs = 999,
		line = "Meteors are falling from the rift! Dodge them!",
	},
	bonus = {
		fastBand = 600,
		slowBand = 1200,
		hvsmChance = 35,
		seconds = 600,
	},
	hvsm = { waves = 30, size = 4, interval = 6 },
	magnus = { waves = 20, size = 10, interval = 10 },
}

dimensionInvasion.line = {
	cleared = "Pantheon is safe, for now. Well done!",
	meteorOver = "The meteor shower has passed. Get ready for the next wave!",
	noBonus = "The invasion is over. You will be sent back to Stormfront.",
	hilla = "Hidden Stage: Hilla has followed the invaders through the rift!",
	hvsm = "Hidden Stage: Hilla and Magnus are at war. Stay out of their way!",
	magnus = "Hidden Stage: Magnus's soldiers storm through the rift!",
	bonusCleared = "The hidden stage is cleared!",
	notInRun = "The invasion is not happening here right now.",
}

-- StrategyWiki's base EXP, 2.5% more per level from 120, levels above 200 count as 200
function dimensionInvasion.stageExp(stage: number, level: number): number
	local rules = dimensionInvasion.rules
	local base = rules.stageExp[stage]
	if base == nil then
		return 0
	end
	local steps = math.min(level, rules.expCapLevel) - rules.expBaseLevel
	return math.floor(base * rules.expGrowth ^ steps + 0.5)
end

-- The spawn points of a group: a named point, or the gate the wave picked
function dimensionInvasion.spawnPoint(at: string, gate: number): (number, number)
	if at == "gate" then
		local point = position.gates[gate]
		return point.x, point.y
	end
	local named = string.match(at, "^gate(%d)$")
	if named ~= nil then
		local point = position.gates[tonumber(named) :: number]
		return point.x, point.y
	end
	if at == "bottomLeft" then
		return math.random(position.bottomLeft.minX, position.bottomLeft.maxX), position.bottomLeft.y
	end
	local point = (position :: any)[at]
	return point.x, point.y
end

-- The every string with one digit set to 1, padded to four digits
function dimensionInvasion.withDigit(every: string, digit: number): string
	local digits = {}
	for index = 1, 4 do
		digits[index] = string.sub(every, index, index)
		if digits[index] ~= "1" then
			digits[index] = "0"
		end
	end
	digits[digit] = "1"
	return table.concat(digits)
end

local item = dimensionInvasion.item

export type Roll = { weight: number, items: { number }, count: number, medal: boolean? }

local potions = {
	{ weight = 1, items = { item.powerElixir }, count = 20 },
	{ weight = 1, items = { item.elixir }, count = 30 },
}

local function range(first: number, last: number): { number }
	local ids = {}
	for id = first, last do
		table.insert(ids, id)
	end
	return ids
end

local function joined(...: { number }): { number }
	local ids = {}
	for _, list in { ... } do
		for _, id in list do
			table.insert(ids, id)
		end
	end
	return ids
end

local novaGear = joined(range(1132169, 1132173), range(1102476, 1102480), range(1072737, 1072741))
local eliteHeliseumGear = joined(range(1132164, 1132168), range(1102471, 1102475), range(1072732, 1072736))
local necroWeapons = {
	1212035, 1222035, 1232035, 1242035, 1252020, 1302213, 1312112, 1322151, 1332187, 1332188, 1342066, 1362061,
	1372132, 1382159, 1402143, 1412100, 1422103, 1432133, 1442171, 1452163, 1462153, 1472175, 1482136, 1492136,
	1522067, 1532071,
}

-- Weights out of 100; "potions" rolls one of the two potion stacks
dimensionInvasion.boxes = {
	[item.normalBox] = {
		{ weight = 40, items = range(4033602, 4033605), count = 1 },
		{ weight = 25, items = {}, count = 0 },
		{ weight = 12, items = { item.potentialScroll }, count = 1 },
		{ weight = 12, items = { item.enhancementScroll }, count = 1 },
		{ weight = 5, items = { item.masteryBook }, count = 1 },
		{ weight = 4, items = { item.gloveScroll70 }, count = 1 },
		{ weight = 2, items = { item.gloveScroll30 }, count = 1 },
	},
	[item.hillaBox] = {
		{ weight = 40, items = range(4033606, 4033609), count = 1 },
		{ weight = 30, items = {}, count = 0 },
		{ weight = 20, items = novaGear, count = 1 },
		{ weight = 10, items = { item.hillaMedal }, count = 1, medal = true },
	},
	[item.hvsmBox] = {
		{ weight = 40, items = {}, count = 0 },
		{ weight = 25, items = eliteHeliseumGear, count = 1 },
		{ weight = 25, items = necroWeapons, count = 1 },
		{ weight = 10, items = { item.hvsmMedal }, count = 1, medal = true },
	},
	[item.magnusBox] = {
		{ weight = 60, items = {}, count = 0 },
		{ weight = 15, items = { item.potentialScroll }, count = 1 },
		{ weight = 15, items = { item.enhancementScroll }, count = 1 },
		{ weight = 10, items = { item.magnusMedal }, count = 1, medal = true },
	},
} :: { [number]: { Roll } }

local function rollPotions(): (number, number)
	local pick = potions[math.random(1, #potions)]
	return pick.items[1], pick.count
end

-- One roll of a box. A medal the user already owns becomes potions
function dimensionInvasion.rollBox(user: User, box: number): (number?, number)
	local rolls = dimensionInvasion.boxes[box]
	if rolls == nil then
		return nil, 0
	end
	local total = 0
	for _, roll in rolls do
		total += roll.weight
	end
	local pick = math.random(1, total)
	for _, roll in rolls do
		pick -= roll.weight
		if pick <= 0 then
			if #roll.items == 0 then
				return rollPotions()
			end
			local id = roll.items[math.random(1, #roll.items)]
			if roll.medal == true and (user:hasItem(id) or user:isWearing(id)) then
				return rollPotions()
			end
			return id, roll.count
		end
	end
	return rollPotions()
end

-- A Dimensional Drop's item script: the box for one roll, nothing changes without room
function dimensionInvasion.openBox(npc: Npc, user: User, box: number)
	local reward, count = dimensionInvasion.rollBox(user, box)
	if reward == nil then
		return
	end
	if not user:exchange({ [box] = -1, [reward] = count }) then
		npc:sayOk("Make some room in your inventory before opening the box.")
		return
	end
	npc:sayOk(`You opened the box and found #b#t{reward}##k x{count}.`)
end

return dimensionInvasion
