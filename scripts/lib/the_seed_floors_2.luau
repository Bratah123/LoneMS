--!strict
-- Tower of Oz floors 6-14 (event the_seed_2): each floor's rule, its scripts and its hooks
local theSeed = require("lib/the_seed")

local floors = {}

floors.stretch = 2
local kFirstFloor, kLastFloor = theSeed.stretchFloors(floors.stretch)

-- Every tower map's first portal is its spawn point sp
local kStartPortal = 0
local kTimerPattern = "^(%d+):(.+)$"

local kSlimes, kProtect, kLava, kRows, kSpider, kGolems, kTraps, kStone, kShooting = 6, 7, 8, 9, 10, 11, 12, 13, 14

type Point = { x: number, y: number }

floors.floor = {
	-- Score 300: a Slime is worth 1, the King Slime that shows up every 30 s for 10 s is worth 30
	[kSlimes] = {
		slime = 9309001,
		king = 9309127,
		slimePoints = 1,
		kingPoints = 30,
		goal = 300,
		progressStep = 10,
		kingSeconds = 30,
		kingStaySeconds = 10,
		kingSpawns = {
			{ x = 895, y = -742 },
			{ x = 205, y = -562 },
			{ x = 794, y = -1162 },
			{ x = 69, y = -1222 },
			{ x = 395, y = -1402 },
			{ x = 42, y = -922 },
		} :: { Point },
		kingLine = "A King Slime has appeared! It is worth 30 points.",
		progressLine = "Slime points: %d / %d",
	},
	-- Ripley (NPC 2540001) asks for help; then the Injured Adventurer 9309124 must outlive 18 Lupin waves
	[kProtect] = {
		npc = 2540001,
		adventurer = 9309124,
		lupins = { 9309002, 9309125 },
		at = { x = -855, y = 2318 },
		sides = {
			left = { { x = -1450, y = 2318 } },
			right = { { x = -260, y = 2318 } },
			both = { { x = -1450, y = 2318 }, { x = -260, y = 2318 } },
		},
		-- The wave order of the floor: right 4, left 3, right 3, left 3, right 3, both 2
		waves = {
			"right", "right", "right", "right",
			"left", "left", "left",
			"right", "right", "right",
			"left", "left", "left",
			"right", "right", "right",
			"both", "both",
		},
		waveSize = 6,
		waveSeconds = 8,
		waveLine = "Wave %d / %d: the Lupins come from the %s!",
		lostLine = "If you can't save the wounded guy, I don't know if I have the heart to let you continue. Try again!",
		savedLine = "Every wave is beaten! Ripley is safe.",
		thanksLine = "Thank you for coming to help.",
		helpLine = "Please help me!",
		askLine = "Please help me! The monkeys...The monkeys attacked me! Will you keep them away from me?",
	},
	-- 100 Volcano Bugs; Volcano Eruption 9309126 bursts out of the ground on a timer
	[kLava] = {
		bugs = { 9309044, 9309045 },
		kills = 100,
		eruption = 9309126,
		eruptionSeconds = 6,
		eruptionsPerBurst = 2,
		vents = {
			{ x = 250, y = 2025 },
			{ x = 600, y = 2025 },
			{ x = 1800, y = 2025 },
			{ x = 2200, y = 2025 },
			{ x = 1000, y = 1845 },
			{ x = 1300, y = 1785 },
			{ x = 1400, y = 1545 },
			{ x = 1300, y = 525 },
		} :: { Point },
	},
	-- 11 rows of 4 portals pt<row>_<col>, one right per row, rolled per run; a wrong one goes back up
	[kRows] = {
		rows = 11,
		columns = 4,
		top = "in00",
		finish = "ptOut",
		-- "A used portal will leave traces": the effect obj ans<row>_<col> above each portal
		trace = "ans%d_%d",
		traceShown = 1,
		rightLine = "Correct! On to row %d.",
		wrongLine = "Wrong portal! Back to the top.",
		doneLine = "You found the way down! The barrier is open.",
	},
	-- The Giant Spider 9309201 at (1025, 155); the floor's deathCount gives each member 3 lives
	[kSpider] = {
		guardian = 9309201,
		at = { x = 1025, y = 155 },
	},
	[kGolems] = {
		golems = { 9309102, 9309103 },
		kills = 300,
	},
	-- One of trap00 / trap01 and one of trap02-04 is real, rolled per run; the rest send back a part
	[kTraps] = {
		parts = {
			{ traps = { "trap00", "trap01" }, checkpoint = "in01" },
			{ traps = { "trap02", "trap03", "trap04" }, checkpoint = "in03" },
		},
		checkpoints = {
			{ portal = "in00", x = -1826 },
			{ portal = "in01", x = -1081 },
			{ portal = "in02", x = -154 },
			{ portal = "in03", x = 808 },
			{ portal = "in04", x = 2027 },
		},
		passLine = "You got through, nice job! Keep going!",
		failLine = "Wrong way! You got sent back to the checkpoint.",
		reachedLine = "You made it! The barrier is down, step in again to go on.",
	},
	-- Fleta (NPC 2540004) starts the defense; 80 kills of 85 before more than 5 reach the Stone of Magic
	[kStone] = {
		npc = 2540004,
		npcAt = { x = -1550, y = 270 },
		waves = {
			{ mobs = { 9309048 }, size = 15 },
			{ mobs = { 9309049 }, size = 15 },
			{ mobs = { 9309104 }, size = 15 },
			{ mobs = { 9309105 }, size = 15 },
			{ mobs = { 9309048, 9309049, 9309104, 9309105 }, size = 25 },
		},
		mobs = { 9309048, 9309049, 9309104, 9309105 },
		kills = 80,
		maxLeaks = 5,
		waveSeconds = 40,
		spawnX = { 1000, 2000, 3000, 4000 },
		spawnY = 270,
		-- Effect/BasicEff.img/ObtacleAtom 5 green and 6 blue meteors, the green ones three times as often
		orbs = {
			{ type = 5, radius = 20, damagePercent = 70 },
			{ type = 5, radius = 20, damagePercent = 70 },
			{ type = 5, radius = 20, damagePercent = 70 },
			{ type = 6, radius = 40, damagePercent = 100 },
		},
		orbSeconds = 3,
		orbsPerFall = 6,
		orbMinX = -2100,
		orbMaxX = 4600,
		orbSkyY = -600,
		orbFloorY = 270,
		orbMinSpeed = 200,
		orbMaxSpeed = 350,
		orbStagger = 250,
		orbSpeedFactor = 1,
		orbStraightDown = 0,
		waveLine = "Wave %d / %d is coming! Stop them before they reach the Stone of Magic!",
		leakLine = "%d monsters reached the Stone of Magic! (%d / %d)",
		brokenLine = "Too many monsters reached the Stone of Magic. The defense starts over!",
		idleLine = "What is it? Hurry up and spill it!",
		busyLine = "Hmph! This is easier than having mushroom soup.",
		askLine = "What is it? Hurry up and spill it! The monsters are after the Stone of Magic. Defeat them before they reach it. Ready?",
	},
	-- One shooter at a time in 992014001: 15 targets (10 x 9309116, 5 x 9309117) with 20 bullets in 30 s
	[kShooting] = {
		intro = 992014000,
		room = 992014001,
		clearRoom = 992014002,
		targets = {
			{ mob = 9309116, points = { { x = -300, y = -145 }, { x = 300, y = -145 }, { x = 0, y = 35 }, { x = -300, y = 155 }, { x = 300, y = 155 } }, each = 2 },
			{ mob = 9309117, points = { { x = -200, y = 335 }, { x = 0, y = 335 }, { x = 200, y = 335 }, { x = -350, y = 335 }, { x = 350, y = 335 } }, each = 1 },
		},
		goal = 15,
		ammo = 20,
		-- Etc/MinigameClient.img/FPSMode/GunSpec/shotgun and Effect/CameraMove.img/shotgun
		gun = "shotgun",
		camera = "shotgun",
		mobsPerShot = 1,
		shotDelayMs = 1000,
		rect = { left = -25, top = -25, right = 25, bottom = 25 },
		turnDelaySeconds = 3,
		waitLine = "Wait here. I'll send you in when the room is free.",
		turnLine = "Your turn! Shoot every target before your bullets or your time run out.",
		missLine = "Not this time. Get back in line and try again!",
		wonLine = "Nice shooting! The way up is open.",
	},
}

