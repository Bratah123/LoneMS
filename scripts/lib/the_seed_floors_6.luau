--!strict
-- Tower of Oz floors 46-50 (event the_seed_6): each floor's rule, its scripts and its hooks
local theSeed = require("lib/the_seed")

local floors = {}

floors.stretch = 6
local kFirstFloor, kLastFloor = theSeed.stretchFloors(floors.stretch)

-- Every tower map's first portal is its spawn point sp
local kStartPortal = 0
local kTimerPattern = "^(%d+):(.+)$"

local kWyverns, kSwitches, kEscort, kShadows, kDorothy = 46, 47, 48, 49, 50

type Point = { x: number, y: number }
type Shadow = { mob: number, name: string }

floors.floor = {
	-- 200 Red, Blue and Dark Wyverns
	[kWyverns] = {
		mobs = { 9309029, 9309030, 9309031 },
		kills = 200,
	},
	-- One of the seven switches pt00-pt06 (rolled per run) brings the Door 9309128 in front of out00
	[kSwitches] = {
		switches = { "pt00", "pt01", "pt02", "pt03", "pt04", "pt05", "pt06" },
		door = 9309128,
		at = { x = 500, y = 185 },
		rightLine = "Something rumbled below! A Door blocks the way out. Break it!",
		wrongLine = "Nothing happened. This switch doesn't work.",
		doneLine = "The Door is broken! The barrier is open.",
	},
	-- Fleta 9309123 walks nodeInfo 54 to 35; after each stop the whole party must be back at her within 30 s
	[kEscort] = {
		fleta = 9309123,
		-- nodeInfo/start, key 54
		at = { x = -1784, y = 258 },
		route = { start = 54, finish = 35 },
		callSeconds = 30,
		pollSeconds = 2,
		nearX = 400,
		nearY = 300,
		startLine = "Fleta knows the way through the invisible paths. Follow her and keep her safe!",
		callLine = "Fleta stopped! Everyone must be back at her side within 30 seconds!",
		gatheredLine = "Everyone is with Fleta. Keep going!",
		lostLine = "Someone didn't come back to Fleta in time. The floor starts over.",
		deadLine = "Fleta has fallen! The floor starts over.",
		doneLine = "Fleta made it through! The barrier is open.",
		earlyLine = "Fleta made it! She needs a moment to catch her breath before the way opens.",
	},
	-- Dorothy's Illusion (2540010) shows a monster; 5 right names clear, a wrong one costs 5 minutes
	[kShadows] = {
		npc = 2540010,
		at = { x = 300, y = 185 },
		goal = 5,
		penaltyMs = 300000,
		-- CUISpeedQuiz init 0xE6B390: type 1 draws Mob/%07d.img/stand/0 (StringPool 2057)
		mobQuiz = 1,
		answerSeconds = 60,
		greetLine = "Nice to meet you. I'm Dorothy, but not Dorothy. Name the monster I show you. Each wrong name costs you five minutes!",
		rightLine = "Correct! %d / %d",
		wrongLine = "Wrong! It was %s. That costs you five minutes.",
		doneLine = "You see clearly. Dorothy waits upstairs. The barrier is open.",
		clearedLine = "You have passed my test. Dorothy is waiting for you.",
		pool = {
			{ mob = 100100, name = "Snail" },
			{ mob = 100101, name = "Blue Snail" },
			{ mob = 130101, name = "Red Snail" },
			{ mob = 1210102, name = "Orange Mushroom" },
			{ mob = 210100, name = "Slime" },
			{ mob = 1210100, name = "Pig" },
			{ mob = 1210101, name = "Ribbon Pig" },
			{ mob = 130100, name = "Stump" },
			{ mob = 1110100, name = "Green Mushroom" },
			{ mob = 2110200, name = "Horny Mushroom" },
			{ mob = 2230101, name = "Zombie Mushroom" },
			{ mob = 2220100, name = "Blue Mushroom" },
			{ mob = 1120100, name = "Octopus" },
			{ mob = 2230102, name = "Wild Boar" },
			{ mob = 3210100, name = "Fire Boar" },
			{ mob = 3210800, name = "Lupin" },
			{ mob = 8130100, name = "Jr. Balrog" },
			{ mob = 2230100, name = "Evil Eye" },
			{ mob = 3230100, name = "Curse Eye" },
			{ mob = 4230100, name = "Cold Eye" },
			{ mob = 5130100, name = "Drake" },
			{ mob = 6130100, name = "Red Drake" },
			{ mob = 3110100, name = "Ligator" },
			{ mob = 5130103, name = "Croco" },
			{ mob = 4230102, name = "Wraith" },
			{ mob = 5120000, name = "Luster Pixie" },
			{ mob = 3230200, name = "Star Pixie" },
			{ mob = 5130101, name = "Stone Golem" },
			{ mob = 6130101, name = "Mushmom" },
			{ mob = 5100000, name = "Jr. Yeti" },
			{ mob = 2130103, name = "Jr. Necki" },
			{ mob = 1130100, name = "Axe Stump" },
			{ mob = 5140000, name = "White Fang" },
			{ mob = 3000005, name = "Brown Teddy" },
			{ mob = 8140000, name = "Lycanthrope" },
			{ mob = 7130100, name = "Tauromacis" },
		} :: { Shadow },
	},
	-- Dorothy 9309207 at (586, 185); Toto and the mirror summons come from her own MobSkill 201
	[kDorothy] = {
		guardian = 9309207,
		summons = { 9309206, 9309208, 9309210, 9309211, 9309212 },
		at = { x = 586, y = 185 },
		doneLine = "Dorothy is defeated! The tower is free.",
	},
}

