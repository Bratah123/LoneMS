--!strict
-- Tower of Oz floors 26-34 (event the_seed_4): each floor's rule, its scripts and its hooks
local theSeed = require("lib/the_seed")

local floors = {}

floors.stretch = 4
local kFirstFloor, kLastFloor = theSeed.stretchFloors(floors.stretch)

-- Every tower map's first portal is its spawn point sp
local kStartPortal = 0
local kTimerPattern = "^(%d+):(.+)$"

local kAltar, kTiers, kBurrows, kCrystals, kLion, kFairies, kLedges, kArrows, kLeather =
	26, 27, 28, 29, 30, 31, 32, 33, 34

floors.floor = {
	-- 300 Orange Ancient Slimes; 10 Orange Slime Liquid on the altar 9260014 call 20 more
	[kAltar] = {
		mob = 9309035,
		kills = 300,
		altar = 9260014,
		liquid = 4009236,
		calls = 20,
		groups = 4,
		crowd = 30,
		-- The platform ends at x -1300 / 1200 and the inner ones between them
		spawns = {
			{ x = -1300, y = -640 },
			{ x = -1300, y = -400 },
			{ x = -1300, y = -160 },
			{ x = -1300, y = 80 },
			{ x = 1200, y = -640 },
			{ x = 1200, y = -400 },
			{ x = 1200, y = -160 },
			{ x = 1200, y = 80 },
			{ x = -1000, y = -700 },
			{ x = -1000, y = -460 },
			{ x = -700, y = -220 },
			{ x = -700, y = 20 },
			{ x = 600, y = -700 },
			{ x = 600, y = -460 },
			{ x = 900, y = -220 },
			{ x = 900, y = 20 },
		},
		calledLine = "The altar takes your offering. More slimes are coming!",
		crowdedLine = "The altar is silent. There are too many slimes here already.",
	},
	-- Three tiers of four portals pt0T_1-4: one is safe and lands on pt0T_, the rest drop to the tier's start
	[kTiers] = {
		choices = 4,
		starts = { "in00", "in01", "in02" },
		passed = { "pt01_", "pt02_", "pt03_" },
		goalLanding = "hid2Out",
		trapLine = "Uh-oh! That's a trap! Try another path.",
		safeLine = "That's the right path! Keep going.",
		goalLine = "You found the way out! The barrier is down.",
	},
	-- The light 9260015: a hit (state 1) shows a wave in one burrow for a few seconds
	[kBurrows] = {
		lit = 1,
		goal = 20,
		mobs = { 9309014, 9309015 },
		wave = { min = 7, max = 8 },
		waveSeconds = 10,
		burrows = {
			{ x = -763, y = -442, place = "upper left" },
			{ x = -198, y = -204, place = "upper left" },
			{ x = -713, y = 96, place = "lower left" },
			{ x = -275, y = 278, place = "lower left" },
			{ x = 476, y = 277, place = "lower right" },
			{ x = 1002, y = 97, place = "lower right" },
			{ x = 334, y = -203, place = "upper right" },
			{ x = 966, y = -444, place = "upper right" },
		},
		names = { [9309014] = "Bellamoa", [9309015] = "Plead" },
		waveLine = "Monsters are running around the %s!",
		busyLine = "There are still monsters running around!",
		hiddenLine = "The monsters have gone back into hiding.",
		progressLine = "%s: %d / %d",
		burrowLine = "The burrow is too narrow to squeeze into.",
	},
	-- 6 Red Sand Powder on aquaris29_1 makes a crystal; aquaris29_2 at state n takes n crystals to state 8
	[kCrystals] = {
		powder = 4009232,
		crystal = 4034077,
		powderAltar = 9260002,
		crystalAltar = "aquaris29_2",
		crystalTemplate = 9260003,
		accepted = 8,
		need = { min = 1, max = 7 },
		crystalAt = { x = -528, y = -505 },
		askLine = "The altar on the right asks for %d Red Sand Crystals.",
		madeLine = "The powder hardens into a Red Sand Crystal!",
	},
	-- Cowardly Lion 9309200 is not map life; the event spawns him on the floor's first entry
	[kLion] = {
		guardian = 9309200,
		at = { x = 1025, y = 155 },
	},
	-- 200 Insectivore Slimes; a fairy killed costs 10 and turns into an Infuriated Fairy
	[kFairies] = {
		mobs = { 9309040, 9309041 },
		kills = 200,
		fairy = 9309129,
		infuriated = 9309130,
		fairyCost = 10,
		fairyMax = 2,
		fairySeconds = 30,
		lifePoints = {
			{ x = -958, y = -810 },
			{ x = -79, y = -1350 },
			{ x = -1798, y = -1530 },
			{ x = -1147, y = -1230 },
			{ x = -519, y = -510 },
			{ x = -1170, y = -630 },
			{ x = -877, y = -1470 },
			{ x = -308, y = -510 },
			{ x = -1013, y = -1230 },
			{ x = -1651, y = -450 },
			{ x = -914, y = -690 },
		},
		fairyLine = "A fairy has appeared. Don't hurt her!",
		angryLine = "You hurt a fairy! %d defeats are lost, and she is furious!",
		progressLine = "Monsters defeated: %d / %d",
	},
	-- 30 Blue Ancient Slimes on the two ledges over the pads up02 / up03
	[kLedges] = {
		mob = 9309037,
		ledges = {
			{ x = -1915, y = -1900, count = 15 },
			{ x = 25, y = -1900, count = 15 },
		},
	},
	-- 25 arrow reactors 9260000 "rc"; key 4009231 turns one clockwise, key 4009233 back
	[kArrows] = {
		size = 5,
		left = 0,
		up = 1,
		right = 2,
		down = 3,
		turns = 4,
		clockwise = 4009231,
		counterclockwise = 4009233,
		-- The consumables that turn every arrow at once, by the turn they make
		rotators = { [2432459] = 1, [2432460] = -1 },
		startKeys = 2,
		perturbed = 2,
		goal = "pt55",
		exit = "out00",
		start = "pt00",
		restartPoints = 33,
		restartMax = 4,
		secreta = 2540009,
		secretaAt = { x = -760, y = -624 },
		-- Secreta's key bundles for Oz Points
		bundles = {
			{ keys = 1, points = 100 },
			{ keys = 2, points = 300 },
			{ keys = 3, points = 500 },
		},
		wrongLine = "The arrows lead nowhere from here.",
		goalLine = "You made it through the maze!",
		restartLine = "The maze starts over. Secreta has come to help!",
		outsideLine = "The arrows can only be turned inside the 33rd floor's maze.",
		bundleLine = "%d of each key for %d Oz Points",
		secretaAskLine = "Stuck? I can sell you some keys, but only once.",
		secretaIdleLine = "Good luck in the maze.",
		roomLine = "Make some room in your Etc inventory first.",
		pointsLine = "You don't have enough Oz Points.",
		soldLine = "Here you are. Use them wisely!",
		noRestartLine = "There is nothing to start over here.",
		restartSpentLine = "I can't reset the maze again. You'll have to find your own way!",
		restartAskLine = "Start the maze over for %d Oz Points? I can do it %d more times.",
	},
	-- Yellow Leather opens the hidden ways up; 10 Purple Leather held clears
	[kLeather] = {
		yellow = 4009234,
		purple = 4009235,
		cost = 10,
		goal = 10,
		ways = {
			hid00 = "hid02",
			hid01 = "hid03",
		},
		needLine = "The way is sealed. 10 Yellow Leather would open it.",
		openLine = "The way up is open!",
		yellowLine = "Yellow Leather: %d / %d",
		purpleLine = "Purple Leather: %d / %d",
	},
}