floors.checkpoints = {
	[theSeed.fieldOf(kTraps)] = floors.floor[kTraps].checkpoints,
}

floors.stages = {
	[kLava] = { clear = { kind = "killTotal", count = floors.floor[kLava].kills, mobs = floors.floor[kLava].bugs } },
	[kSpider] = { clear = { kind = "killCount", mobs = { [floors.floor[kSpider].guardian] = 1 } } },
	[kGolems] = { clear = { kind = "killTotal", count = floors.floor[kGolems].kills, mobs = floors.floor[kGolems].golems } },
	[kStone] = { clear = { kind = "killTotal", count = floors.floor[kStone].kills, mobs = floors.floor[kStone].mobs } },
}

-- The guardian floor's lives: Map.wz deathCount, per member, the LP 652 count window
floors.lives = {
	count = "field",
	fields = { theSeed.fieldOf(kSpider) },
	display = "deathCountInfo",
}

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.floors == nil then
		state.floors = {}
		state.started = {}
		state.cleared = {}
		state.checkpoints = floors.checkpoints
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

local function crossedStep(before: number, after: number, step: number): boolean
	return math.floor(before / step) ~= math.floor(after / step)
end

local function countKill(instance: Instance, floor: number, goal: number)
	local own = floorState(instance, floor)
	own.kills = (own.kills or 0) + 1
	if own.kills <= goal then
		theSeed.progress(instance, own.kills, goal)
	end