floors.stages = {
	[kWyverns] = {
		clear = { kind = "killTotal", count = floors.floor[kWyverns].kills, mobs = floors.floor[kWyverns].mobs },
	},
}

-- The guardian floor's lives: Map.wz deathCount 30, per member, the LP 652 count window
floors.lives = {
	count = "field",
	fields = { theSeed.fieldOf(kDorothy) },
	display = "deathCountInfo",
}

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.floors == nil then
		state.floors = {}
		state.started = {}
		state.cleared = {}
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

-- The same floor table seen from a script run by a member, nil outside the run
local function runFloor(user: User, floor: number): ({ [string]: any }?, PartyQuest?)
	local run = user.partyQuest
	if run == nil or user.fieldId ~= theSeed.fieldOf(floor) then
		return nil, nil
	end
	local state = run.state
	if state.floors == nil then
		state.floors = {}
		state.started = {}
		state.cleared = {}
	end
	local found = state.floors[floor]
	if found == nil then
		found = {}
		state.floors[floor] = found
	end
	return found, run
end

local function runCleared(run: PartyQuest, floor: number): boolean
	local cleared = run.state.cleared
	return cleared ~= nil and cleared[floor] == true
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

-- 46F --------------------------------------------------------------------------

local function wyvernKill(instance: Instance, templateId: number)
	local rule = floors.floor[kWyverns]
	if table.find(rule.mobs, templateId) == nil then
		return
	end
	local own = floorState(instance, kWyverns)
	own.kills = (own.kills or 0) + 1
	if own.kills <= rule.kills then
		theSeed.progress(instance, own.kills, rule.kills)
	end
end

-- 47F --------------------------------------------------------------------------