-- The floors' own items, taken when the floor is cleared or entered from another run
local floorItems: { [number]: { number } } = {
	[kAltar] = { floors.floor[kAltar].liquid },
	[kCrystals] = { floors.floor[kCrystals].powder, floors.floor[kCrystals].crystal },
	[kArrows] = { floors.floor[kArrows].clockwise, floors.floor[kArrows].counterclockwise },
	[kLeather] = { floors.floor[kLeather].yellow, floors.floor[kLeather].purple },
}

local function ledgeTotal(): number
	local total = 0
	for _, ledge in floors.floor[kLedges].ledges do
		total += ledge.count
	end
	return total
end

-- The guardian floor's lives: Map.wz deathCount (5), shown by LP 652
floors.lives = {
	count = "field",
	fields = { theSeed.fieldOf(kLion) },
	display = "deathCountInfo",
}

-- The stage overrides theSeed.stretch merges
floors.stages = {
	[kAltar] = {
		clear = { kind = "killTotal", count = floors.floor[kAltar].kills, mobs = { floors.floor[kAltar].mob } },
	},
	[kBurrows] = {
		clear = {
			kind = "killCount",
			mobs = {
				[floors.floor[kBurrows].mobs[1]] = floors.floor[kBurrows].goal,
				[floors.floor[kBurrows].mobs[2]] = floors.floor[kBurrows].goal,
			},
		},
	},
	[kCrystals] = {
		clear = {
			kind = "reactor",
			template = floors.floor[kCrystals].crystalTemplate,
			state = floors.floor[kCrystals].accepted,
		},
	},
	[kLion] = {
		clear = { kind = "killCount", mobs = { [floors.floor[kLion].guardian] = 1 } },
	},
	[kLedges] = {
		clear = { kind = "killCount", mobs = { [floors.floor[kLedges].mob] = ledgeTotal() } },
	},
}

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.floors == nil then
		state.floors = {}
		state.started = {}
		state.cleared = {}
		state.greeted = {}
		state.restarts = {}
		state.itemsTaken = {}
	end
	return state