end

-- The NPC a floor shows, spawned once per run and hidden or shown after that
local function showNpc(instance: Instance, floor: number, npc: number, at: Point, view: boolean)
	local fieldId = theSeed.fieldOf(floor)
	local field = instance:field(fieldId)
	if field == nil then
		return
	end
	if field:findNpc(npc) == 0 then
		if view then
			field:spawnNpc(npc, at.x, at.y)
		end
		return
	end
	instance:npcShow(fieldId, npc, view)
end

-- 6F --------------------------------------------------------------------------

local function startSlimes(instance: Instance)
	floorState(instance, kSlimes).score = 0
	instance:setTimer(timerName(kSlimes, "king"), floors.floor[kSlimes].kingSeconds)
end

local function spawnKing(instance: Instance)
	local rule = floors.floor[kSlimes]
	local point = rule.kingSpawns[math.random(#rule.kingSpawns)]
	instance:spawnMobs(theSeed.fieldOf(kSlimes), rule.king, point.x, point.y)
	notice(instance, kSlimes, rule.kingLine)
	instance:setTimer(timerName(kSlimes, "kingGone"), rule.kingStaySeconds)
	instance:setTimer(timerName(kSlimes, "king"), rule.kingSeconds)
end

local function removeKing(instance: Instance)
	local field = fieldOf(instance, kSlimes)
	if field ~= nil then
		field:removeMobs(floors.floor[kSlimes].king)
	end
end

local function slimeKill(instance: Instance, templateId: number)
	local rule = floors.floor[kSlimes]
	local points = if templateId == rule.king then rule.kingPoints elseif templateId == rule.slime then rule.slimePoints else 0
	if points == 0 then
		return
	end
	local own = floorState(instance, kSlimes)
	local before = own.score or 0
	local after = before + points
	own.score = after
	if crossedStep(before, after, rule.progressStep) or after >= rule.goal then
		instance:message(0, string.format(rule.progressLine, math.min(after, rule.goal), rule.goal))
	end
	if after >= rule.goal then
		instance:clearStage()
	end
end

-- 7F --------------------------------------------------------------------------

local function startProtect(instance: Instance)
	local rule = floors.floor[kProtect]
	local own = floorState(instance, kProtect)
	own.phase = "waiting"
	own.wave = 0
	local field = fieldOf(instance, kProtect)
	if field ~= nil then
		field:setMobRespawn(false)
	end
	instance:cancelTimer(timerName(kProtect, "wave"))
	instance:removeMobs(theSeed.fieldOf(kProtect))
	showNpc(instance, kProtect, rule.npc, rule.at, true)
end

local function spawnWave(instance: Instance)
	local rule = floors.floor[kProtect]
	local own = floorState(instance, kProtect)
	if own.phase ~= "defending" or own.wave >= #rule.waves then
		return
	end
	own.wave += 1
	local side = rule.waves[own.wave]
	local points = rule.sides[side]
	local fieldId = theSeed.fieldOf(kProtect)
	for index = 1, rule.waveSize do
		local point = points[(index - 1) % #points + 1]
		instance:spawnMobs(fieldId, rule.lupins[(index - 1) % #rule.lupins + 1], point.x, point.y)
	end
	instance:message(0, string.format(rule.waveLine, own.wave, #rule.waves, side))
	if own.wave < #rule.waves then
		instance:setTimer(timerName(kProtect, "wave"), rule.waveSeconds)
	end
end

local function startDefending(instance: Instance)
	local rule = floors.floor[kProtect]
	local own = floorState(instance, kProtect)
	if own.phase ~= "waiting" then
		return
	end
	own.phase = "defending"
	showNpc(instance, kProtect, rule.npc, rule.at, false)
	instance:spawnMobs(theSeed.fieldOf(kProtect), rule.adventurer, rule.at.x, rule.at.y)
	spawnWave(instance)
end

local function lupinsLeft(instance: Instance): number
	local left = 0
	for _, lupin in floors.floor[kProtect].lupins do
		left += instance:mobCount(theSeed.fieldOf(kProtect), lupin)
	end
	return left
end

local function protectKill(instance: Instance, templateId: number)
	local rule = floors.floor[kProtect]
	local own = floorState(instance, kProtect)
	if own.phase ~= "defending" then
		return
	end
	if templateId == rule.adventurer then
		own.phase = "lost"
		notice(instance, kProtect, rule.lostLine)
		instance:resetStage()
		return
	end
	if own.wave >= #rule.waves and lupinsLeft(instance) == 0 then
		own.phase = "saved"
		instance:removeMobs(theSeed.fieldOf(kProtect))
		showNpc(instance, kProtect, rule.npc, rule.at, true)
		notice(instance, kProtect, rule.savedLine)
		instance:clearStage()
	end
end

-- injuryMan: Ripley asks for help, and the defense starts when a member agrees
function floors.ripley(npc: Npc, user: User)
	local run = user.partyQuest
	local own = run and run.state.floors and run.state.floors[kProtect]
	local rule = floors.floor[kProtect]
	if run == nil or own == nil or theSeed.floorOf(user.fieldId) ~= kProtect then
		npc:sayOk(rule.thanksLine)
		return
	end
	if own.phase ~= "waiting" then
		npc:sayOk(if own.phase == "saved" then rule.thanksLine else rule.helpLine)
		return
	end
	if npc:askYesNo(rule.askLine) then
		run:signal("protect")
	end
end

-- 8F --------------------------------------------------------------------------

local function startLava(instance: Instance)
	floorState(instance, kLava).kills = 0
	instance:setTimer(timerName(kLava, "erupt"), floors.floor[kLava].eruptionSeconds)
end

local function erupt(instance: Instance)
	local rule = floors.floor[kLava]
	local fieldId = theSeed.fieldOf(kLava)
	local field = instance:field(fieldId)
	if field == nil then
		return
	end
	field:removeMobs(rule.eruption)
	for _ = 1, rule.eruptionsPerBurst do
		local vent = rule.vents[math.random(#rule.vents)]
		instance:spawnMobs(fieldId, rule.eruption, vent.x, vent.y)
	end
	instance:setTimer(timerName(kLava, "erupt"), rule.eruptionSeconds)
end

-- 9F --------------------------------------------------------------------------

local function startRows(instance: Instance)
	local rule = floors.floor[kRows]
	local answers = {}
	for row = 1, rule.rows do
		answers[row] = math.random(rule.columns)
	end
	floorState(instance, kRows).answers = answers
end

-- stage9ptPuzzle: pt<row>_<col> leads one row down when right, back to the top when wrong
function floors.pickRow(user: User, portal: Portal)
	local rule = floors.floor[kRows]
	local run = user.partyQuest
	local own = run and run.state.floors and run.state.floors[kRows]
	local rowText, columnText = string.match(portal.name, "^pt(%d+)_(%d+)$")
	local row, column = tonumber(rowText), tonumber(columnText)
	if run == nil or own == nil or own.answers == nil or row == nil or column == nil then
		return
	end
	if row < 1 or row > rule.rows or column < 1 or column > rule.columns then
		return
	end
	run:signal("trace", row, column)
	if own.answers[row] ~= column then
		user:message(rule.wrongLine)
		theSeed.teleport(user, rule.top)
		return
	end
	if row == rule.rows then
		run:clearStage()
		user:message(rule.doneLine)
		theSeed.teleport(user, rule.finish)
		return
	end
	user:message(string.format(rule.rightLine, row + 1))
	theSeed.teleport(user, string.format("pt%02d_%d", row + 1, column))
end

-- 10F -------------------------------------------------------------------------

local function startSpider(instance: Instance)
	local rule = floors.floor[kSpider]
	local fieldId = theSeed.fieldOf(kSpider)
	instance:removeMobs(fieldId)
	instance:spawnMobs(fieldId, rule.guardian, rule.at.x, rule.at.y)
end

-- 12F -------------------------------------------------------------------------

local function startTraps(instance: Instance)
	local real = {}
	for index, part in floors.floor[kTraps].parts do
		real[index] = part.traps[math.random(#part.traps)]
	end
	local own = floorState(instance, kTraps)
	own.real = real
	own.passed = {}
end

-- stage12trap00-04: the real trap of a part lets the climber through, a false one sends back a part
function floors.trap(user: User, portal: Portal)
	local rule = floors.floor[kTraps]
	local run = user.partyQuest
	local own = run and run.state.floors and run.state.floors[kTraps]
	if run == nil or own == nil or own.real == nil then
		return
	end
	for index, part in rule.parts do
		if table.find(part.traps, portal.name) ~= nil then
			if own.real[index] == portal.name then
				local key = `{user.id}:{portal.name}`
				if own.passed[key] == nil then
					own.passed[key] = true
					user:message(rule.passLine)
				end
			else
				user:message(rule.failLine)
				theSeed.teleport(user, part.checkpoint)
			end
			return
		end
	end
end

-- 13F -------------------------------------------------------------------------

local function stoneMobsLeft(instance: Instance, mobs: { number }): number
	local left = 0
	for _, mob in mobs do
		left += instance:mobCount(theSeed.fieldOf(kStone), mob)
	end
	return left
end

local function startStone(instance: Instance)
	local rule = floors.floor[kStone]
	local own = floorState(instance, kStone)
	own.phase = "waiting"
	own.wave = 0
	own.leaks = 0
	own.kills = 0
	instance:cancelTimer(timerName(kStone, "wave"))
	instance:removeMobs(theSeed.fieldOf(kStone))
	showNpc(instance, kStone, rule.npc, rule.npcAt, true)
end

local function spawnStoneWave(instance: Instance)
	local rule = floors.floor[kStone]
	local own = floorState(instance, kStone)
	own.wave += 1
	local wave = rule.waves[own.wave]
	if wave == nil then
		return
	end
	local fieldId = theSeed.fieldOf(kStone)
	for index = 1, wave.size do
		local mob = wave.mobs[(index - 1) % #wave.mobs + 1]
		local x = rule.spawnX[(index - 1) % #rule.spawnX + 1]
		instance:spawnMobs(fieldId, mob, x, rule.spawnY)
	end
	instance:message(0, string.format(rule.waveLine, own.wave, #rule.waves))
	instance:setTimer(timerName(kStone, "wave"), rule.waveSeconds)
end

-- A wave still standing when its time is up has reached the stone
local function endStoneWave(instance: Instance)
	local rule = floors.floor[kStone]
	local own = floorState(instance, kStone)
	local wave = rule.waves[own.wave]
	if own.phase ~= "defending" or wave == nil then
		return
	end
	local leaked = stoneMobsLeft(instance, wave.mobs)
	if leaked > 0 then
		local field = fieldOf(instance, kStone)
		if field ~= nil then
			for _, mob in wave.mobs do
				field:removeMobs(mob)
			end
		end
		own.leaks += leaked
		instance:message(0, string.format(rule.leakLine, leaked, own.leaks, rule.maxLeaks))
	end
	if own.leaks > rule.maxLeaks then
		own.phase = "broken"
		notice(instance, kStone, rule.brokenLine)
		instance:resetStage()
		return
	end
	if own.wave < #rule.waves then
		spawnStoneWave(instance)
	end
end

local function startDefense(instance: Instance)
	local rule = floors.floor[kStone]
	local own = floorState(instance, kStone)
	if own.phase ~= "waiting" then
		return
	end
	own.phase = "defending"
	showNpc(instance, kStone, rule.npc, rule.npcAt, false)
	spawnStoneWave(instance)
end

local function stoneKill(instance: Instance, templateId: number)
	local rule = floors.floor[kStone]
	local own = floorState(instance, kStone)
	if own.phase ~= "defending" or table.find(rule.mobs, templateId) == nil then
		return
	end
	countKill(instance, kStone, rule.kills)
	local wave = rule.waves[own.wave]
	if wave ~= nil and own.wave < #rule.waves and stoneMobsLeft(instance, wave.mobs) == 0 then
		instance:cancelTimer(timerName(kStone, "wave"))
		spawnStoneWave(instance)
	end
end

local function dropOrbs(instance: Instance)
	local rule = floors.floor[kStone]
	if stateOf(instance).cleared[kStone] then
		return
	end
	local atoms = {}
	for index = 1, rule.orbsPerFall do
		local orb = rule.orbs[math.random(#rule.orbs)]
		table.insert(atoms, {
			type = orb.type,
			x = math.random(rule.orbMinX, rule.orbMaxX),
			y = rule.orbSkyY,
			speed = math.random(rule.orbMinSpeed, rule.orbMaxSpeed),
			speedFactor = rule.orbSpeedFactor,
			radius = orb.radius,
			damagePercent = orb.damagePercent,
			delay = (index - 1) * rule.orbStagger,
			distance = rule.orbFloorY - rule.orbSkyY,
			angle = rule.orbStraightDown,
		})
	end
	instance:createObstacleAtoms(theSeed.fieldOf(kStone), atoms)
	instance:setTimer(timerName(kStone, "orbs"), rule.orbSeconds)
end

-- stage13npc: Fleta starts the defense of the stone
function floors.fleta(npc: Npc, user: User)
	local run = user.partyQuest
	local own = run and run.state.floors and run.state.floors[kStone]
	local rule = floors.floor[kStone]
	if run == nil or own == nil or theSeed.floorOf(user.fieldId) ~= kStone then
		npc:sayOk(rule.idleLine)
		return
	end
	if own.phase ~= "waiting" then
		npc:sayOk(rule.busyLine)
		return
	end
	if npc:askYesNo(rule.askLine) then
		run:signal("defend")
	end
end

-- stageEnter_SetObstacle: the orbs start falling on 13F's first entry
function floors.setObstacle(user: User)
	local run = user.partyQuest
	if run ~= nil then
		run:signal("orbs")
	end
end

-- 14F -------------------------------------------------------------------------

local function shootingState(instance: Instance): { [string]: any }
	local own = floorState(instance, kShooting)
	if own.queue == nil then
		own.queue = {}
	end
	return own
end

local function nextShooter(instance: Instance)
	local rule = floors.floor[kShooting]
	local own = shootingState(instance)
	if stateOf(instance).cleared[kShooting] then
		own.queue = {}
		return
	end
	if own.shooter ~= nil then
		return
	end
	local members = instance:members()
	while #own.queue > 0 do
		local characterId = table.remove(own.queue, 1)
		if table.find(members, characterId) ~= nil then
			own.shooter = characterId
			instance:message(characterId, rule.turnLine)
			instance:warp(characterId, rule.room)
			return
		end
	end
end

local function queueShooter(instance: Instance, characterId: number)
	local rule = floors.floor[kShooting]
	local own = shootingState(instance)
	if stateOf(instance).cleared[kShooting] then
		instance:warp(characterId, rule.clearRoom)
		return
	end
	if own.shooter == characterId or table.find(own.queue, characterId) ~= nil then
		return
	end
	table.insert(own.queue, characterId)
	if own.shooter ~= nil then
		instance:message(characterId, rule.waitLine)
	end
	instance:setTimer(timerName(kShooting, "turn"), rule.turnDelaySeconds)
end

local function armTargets(instance: Instance, user: User)
	local rule = floors.floor[kShooting]
	local own = shootingState(instance)
	if own.shooter ~= user.id then
		instance:warp(user.id, rule.intro)
		return
	end
	instance:removeMobs(rule.room)
	for _, target in rule.targets do
		for _, point in target.points do
			instance:spawnMobs(rule.room, target.mob, point.x, point.y, target.each)
		end
	end
end

local function shotOutcome(instance: Instance, characterId: number, result: string)
	local rule = floors.floor[kShooting]
	local own = shootingState(instance)
	if own.shooter ~= characterId then
		return
	end
	own.shooter = nil
	instance:removeMobs(rule.room)
	if result == "won" then
		instance:warp(characterId, rule.clearRoom)
	else
		instance:message(characterId, rule.missLine)
		instance:warp(characterId, rule.intro)
	end
	instance:setTimer(timerName(kShooting, "turn"), rule.turnDelaySeconds)
end

-- stageEnter_14: the intro room puts each arrival in line for the shooting room
function floors.enterIntro(user: User)
	theSeed.enterFloor(user, kShooting)
	local run = user.partyQuest
	if run ~= nil then
		run:signal("queue")
	end
end

-- stageEnterFPS_14: the shooter who just came in takes the gun
function floors.armShooter(user: User, field: Field)
	local rule = floors.floor[kShooting]
	field:setGun(rule.gun, rule.camera, rule.ammo, rule.mobsPerShot, rule.shotDelayMs, rule.rect, rule.goal)
end

-- stageEnter_14clear: the clear room, where out00 leads on
function floors.enterClearRoom(user: User)
	theSeed.say(user, floors.floor[kShooting].wonLine)
end

-- Floor starts, restarts and hooks -----------------------------------------------

local starts: { [number]: (Instance) -> () } = {
	[kSlimes] = startSlimes,
	[kProtect] = startProtect,
	[kLava] = startLava,
	[kRows] = startRows,
	[kSpider] = startSpider,
	[kGolems] = function(instance: Instance)
		floorState(instance, kGolems).kills = 0
	end,
	[kTraps] = startTraps,
	[kStone] = function(instance: Instance)
		startStone(instance)
		floorState(instance, kStone).orbs = true
		dropOrbs(instance)
	end,
}

-- Floors cleared by reaching out00: the first touch clears, the next one goes through
local reachFloors: { [number]: string } = {
	[kTraps] = floors.floor[kTraps].reachedLine,
}

-- Timers each floor stops on its clear
local floorTimers: { [number]: { string } } = {
	[kSlimes] = { "king", "kingGone" },
	[kProtect] = { "wave" },
	[kLava] = { "erupt" },
	[kStone] = { "wave", "orbs" },
}

local function floorOfStage(stage: number): number
	return kFirstFloor + stage - 1
end

function floors.onStart(instance: Instance)
	stateOf(instance)
end

function floors.onStageEnter(instance: Instance, user: User, stage: number)
	local floor = floorOfStage(stage)
	local state = stateOf(instance)
	if floor == kShooting then
		state.started[floor] = true
		instance:clearStage()
		return
	end
	local restart = state.started[floor] == true
	state.started[floor] = true
	state.cleared[floor] = nil
	state.floors[floor] = nil
	local start = starts[floor]
	if start ~= nil then
		start(instance)
	end
	if reachFloors[floor] ~= nil then
		instance:openPortal(theSeed.fieldOf(floor), "out00")
	end
	if restart then
		instance:warpAll(theSeed.fieldOf(floor), kStartPortal)
	end
end

function floors.onEnter(instance: Instance, user: User, fieldId: number)
	if fieldId == floors.floor[kShooting].room then
		armTargets(instance, user)
	end
end

function floors.onLeave(instance: Instance, characterId: number, fieldId: number)
	local rule = floors.floor[kShooting]
	if fieldId ~= rule.room then
		return
	end
	local own = shootingState(instance)
	if own.shooter == characterId then
		own.shooter = nil
		instance:removeMobs(rule.room)
		instance:setTimer(timerName(kShooting, "turn"), rule.turnDelaySeconds)
	end
end

function floors.onStageClear(instance: Instance, stage: number)
	local floor = floorOfStage(stage)
	stateOf(instance).cleared[floor] = true
	for _, what in floorTimers[floor] or {} do
		instance:cancelTimer(timerName(floor, what))
	end
	if floor == kSlimes then
		removeKing(instance)
	elseif floor == kLava then
		local field = fieldOf(instance, kLava)
		if field ~= nil then
			field:removeMobs(floors.floor[kLava].eruption)
		end
	elseif floor == kProtect or floor == kSpider or floor == kStone then
		instance:removeMobs(theSeed.fieldOf(floor))
		if floor == kStone then
			instance:clearObstacleAtoms(theSeed.fieldOf(kStone))
		end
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
	local floor = theSeed.floorOf(fieldId)
	if stateOf(instance).cleared[floor] then
		return
	end
	if floor == kProtect then
		protectKill(instance, templateId)
		return
	end
	if rewarded ~= 1 then
		return
	end
	if floor == kSlimes then
		slimeKill(instance, templateId)
	elseif floor == kLava and table.find(floors.floor[kLava].bugs, templateId) ~= nil then
		countKill(instance, kLava, floors.floor[kLava].kills)
	elseif floor == kGolems and table.find(floors.floor[kGolems].golems, templateId) ~= nil then
		countKill(instance, kGolems, floors.floor[kGolems].kills)
	elseif floor == kStone then
		stoneKill(instance, templateId)
	end
end

function floors.onTimer(instance: Instance, name: string)
	local floorText, what = string.match(name, kTimerPattern)
	local floor = tonumber(floorText)
	if floor == nil or what == nil then
		return
	end
	if floor == kShooting and what == "turn" then
		nextShooter(instance)
		return
	end
	if stateOf(instance).cleared[floor] then
		return
	end
	if floor == kSlimes and what == "king" then
		spawnKing(instance)
	elseif floor == kSlimes and what == "kingGone" then
		removeKing(instance)
	elseif floor == kProtect and what == "wave" then
		spawnWave(instance)
	elseif floor == kLava and what == "erupt" then
		erupt(instance)
	elseif floor == kStone and what == "wave" then
		endStoneWave(instance)
	elseif floor == kStone and what == "orbs" then
		dropOrbs(instance)
	end
end

function floors.onSignal(instance: Instance, name: string, characterId: number, first: any, second: any)
	if name == "protect" then
		startDefending(instance)
	elseif name == "defend" then
		startDefense(instance)
	elseif name == "orbs" then
		local own = floorState(instance, kStone)
		if not own.orbs then
			own.orbs = true
			dropOrbs(instance)
		end
	elseif name == "trace" and type(first) == "number" and type(second) == "number" then
		local rule = floors.floor[kRows]
		if first >= 1 and first <= rule.rows and second >= 1 and second <= rule.columns then
			instance:setObjectState(theSeed.fieldOf(kRows), string.format(rule.trace, first, second), rule.traceShown)
		end
	elseif name == "queue" then
		queueShooter(instance, characterId)
	elseif name == "fps" and type(first) == "string" then
		shotOutcome(instance, characterId, first)
	end
end

function floors.exitCheck(instance: Instance, stage: number, characterId: number): string?
	local floor = floorOfStage(stage)
	local line = reachFloors[floor]
	if line == nil or stateOf(instance).cleared[floor] then
		return nil
	end
	instance:clearStage()
	instance:message(characterId, line)
	return "portalClosed"
end

-- stageEnter_<N> of this stretch
function floors.enter(user: User, floor: number)
	if floor >= kFirstFloor and floor <= kLastFloor then
		theSeed.enterFloor(user, floor)
	end
end

return floors