local function startSwitches(instance: Instance)
	local rule = floors.floor[kSwitches]
	local own = floorState(instance, kSwitches)
	own.switch = rule.switches[math.random(1, #rule.switches)]
	own.told = {}
	local field = fieldOf(instance, kSwitches)
	if field ~= nil then
		field:removeMobs(rule.door)
	end
end

local function spawnDoor(instance: Instance)
	local rule = floors.floor[kSwitches]
	local own = floorState(instance, kSwitches)
	local field = fieldOf(instance, kSwitches)
	if own.door ~= nil or field == nil then
		return
	end
	field:removeMobs(rule.door)
	own.door = field:spawnMobs(rule.door, rule.at.x, rule.at.y)[1]
	if own.door == nil then
		own.opened = false
		return
	end
	notice(instance, kSwitches, rule.rightLine)
end

-- s47pt: the right switch brings the Door once; a wrong one says so once per climber
function floors.touchSwitch(user: User, portal: Portal)
	local rule = floors.floor[kSwitches]
	local own, run = runFloor(user, kSwitches)
	if own == nil or run == nil or runCleared(run, kSwitches) or own.door ~= nil or own.switch == nil then
		return
	end
	if portal.name == own.switch then
		if not own.opened then
			own.opened = true
			run:signal("door")
		end
		return
	end
	own.told = own.told or {}
	local key = `{user.id}:{portal.name}`
	if not own.told[key] then
		own.told[key] = true
		user:message(rule.wrongLine)
	end
end

-- 48F --------------------------------------------------------------------------

local function startEscort(instance: Instance)
	local rule = floors.floor[kEscort]
	local own = floorState(instance, kEscort)
	local field = fieldOf(instance, kEscort)
	if field == nil then
		return
	end
	field:removeMobs(rule.fleta)
	local fleta = field:spawnMobs(rule.fleta, rule.at.x, rule.at.y)[1]
	if fleta == nil or field:startEscort(fleta, rule.route) == 0 then
		log(`[TheSeed] 48F: Fleta could not start her walk`)
		return
	end
	own.fleta = fleta
	own.arrived = false
	local minSeconds = field:escortMinTime()
	own.rested = minSeconds <= 0
	if minSeconds > 0 then
		instance:setTimer(timerName(kEscort, "rest"), minSeconds)
	end
	notice(instance, kEscort, rule.startLine)
end

local function finishEscort(instance: Instance)
	local own = floorState(instance, kEscort)
	if own.arrived and own.rested then
		notice(instance, kEscort, floors.floor[kEscort].doneLine)
		instance:clearStage()
	end
end

-- Every living member in 48F stands within reach of Fleta
local function gathered(instance: Instance): boolean
	local rule = floors.floor[kEscort]
	local own = floorState(instance, kEscort)
	local field = fieldOf(instance, kEscort)
	local escort = if field ~= nil and own.fleta ~= nil then field:escortState(own.fleta) else nil
	if field == nil or escort == nil then
		return true
	end
	for _, member in field:users() do
		if member.alive and (math.abs(member.x - escort.x) > rule.nearX or math.abs(member.y - escort.y) > rule.nearY) then
			return false
		end
	end
	return true
end

local function callParty(instance: Instance)
	local rule = floors.floor[kEscort]
	local own = floorState(instance, kEscort)
	if own.calling or gathered(instance) then
		return
	end
	own.calling = true
	notice(instance, kEscort, rule.callLine)
	instance:setTimer(timerName(kEscort, "call"), rule.callSeconds)
	instance:setTimer(timerName(kEscort, "poll"), rule.pollSeconds)
end

local function pollParty(instance: Instance)
	local rule = floors.floor[kEscort]
	local own = floorState(instance, kEscort)
	if not own.calling then
		return
	end
	if gathered(instance) then
		own.calling = false
		instance:cancelTimer(timerName(kEscort, "call"))
		notice(instance, kEscort, rule.gatheredLine)
		return
	end
	instance:setTimer(timerName(kEscort, "poll"), rule.pollSeconds)
end

local function restartEscort(instance: Instance, line: string)
	local own = floorState(instance, kEscort)
	if own.restarting then
		return
	end
	own.restarting = true
	notice(instance, kEscort, line)
	instance:resetStage()
end

local function callTimeUp(instance: Instance)
	local own = floorState(instance, kEscort)
	if not own.calling then
		return
	end
	own.calling = false
	instance:cancelTimer(timerName(kEscort, "poll"))
	if not gathered(instance) then
		restartEscort(instance, floors.floor[kEscort].lostLine)
	end
end

local function escortNode(instance: Instance, mobId: number, arrived: boolean)
	local rule = floors.floor[kEscort]
	local own = floorState(instance, kEscort)
	if own.fleta ~= mobId or own.restarting then
		return
	end
	if arrived then
		own.arrived = true
		own.calling = false
		instance:cancelTimer(timerName(kEscort, "call"))
		instance:cancelTimer(timerName(kEscort, "poll"))
		if not own.rested then
			notice(instance, kEscort, rule.earlyLine)
		end
		finishEscort(instance)
		return
	end
	local field = fieldOf(instance, kEscort)
	local escort = if field ~= nil then field:escortState(mobId) else nil
	if escort ~= nil and escort.stopped then
		callParty(instance)
	end
end

-- 49F --------------------------------------------------------------------------

local function startShadows(instance: Instance)
	local rule = floors.floor[kShadows]
	local field = fieldOf(instance, kShadows)
	if field == nil then
		return
	end
	local placed = field:findNpc(rule.npc)
	if placed ~= 0 then
		field:removeNpc(placed)
	end
	field:spawnNpc(rule.npc, rule.at.x, rule.at.y)
end

local function normalized(text: string): string
	local lowered = string.lower(text)
	lowered = string.gsub(lowered, "[%p]", "")
	lowered = string.gsub(lowered, "%s+", " ")
	return string.match(lowered, "^%s*(.-)%s*$") or ""
end

local function nextShadow(player: { [string]: any }): Shadow
	local pool = floors.floor[kShadows].pool
	player.asked = player.asked or {}
	if #player.asked >= #pool then
		player.asked = {}
	end
	local index = math.random(1, #pool)
	while table.find(player.asked, index) ~= nil do
		index = index % #pool + 1
	end
	table.insert(player.asked, index)
	return pool[index]
end

-- dorosiOn49F: the speed quiz shows a monster to name until 5 are right; no skip
function floors.shadowQuiz(npc: Npc, user: User)
	local rule = floors.floor[kShadows]
	local own, run = runFloor(user, kShadows)
	if own == nil or run == nil then
		npc:sayOk(rule.greetLine)
		return
	end
	if runCleared(run, kShadows) then
		npc:sayOk(rule.clearedLine)
		return
	end
	own.players = own.players or {}
	local player = own.players[user.id]
	if player == nil then
		player = { right = 0 }
		own.players[user.id] = player
		npc:sayNext(rule.greetLine)
	end
	while player.right < rule.goal do
		local shadow = player.shadow or nextShadow(player)
		player.shadow = shadow
		local answer =
			npc:askSpeedQuiz(rule.mobQuiz, shadow.mob, player.right, rule.goal - player.right, rule.answerSeconds)
		if runCleared(run, kShadows) then
			npc:sayOk(rule.clearedLine)
			return
		end
		player.shadow = nil
		if normalized(answer) == normalized(shadow.name) then
			player.right += 1
			if player.right < rule.goal then
				npc:sayNext(string.format(rule.rightLine, player.right, rule.goal))
			end
		else
			user.seed:addTime(-rule.penaltyMs)
			npc:sayNext(string.format(rule.wrongLine, shadow.name))
		end
	end
	run:clearStage()
	npc:sayOk(rule.doneLine)
end

-- 50F --------------------------------------------------------------------------

local function clearDorothyField(instance: Instance)
	local rule = floors.floor[kDorothy]
	local field = fieldOf(instance, kDorothy)
	if field == nil then
		return
	end
	for _, summon in rule.summons do
		field:removeMobs(summon)
	end
	field:removeMobs(rule.guardian)
end

local function startDorothy(instance: Instance)
	local rule = floors.floor[kDorothy]
	clearDorothyField(instance)
	local field = fieldOf(instance, kDorothy)
	if field ~= nil then
		floorState(instance, kDorothy).guardian = field:spawnMobs(rule.guardian, rule.at.x, rule.at.y)[1]
	end
end

-- Hooks ------------------------------------------------------------------------

local starts: { [number]: (Instance) -> () } = {
	[kWyverns] = function(instance: Instance)
		floorState(instance, kWyverns).kills = 0
	end,
	[kSwitches] = startSwitches,
	[kEscort] = startEscort,
	[kShadows] = startShadows,
	[kDorothy] = startDorothy,
}

-- Timers each floor stops on its clear or restart
local floorTimers: { [number]: { string } } = {
	[kEscort] = { "call", "poll", "rest" },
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
	local restart = state.started[floor] == true
	state.started[floor] = true
	state.cleared[floor] = nil
	state.floors[floor] = nil
	for _, what in floorTimers[floor] or {} do
		instance:cancelTimer(timerName(floor, what))
	end
	local start = starts[floor]
	if start ~= nil then
		start(instance)
	end
	if restart then
		instance:warpAll(theSeed.fieldOf(floor), kStartPortal)
	end
end

function floors.onStageClear(instance: Instance, stage: number)
	local floor = floorOfStage(stage)
	stateOf(instance).cleared[floor] = true
	for _, what in floorTimers[floor] or {} do
		instance:cancelTimer(timerName(floor, what))
	end
	local field = fieldOf(instance, floor)
	if floor == kSwitches and field ~= nil then
		field:removeMobs(floors.floor[kSwitches].door)
	elseif floor == kEscort and field ~= nil then
		field:removeMobs(floors.floor[kEscort].fleta)
	elseif floor == kDorothy then
		clearDorothyField(instance)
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
	if floor == kSwitches and templateId == floors.floor[kSwitches].door then
		if floorState(instance, kSwitches).door == mobId then
			notice(instance, kSwitches, floors.floor[kSwitches].doneLine)
			instance:clearStage()
		end
	elseif floor == kEscort and templateId == floors.floor[kEscort].fleta then
		local own = floorState(instance, kEscort)
		if own.fleta == mobId and not own.arrived then
			restartEscort(instance, floors.floor[kEscort].deadLine)
		end
	elseif floor == kDorothy and templateId == floors.floor[kDorothy].guardian then
		if floorState(instance, kDorothy).guardian == mobId then
			notice(instance, kDorothy, floors.floor[kDorothy].doneLine)
			instance:clearStage()
		end
	elseif floor == kWyverns and rewarded == 1 then
		wyvernKill(instance, templateId)
	end
end

function floors.onEscort(instance: Instance, mobId: number, index: number, arrived: any)
	if not stateOf(instance).cleared[kEscort] then
		escortNode(instance, mobId, arrived == 1 or arrived == true)
	end
end

function floors.onTimer(instance: Instance, name: string)
	local floorText, what = string.match(name, kTimerPattern)
	local floor = tonumber(floorText)
	if floor == nil or what == nil or stateOf(instance).cleared[floor] then
		return
	end
	if floor == kEscort and what == "poll" then
		pollParty(instance)
	elseif floor == kEscort and what == "call" then
		callTimeUp(instance)
	elseif floor == kEscort and what == "rest" then
		floorState(instance, kEscort).rested = true
		finishEscort(instance)
	end
end

function floors.onSignal(instance: Instance, name: string, characterId: number)
	if name == "door" and not stateOf(instance).cleared[kSwitches] then
		spawnDoor(instance)
	end
end

-- stageEnter_<N> of this stretch
function floors.enter(user: User, floor: number)
	if floor >= kFirstFloor and floor <= kLastFloor then
		theSeed.enterFloorOnce(user, floor)
	end
end

return floors