end

local function floorState(instance: Instance, floor: number): { [string]: any }
	local state = stateOf(instance)
	local found = state.floors[floor]
	if found == nil then
		found = {}
		state.floors[floor] = found
	end
	return found
end

-- The floor's run state as a floor script sees it, nil outside this floor's run
local function runFloor(user: User, floor: number): (PartyQuest?, { [string]: any }?)
	local run = user.partyQuest
	if run == nil or theSeed.floorOf(user.fieldId) ~= floor then
		return nil, nil
	end
	local all = run.state.floors
	return run, if all ~= nil then all[floor] else nil
end

local function cleared(user: User, floor: number): boolean
	local run = user.partyQuest
	local all = if run ~= nil then run.state.cleared else nil
	return all ~= nil and all[floor] == true
end

local function timerName(floor: number, what: string): string
	return `{floor}:{what}`
end

local function fieldOf(instance: Instance, floor: number): Field?
	return instance:field(theSeed.fieldOf(floor))
end

local function notice(instance: Instance, floor: number, text: string)
	local field = fieldOf(instance, floor)
	if field ~= nil then
		field:weatherNotice(text, theSeed.notice.alicia, theSeed.notice.ms)
	end
end

local function takeFloorItems(instance: Instance, floor: number, characterId: number)
	for _, item in floorItems[floor] or {} do
		local count = instance:itemCount(characterId, item)
		if count > 0 then
			instance:takeItem(characterId, item, count)
		end
	end
end

-- The progress line of a floor the stage's kill goal clears
local function countKill(instance: Instance, floor: number, goal: number)
	local own = floorState(instance, floor)
	own.kills = (own.kills or 0) + 1
	if own.kills <= goal then
		theSeed.progress(instance, own.kills, goal)
	end
end

local function pick<T>(list: { T }): T
	return list[math.random(#list)]
end

-- 26F --------------------------------------------------------------------------

local function offer(instance: Instance, characterId: number)
	local rule = floors.floor[kAltar]
	local fieldId = theSeed.fieldOf(kAltar)
	if instance:mobCount(fieldId, rule.mob) >= rule.crowd then
		instance:message(characterId, rule.crowdedLine)
		return
	end
	local each = math.floor(rule.calls / rule.groups)
	for _ = 1, rule.groups do
		local at = pick(rule.spawns)
		instance:spawnMobs(fieldId, rule.mob, at.x, at.y, each)
	end
	notice(instance, kAltar, rule.calledLine)
end

-- 27F: aquaris27_1-3 and aquaris27_hid ---------------------------------------------

local function startTiers(instance: Instance)
	local rule = floors.floor[kTiers]
	local own = floorState(instance, kTiers)
	own.safe = {}
	own.told = {}
	for tier = 1, #rule.starts do
		own.safe[tier] = math.random(1, rule.choices)
	end
end

function floors.tierPortal(user: User, portal: Portal, tier: number)
	local rule = floors.floor[kTiers]
	local start = rule.starts[tier]
	local _, own = runFloor(user, kTiers)
	if start == nil or own == nil or own.safe == nil then
		return
	end
	local choiceTier, choice = string.match(portal.name, "^pt0(%d)_(%d)$")
	if tonumber(choiceTier) == tier and tonumber(choice) == own.safe[tier] then
		local key = `{tier}:{user.id}`
		if not own.told[key] then
			own.told[key] = true
			user:message(rule.safeLine)
		end
		theSeed.teleport(user, rule.passed[tier])
		return
	end
	if choice ~= nil then
		user:message(rule.trapLine)
	end
	theSeed.teleport(user, start)
end

function floors.tierGoal(user: User)
	local rule = floors.floor[kTiers]
	local run = runFloor(user, kTiers)
	if run == nil then
		return
	end
	if not cleared(user, kTiers) then
		run:clearStage()
		user:message(rule.goalLine)
	end
	theSeed.teleport(user, rule.goalLanding)
end

-- 28F --------------------------------------------------------------------------

local function needed(instance: Instance): { number }
	local rule = floors.floor[kBurrows]
	local kills = floorState(instance, kBurrows).kills or {}
	local open: { number } = {}
	for _, mob in rule.mobs do
		if (kills[mob] or 0) < rule.goal then
			table.insert(open, mob)
		end
	end
	return open
end

local function lightStruck(instance: Instance, characterId: number)
	local rule = floors.floor[kBurrows]
	local fieldId = theSeed.fieldOf(kBurrows)
	if instance:mobCount(fieldId) > 0 then
		instance:message(characterId, rule.busyLine)
		return
	end
	local open = needed(instance)
	if #open == 0 then
		return
	end
	local burrow = pick(rule.burrows)
	instance:spawnMobs(fieldId, pick(open), burrow.x, burrow.y, math.random(rule.wave.min, rule.wave.max))
	notice(instance, kBurrows, string.format(rule.waveLine, burrow.place))
	instance:cancelTimer(timerName(kBurrows, "wave"))
	instance:setTimer(timerName(kBurrows, "wave"), rule.waveSeconds)
end

local function burrowKill(instance: Instance, templateId: number)
	local rule = floors.floor[kBurrows]
	local name = rule.names[templateId]
	local kills = floorState(instance, kBurrows).kills
	if name == nil or kills == nil then
		return
	end
	local count = (kills[templateId] or 0) + 1
	kills[templateId] = count
	if count > rule.goal then
		return
	end
	local parts = {}
	for _, mob in rule.mobs do
		local shown = math.min(kills[mob] or 0, rule.goal)
		table.insert(parts, string.format(rule.progressLine, rule.names[mob], shown, rule.goal))
	end
	instance:staticScreenMessage(0, table.concat(parts, theSeed.progressSeparator))
end

-- aquaris28_hid: the burrows hid00-07 are where the waves come from, not ways for climbers
function floors.burrow(user: User)
	user:message(floors.floor[kBurrows].burrowLine)
end

local function waveHides(instance: Instance)
	if instance:removeMobs(theSeed.fieldOf(kBurrows)) > 0 then
		notice(instance, kBurrows, floors.floor[kBurrows].hiddenLine)
	end
end

-- 29F --------------------------------------------------------------------------

local function startCrystals(instance: Instance)
	local rule = floors.floor[kCrystals]
	local need = math.random(rule.need.min, rule.need.max)
	floorState(instance, kCrystals).need = need
	local field = fieldOf(instance, kCrystals)
	if field ~= nil then
		field:setReactorState(rule.crystalAltar, need)
	end
	notice(instance, kCrystals, string.format(rule.askLine, need))
end

local function makeCrystal(instance: Instance)
	local rule = floors.floor[kCrystals]
	local field = fieldOf(instance, kCrystals)
	if field ~= nil then
		field:dropItemAt(rule.crystal, rule.crystalAt.x, rule.crystalAt.y)
		notice(instance, kCrystals, rule.madeLine)
	end
end

-- 30F --------------------------------------------------------------------------

local function spawnGuardian(instance: Instance)
	local rule = floors.floor[kLion]
	local fieldId = theSeed.fieldOf(kLion)
	if instance:mobCount(fieldId, rule.guardian) == 0 then
		instance:spawnMobs(fieldId, rule.guardian, rule.at.x, rule.at.y, 1)
	end
end

-- 31F --------------------------------------------------------------------------

local function startFairies(instance: Instance)
	floorState(instance, kFairies).kills = 0
	instance:setTimer(timerName(kFairies, "fairy"), floors.floor[kFairies].fairySeconds)
end

local function fairyTick(instance: Instance)
	local rule = floors.floor[kFairies]
	local fieldId = theSeed.fieldOf(kFairies)
	if instance:mobCount(fieldId, rule.fairy) < rule.fairyMax then
		local at = pick(rule.lifePoints)
		instance:spawnMobs(fieldId, rule.fairy, at.x, at.y, 1)
		notice(instance, kFairies, rule.fairyLine)
	end
	instance:setTimer(timerName(kFairies, "fairy"), rule.fairySeconds)
end

local function fairyKill(instance: Instance, templateId: number, killerId: number, x: number, y: number)
	local rule = floors.floor[kFairies]
	local own = floorState(instance, kFairies)
	if templateId == rule.fairy then
		local before = own.kills
		own.kills = math.max(0, before - rule.fairyCost)
		instance:spawnMobs(theSeed.fieldOf(kFairies), rule.infuriated, x, y, 1)
		instance:message(0, string.format(rule.angryLine, before - own.kills))
		theSeed.progress(instance, own.kills, rule.kills)
		return
	end
	if table.find(rule.mobs, templateId) == nil then
		return
	end
	own.kills += 1
	theSeed.progress(instance, own.kills, rule.kills)
	if own.kills >= rule.kills then
		instance:cancelTimer(timerName(kFairies, "fairy"))
		instance:clearStage()
	end
end

-- 32F --------------------------------------------------------------------------

local function startLedges(instance: Instance)
	local rule = floors.floor[kLedges]
	local fieldId = theSeed.fieldOf(kLedges)
	for _, ledge in rule.ledges do
		instance:spawnMobs(fieldId, rule.mob, ledge.x, ledge.y, ledge.count)
	end
end

-- 33F: s33puzzle, consume_2432459 / 2432460, stage33npc and the hotline restart ---------

local function roomName(row: number, column: number): string
	return `{row}{column}`
end

local function step(row: number, column: number, arrow: number): (number, number)
	local rule = floors.floor[kArrows]
	if arrow == rule.left then
		return row, (column - 1) % rule.size
	elseif arrow == rule.up then
		return (row - 1) % rule.size, column
	elseif arrow == rule.right then
		return row, (column + 1) % rule.size
	end
	return (row + 1) % rule.size, column
end

-- A random right / down path from 00 to 44, every arrow on it right but four a key turn away
local function buildMaze(instance: Instance)
	local rule = floors.floor[kArrows]
	local own = floorState(instance, kArrows)
	local last = rule.size - 1
	local moves: { number } = {}
	for _ = 1, last do
		table.insert(moves, rule.right)
		table.insert(moves, rule.down)
	end
	for index = #moves, 2, -1 do
		local other = math.random(index)
		moves[index], moves[other] = moves[other], moves[index]
	end
	table.insert(moves, rule.down)
	local arrows: { [string]: number } = {}
	for row = 0, last do
		for column = 0, last do
			arrows[roomName(row, column)] = math.random(0, rule.turns - 1)
		end
	end
	local path: { string } = {}
	local row, column = 0, 0
	for _, move in moves do
		local name = roomName(row, column)
		arrows[name] = move
		table.insert(path, name)
		if move == rule.right then
			column += 1
		else
			row += 1
		end
	end
	for index = #path, 2, -1 do
		local other = math.random(index)
		path[index], path[other] = path[other], path[index]
	end
	for index = 1, rule.perturbed * 2 do
		local turn = if index <= rule.perturbed then -1 else 1
		arrows[path[index]] = (arrows[path[index]] + turn) % rule.turns
	end
	own.arrows = arrows
	local field = fieldOf(instance, kArrows)
	if field ~= nil then
		for name, arrow in arrows do
			field:setReactorState(name, arrow)
		end
	end
end

local function startArrows(instance: Instance, restart: boolean)
	local rule = floors.floor[kArrows]
	buildMaze(instance)
	-- Each new maze starts every member on the key set alone, old keys taken
	for _, member in instance:members() do
		takeFloorItems(instance, kArrows, member)
		instance:giveItem(member, rule.clockwise, rule.startKeys)
		instance:giveItem(member, rule.counterclockwise, rule.startKeys)
	end
	if restart then
		local field = fieldOf(instance, kArrows)
		if field ~= nil then
			floorState(instance, kArrows).secreta =
				field:spawnNpc(rule.secreta, rule.secretaAt.x, rule.secretaAt.y)
		end
		notice(instance, kArrows, rule.restartLine)
	end
end

local function turnAll(instance: Instance, turn: number)
	local rule = floors.floor[kArrows]
	local own = floorState(instance, kArrows)
	local field = fieldOf(instance, kArrows)
	if own.arrows == nil or field == nil then
		return
	end
	for name, arrow in own.arrows do
		own.arrows[name] = (arrow + turn) % rule.turns
		field:setReactorState(name, own.arrows[name])
	end
end

function floors.followArrow(user: User, portal: Portal)
	local rule = floors.floor[kArrows]
	local _, own = runFloor(user, kArrows)
	if own == nil or own.arrows == nil then
		return
	end
	if portal.name == rule.goal then
		theSeed.teleport(user, if cleared(user, kArrows) then rule.exit else rule.start)
		return
	end
	local row, column = string.match(portal.name, "^pt(%d)(%d)$")
	local name = if row ~= nil and column ~= nil then `{row}{column}` else nil
	local arrow = if name ~= nil then own.arrows[name] else nil
	if row == nil or column == nil or arrow == nil then
		user:message(rule.wrongLine)
		return
	end
	local last = rule.size - 1
	local fromRow, fromColumn = tonumber(row) :: number, tonumber(column) :: number
	if fromRow == last and fromColumn == last and arrow == rule.down then
		local run = user.partyQuest
		if run ~= nil and not cleared(user, kArrows) then
			run:clearStage()
			user:message(rule.goalLine)
		end
		theSeed.teleport(user, rule.goal)
		return
	end
	local toRow, toColumn = step(fromRow, fromColumn, arrow)
	theSeed.teleport(user, `pt{roomName(toRow, toColumn)}`)
end

function floors.turnArrows(user: User, itemId: number)
	local rule = floors.floor[kArrows]
	local turn = rule.rotators[itemId]
	local run, own = runFloor(user, kArrows)
	if turn == nil or run == nil or own == nil or own.arrows == nil or cleared(user, kArrows) then
		user:message(rule.outsideLine)
		return
	end
	if not user:removeItem(itemId) then
		return
	end
	run:signal("turn", turn)
end

function floors.secreta(npc: Npc, user: User)
	local rule = floors.floor[kArrows]
	local run, own = runFloor(user, kArrows)
	if run == nil or own == nil or own.secreta == nil or own.sold then
		npc:sayOk(rule.secretaIdleLine)
		return
	end
	local names: { string } = {}
	for _, bundle in rule.bundles do
		table.insert(names, string.format(rule.bundleLine, bundle.keys, bundle.points))
	end
	local choice = npc:askMenu(rule.secretaAskLine, names) + 1
	local bundle = rule.bundles[choice]
	if bundle == nil or own.sold then
		return
	end
	if not user:canHold(rule.clockwise, bundle.keys) or not user:canHold(rule.counterclockwise, bundle.keys) then
		npc:sayOk(rule.roomLine)
		return
	end
	if not user.seed:takePoints(bundle.points) then
		npc:sayOk(rule.pointsLine)
		return
	end
	own.sold = true
	user:gainItem(rule.clockwise, bundle.keys)
	user:gainItem(rule.counterclockwise, bundle.keys)
	run:signal("sold")
	npc:sayOk(rule.soldLine)
end

function floors.hotlineRestart(npc: Npc, user: User, floor: number)
	local rule = floors.floor[kArrows]
	local run = runFloor(user, kArrows)
	if floor ~= kArrows or run == nil or cleared(user, kArrows) then
		npc:sayOk(rule.noRestartLine)
		return
	end
	local restarts = run.state.restarts
	local used = if restarts ~= nil then restarts[kArrows] or 0 else 0
	if used >= rule.restartMax then
		npc:sayOk(rule.restartSpentLine)
		return
	end
	if not npc:askYesNo(string.format(rule.restartAskLine, rule.restartPoints, rule.restartMax - used)) then
		return
	end
	if not user.seed:takePoints(rule.restartPoints) then
		npc:sayOk(rule.pointsLine)
		return
	end
	run:signal("restart")
end

local function restartArrows(instance: Instance)
	local state = stateOf(instance)
	state.restarts[kArrows] = (state.restarts[kArrows] or 0) + 1
	instance:resetStage()
end

local function removeSecreta(instance: Instance)
	local own = floorState(instance, kArrows)
	local field = fieldOf(instance, kArrows)
	if own.secreta ~= nil and field ~= nil then
		field:removeNpc(own.secreta)
	end
	own.secreta = nil
end

-- 34F: aquaris34_1 / aquaris34_2 ---------------------------------------------------

function floors.leatherWay(user: User, portal: Portal)
	local rule = floors.floor[kLeather]
	local landing = rule.ways[portal.name]
	local _, own = runFloor(user, kLeather)
	if landing == nil or own == nil then
		return
	end
	own.opened = own.opened or {}
	if not own.opened[portal.name] then
		if user:itemCount(rule.yellow) < rule.cost or not user:removeItem(rule.yellow, rule.cost) then
			user:message(rule.needLine)
			return
		end
		own.opened[portal.name] = true
		user:message(rule.openLine)
	end
	theSeed.teleport(user, landing)
end

local function leatherPicked(instance: Instance, user: User, itemId: number)
	local rule = floors.floor[kLeather]
	if itemId ~= rule.purple and itemId ~= rule.yellow then
		return
	end
	local held = user:itemCount(itemId)
	if held <= rule.goal then
		local line = if itemId == rule.purple then rule.purpleLine else rule.yellowLine
		user:staticScreenMessage(string.format(line, held, rule.goal))
	end
	if itemId == rule.purple and held >= rule.goal then
		instance:clearStage()
	end
end

-- Floor starts, restarts and hooks -----------------------------------------------

local starts: { [number]: (Instance, boolean) -> () } = {
	[kTiers] = startTiers,
	[kBurrows] = function(instance: Instance)
		floorState(instance, kBurrows).kills = {}
	end,
	[kCrystals] = startCrystals,
	[kLion] = spawnGuardian,
	[kFairies] = startFairies,
	[kLedges] = startLedges,
	[kArrows] = startArrows,
}

local function floorOfStage(stage: number): number
	return kFirstFloor + stage - 1
end

local function current(instance: Instance, fieldId: number): number?
	local floor = theSeed.floorOf(fieldId)
	if floor ~= floorOfStage(instance.stage) or stateOf(instance).cleared[floor] then
		return nil
	end
	return floor
end

function floors.onStart(instance: Instance)
	stateOf(instance)
end

function floors.onStageEnter(instance: Instance, user: User, stage: number)
	local floor = floorOfStage(stage)
	local state = stateOf(instance)
	local restart = state.started[floor] == true
	state.started[floor] = true
	state.cleared[floor] = nil
	if restart and floor == kArrows then
		removeSecreta(instance)
	end
	state.floors[floor] = {}
	if restart then
		instance:warpAll(theSeed.fieldOf(floor), kStartPortal)
	end
	local start = starts[floor]
	if start ~= nil then
		start(instance, restart)
	end
end

function floors.onEnter(instance: Instance, user: User, fieldId: number)
	local floor = theSeed.floorOf(fieldId)
	local state = stateOf(instance)
	local key = `{floor}:{user.id}`
	if floor ~= kArrows and floorItems[floor] ~= nil and state.itemsTaken[key] == nil then
		state.itemsTaken[key] = true
		takeFloorItems(instance, floor, user.id)
	end
end

function floors.onStageClear(instance: Instance, stage: number)
	local floor = floorOfStage(stage)
	stateOf(instance).cleared[floor] = true
	if floor == kBurrows then
		instance:cancelTimer(timerName(kBurrows, "wave"))
	elseif floor == kFairies then
		instance:cancelTimer(timerName(kFairies, "fairy"))
	end
	for _, member in instance:members() do
		takeFloorItems(instance, floor, member)
	end
end

function floors.onMobDie(
	instance: Instance,
	templateId: number,
	fieldId: number,
	killerId: number,
	mobId: number,
	x: number,
	y: number,
	rewarded: number
)
	local floor = current(instance, fieldId)
	if floor == nil or rewarded ~= 1 then
		return
	end
	if floor == kAltar and templateId == floors.floor[kAltar].mob then
		countKill(instance, kAltar, floors.floor[kAltar].kills)
	elseif floor == kBurrows then
		burrowKill(instance, templateId)
	elseif floor == kLedges and templateId == floors.floor[kLedges].mob then
		countKill(instance, kLedges, ledgeTotal())
	elseif floor == kFairies then
		fairyKill(instance, templateId, killerId, x, y)
	end
end

function floors.onReactorHit(
	instance: Instance,
	templateId: number,
	name: string,
	fieldId: number,
	characterId: number,
	state: number,
	x: number,
	y: number
)
	local floor = current(instance, fieldId)
	if floor == kBurrows and state == floors.floor[kBurrows].lit then
		lightStruck(instance, characterId)
	elseif floor == kArrows then
		local own = floorState(instance, kArrows)
		if own.arrows ~= nil and own.arrows[name] ~= nil then
			own.arrows[name] = state
		end
	end
end

function floors.onItemDrop(instance: Instance, user: User, reactorTemplateId: number, itemId: number)
	local floor = current(instance, user.fieldId)
	if floor == kAltar and reactorTemplateId == floors.floor[kAltar].altar then
		offer(instance, user.id)
	elseif floor == kCrystals and reactorTemplateId == floors.floor[kCrystals].powderAltar then
		makeCrystal(instance)
	end
end

function floors.onPickUp(instance: Instance, user: User, itemId: number)
	if current(instance, user.fieldId) == kLeather then
		leatherPicked(instance, user, itemId)
	end
end

function floors.onTimer(instance: Instance, name: string)
	local floorText, what = string.match(name, kTimerPattern)
	local floor = tonumber(floorText)
	if floor == nil or what == nil or floor ~= floorOfStage(instance.stage) or stateOf(instance).cleared[floor] then
		return
	end
	if floor == kBurrows and what == "wave" then
		waveHides(instance)
	elseif floor == kFairies and what == "fairy" then
		fairyTick(instance)
	end
end

function floors.onSignal(instance: Instance, name: string, characterId: number, first: any)
	if current(instance, theSeed.fieldOf(kArrows)) ~= kArrows then
		return
	end
	if name == "turn" and type(first) == "number" then
		turnAll(instance, first)
	elseif name == "restart" and (stateOf(instance).restarts[kArrows] or 0) < floors.floor[kArrows].restartMax then
		restartArrows(instance)
	elseif name == "sold" then
		removeSecreta(instance)
	end
end

-- stageEnter_<N> of this stretch: Alicia's line once per climber, the warps inside the floor stay quiet
function floors.enter(user: User, floor: number)
	if floor < kFirstFloor or floor > kLastFloor then
		return
	end
	local run = user.partyQuest
	local greeted = if run ~= nil then run.state.greeted else nil
	local key = `{floor}:{user.id}`
	if greeted ~= nil then
		if greeted[key] then
			return
		end
		greeted[key] = true
	end
	theSeed.enterFloor(user, floor)
end

return floors
