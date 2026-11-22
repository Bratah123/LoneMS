--!strict
-- Tower of Oz floors 1-4 (event the_seed_1): each floor's rule, its scripts and its hooks
local direction = require("lib/direction")
local theSeed = require("lib/the_seed")

local floors = {}

floors.stretch = 1
local kFirstFloor, kLastFloor = theSeed.stretchFloors(floors.stretch)

-- Every tower map's first portal is its spawn point sp
local kStartPortal = 0
local kTimerPattern = "^(%d+):(.+)$"

local kOverload, kPath, kDuel, kBalance = 1, 2, 3, 4

floors.floor = {
	-- 100 Ancient Blue / Purple Slimes, or 50,000,000 damage, overload the barrier
	[kOverload] = {
		mobs = { 9309046, 9309047 },
		kills = 100,
		damage = 50000000,
	},
	-- Reactors 9260016 "0"-"29" mark the invisible steps; state 1 shows a step
	[kPath] = {
		sections = {
			{ hint = "hint00", first = 0, last = 11 },
			{ hint = "hint01", first = 12, last = 18 },
			{ hint = "hint02", first = 19, last = 29 },
		},
		-- The camera visits each step in order (speed in px per second) and holds on it
		tour = { cameraSpeed = 300, holdMs = 300, homeSpeed = 600, failsafeSecondsPerStep = 2 },
		-- Reactor.wz 9260016 state 1: a 300 ms frame, then 1800 ms fading to nothing
		stepAnimationMs = 2100,
		lit = 1,
		dark = 0,
		checkpoints = {
			{ portal = "go_hint00", x = -199 },
			{ portal = "go_hint01", x = 1142 },
			{ portal = "go_hint02", x = 2038 },
		},
		shownLine = "Watch closely! I'll light the path for a moment.",
		litLine = "I'm already showing someone this part of the path. Watch with them!",
		reachedLine = "You made it across! The barrier is down, step in again to go on.",
	},
	-- Hold 1,000 Ancient Turtle Eggs; the duel of Ripley, Secreta and Fleta pays a winning bet twice
	[kDuel] = {
		eggs = { 4009237, 4009238 },
		goal = 1000,
		duelSeconds = 120,
		markerSeconds = 10,
		payout = 2,
		shown = 1,
		hidden = 0,
		duelists = {
			{ npc = 2540012, name = "Ripley", win = "win2540012", lose = "lose2540012" },
			{ npc = 2540013, name = "Secreta", win = "win2540013", lose = "lose2540013" },
			{ npc = 2540014, name = "Fleta", win = "win2540014", lose = "lose2540014" },
		},
		progressLine = "Eggs held by your party: %d / %d",
		winLine = "%s wins the duel! Bets on %s pay double.",
		paidLine = "Your bet on %s won. You receive %d eggs.",
		lostLine = "Your bet on %s lost.",
	},
	-- Score 300 balance: a Wild Kargo on the named side +5, on the other side -3; the side flips on a timer
	[kBalance] = {
		mob = 9309033,
		goal = 300,
		gain = 5,
		loss = 3,
		splitX = 640,
		flipSeconds = 30,
		landing = { left = "inLeft", right = "inRight" },
		sideLine = "The monsters are now vulnerable on the %s side!",
		lossLine = "That one was on the wrong side! You lost %d balance points.",
		progressLine = "Balance points: %d / %d",
	},
}

floors.checkpoints = {
	[theSeed.fieldOf(kPath)] = floors.floor[kPath].checkpoints,
}

-- The stage overrides theSeed.stretch merges
floors.stages = {
	[kOverload] = {
		clear = { kind = "killTotal", count = floors.floor[kOverload].kills, mobs = floors.floor[kOverload].mobs },
		damage = floors.floor[kOverload].damage,
	},
}

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.floors == nil then
		state.floors = {}
		state.started = {}
		state.cleared = {}
		state.eggsTaken = {}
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

-- 2F --------------------------------------------------------------------------

local function setSection(field: Field, section: { [string]: any }, state: number)
	for index = section.first, section.last do
		field:setReactorState(tostring(index), state)
	end
end

local function startPath(instance: Instance)
	local rule = floors.floor[kPath]
	local own = floorState(instance, kPath)
	own.lit = {}
	local field = fieldOf(instance, kPath)
	for index, section in rule.sections do
		own.lit[index] = false
		instance:cancelTimer(timerName(kPath, `dark{index}`))
		if field ~= nil then
			setSection(field, section, rule.dark)
		end
	end
end

-- A tour cut short by a disconnect or a warp is ended by this timer
local function armPath(instance: Instance, index: number)
	local rule = floors.floor[kPath]
	local section = rule.sections[index]
	if section == nil then
		return
	end
	local steps = section.last - section.first + 1
	instance:setTimer(timerName(kPath, `dark{index}`), steps * rule.tour.failsafeSecondsPerStep)
	instance:message(0, rule.shownLine)
end

local function waitFor(user: User, ms: number): number
	if ms > 0 then
		user:delay(ms)
	end
	return math.max(ms, 0)
end

-- Each step plays its fade once: a step is reset as soon as its animation is over
local function tourSection(user: User, field: Field, section: { [string]: any })
	local rule = floors.floor[kPath]
	local tour = rule.tour
	local litAt: { [number]: number } = {}
	local elapsed = 0
	local nextDark = section.first
	direction.begin(user)
	for index = section.first, section.last do
		local name = tostring(index)
		local step = field:reactorByName(name)
		if step ~= nil then
			elapsed += waitFor(user, user:cameraMove(step.x, step.y, tour.cameraSpeed))
		end
		field:setReactorState(name, rule.lit)
		litAt[index] = elapsed
		elapsed += waitFor(user, tour.holdMs)
		while nextDark < index and elapsed - litAt[nextDark] >= rule.stepAnimationMs do
			field:setReactorState(tostring(nextDark), rule.dark)
			nextDark += 1
		end
	end
	elapsed += waitFor(user, user:cameraBack(tour.homeSpeed))
	waitFor(user, rule.stepAnimationMs - (elapsed - litAt[section.last]))
	direction.finish(user)
end

local function darkenPath(instance: Instance, what: string)
	local index = tonumber(string.match(what, "^dark(%d+)$"))
	local rule = floors.floor[kPath]
	local own = floorState(instance, kPath)
	local field = fieldOf(instance, kPath)
	if index == nil or rule.sections[index] == nil or own.lit == nil then
		return
	end
	own.lit[index] = false
	if field ~= nil then
		setSection(field, rule.sections[index], rule.dark)
	end
end

-- 3F --------------------------------------------------------------------------

local function eggsOf(instance: Instance, characterId: number): number
	local total = 0
	for _, egg in floors.floor[kDuel].eggs do
		total += instance:itemCount(characterId, egg)
	end
	return total
end

local function takeEggs(instance: Instance, characterId: number)
	for _, egg in floors.floor[kDuel].eggs do
		local count = instance:itemCount(characterId, egg)
		if count > 0 then
			instance:takeItem(characterId, egg, count)
		end
	end
end

local function partyEggs(instance: Instance): number
	local total = 0
	for _, member in instance:members() do
		total += eggsOf(instance, member)
	end
	return total
end

local function checkEggs(instance: Instance)
	local rule = floors.floor[kDuel]
	local own = floorState(instance, kDuel)
	local total = partyEggs(instance)
	if total ~= own.shown then
		own.shown = total
		instance:staticScreenMessage(0, string.format(rule.progressLine, math.min(total, rule.goal), rule.goal))
	end
	if total >= rule.goal and not stateOf(instance).cleared[kDuel] then
		instance:clearStage()
	end
end

local function hideMarkers(instance: Instance)
	local rule = floors.floor[kDuel]
	local field = fieldOf(instance, kDuel)
	if field == nil then
		return
	end
	for _, duelist in rule.duelists do
		field:setReactorState(duelist.win, rule.hidden)
		field:setReactorState(duelist.lose, rule.hidden)
	end
end

local function startDuels(instance: Instance)
	local own = floorState(instance, kDuel)
	own.bets = {}
	own.shown = 0
	hideMarkers(instance)
	instance:setTimer(timerName(kDuel, "duel"), floors.floor[kDuel].duelSeconds)
end

local function placeBet(instance: Instance, characterId: number, duelist: number, amount: number)
	local own = floorState(instance, kDuel)
	if amount < 1 then
		return
	end
	local placed = if own.bets ~= nil then own.bets[characterId] else nil
	if
		own.bets == nil
		or stateOf(instance).cleared[kDuel]
		or floors.floor[kDuel].duelists[duelist] == nil
		or (placed ~= nil and placed.duelist ~= duelist)
	then
		instance:giveItem(characterId, floors.floor[kDuel].eggs[1], amount)
		return
	end
	own.bets[characterId] = { duelist = duelist, amount = amount + (if placed ~= nil then placed.amount else 0) }
end

local function runDuel(instance: Instance)
	local rule = floors.floor[kDuel]
	local own = floorState(instance, kDuel)
	local field = fieldOf(instance, kDuel)
	local winner = math.random(#rule.duelists)
	if field ~= nil then
		for index, duelist in rule.duelists do
			field:setReactorState(if index == winner then duelist.win else duelist.lose, rule.shown)
		end
	end
	local name = rule.duelists[winner].name
	instance:message(0, string.format(rule.winLine, name, name))
	for characterId, bet in own.bets or {} do
		local backed = rule.duelists[bet.duelist].name
		if bet.duelist == winner then
			local paid = bet.amount * rule.payout
			instance:giveItem(characterId, rule.eggs[1], paid)
			instance:message(characterId, string.format(rule.paidLine, backed, paid))
		else
			instance:message(characterId, string.format(rule.lostLine, backed))
		end
	end
	own.bets = {}
	instance:setTimer(timerName(kDuel, "markers"), rule.markerSeconds)
	instance:setTimer(timerName(kDuel, "duel"), rule.duelSeconds)
	checkEggs(instance)
end

-- stage3npc0-2: a bet of at most half the eggs held, on one duelist, for the next duel
function floors.bet(npc: Npc, user: User, duelist: number)
	local rule = floors.floor[kDuel]
	local entry = rule.duelists[duelist]
	local run = user.partyQuest
	if entry == nil or run == nil or theSeed.floorOf(user.fieldId) ~= kDuel then
		npc:sayOk("Hmph. I only take bets from climbers.")
		return
	end
	if run.state.cleared ~= nil and run.state.cleared[kDuel] then
		npc:sayOk("The duels are over. Go on up!")
		return
	end
	local bets = run.state.floors and run.state.floors[kDuel] and run.state.floors[kDuel].bets
	if bets ~= nil and bets[user.id] ~= nil then
		npc:sayOk("You already have a bet on this duel. Wait for the result!")
		return
	end
	local held = 0
	for _, egg in rule.eggs do
		held += user:itemCount(egg)
	end
	local most = math.floor(held / 2)
	if most < 1 then
		npc:sayOk("You need some eggs before you can bet on me.")
		return
	end
	local amount = npc:askNumber(
		`I'm {entry.name}. Bet on me and win twice your bet! How many eggs? You may bet up to {most}.`,
		1,
		1,
		most
	)
	if amount < 1 or amount > most then
		return
	end
	local left = amount
	for _, egg in rule.eggs do
		local take = math.min(left, user:itemCount(egg))
		if take > 0 and user:removeItem(egg, take) then
			left -= take
		end
	end
	local placed = amount - left
	if placed < 1 then
		npc:sayOk("You don't seem to have those eggs anymore.")
		return
	end
	run:signal("bet", duelist, placed)
	npc:sayOk(`{placed} eggs on {entry.name}. The next duel decides it!`)
end

-- 4F --------------------------------------------------------------------------

local function namedSide(instance: Instance): string
	return floorState(instance, kBalance).side or "left"
end

local function startBalance(instance: Instance)
	local own = floorState(instance, kBalance)
	own.score = 0
	own.side = "left"
	notice(instance, kBalance, string.format(floors.floor[kBalance].sideLine, own.side))
	instance:setTimer(timerName(kBalance, "flip"), floors.floor[kBalance].flipSeconds)
end

local function flipSide(instance: Instance)
	local own = floorState(instance, kBalance)
	own.side = if own.side == "left" then "right" else "left"
	notice(instance, kBalance, string.format(floors.floor[kBalance].sideLine, own.side))
	instance:setTimer(timerName(kBalance, "flip"), floors.floor[kBalance].flipSeconds)
end

local function sideOf(x: number): string
	return if x < floors.floor[kBalance].splitX then "left" else "right"
end

local function balanceKill(instance: Instance, killerId: number, x: number)
	local rule = floors.floor[kBalance]
	local own = floorState(instance, kBalance)
	local before = own.score or 0
	local after = before
	if sideOf(x) == namedSide(instance) then
		after += rule.gain
	else
		after = math.max(0, before - rule.loss)
		instance:message(killerId, string.format(rule.lossLine, before - after))
	end
	own.score = after
	if after ~= before then
		instance:staticScreenMessage(0, string.format(rule.progressLine, math.min(after, rule.goal), rule.goal))
	end
	if after >= rule.goal then
		instance:cancelTimer(timerName(kBalance, "flip"))
		instance:clearStage()
	end
end

-- stage4trap: a fall into the gorge lands back on the side it was made from
function floors.fallIntoGap(user: User)
	local landing = floors.floor[kBalance].landing
	theSeed.teleport(user, if sideOf(user.x) == "left" then landing.left else landing.right)
end

-- hint00-02 ---------------------------------------------------------------------

-- One viewer per section: the camera follows each step lighting up, the party sees the steps
function floors.showHint(user: User, index: number)
	local run = user.partyQuest
	if run == nil or theSeed.floorOf(user.fieldId) ~= kPath then
		return
	end
	local rule = floors.floor[kPath]
	local section = rule.sections[index]
	local floorStates = run.state.floors
	local own = if floorStates ~= nil then floorStates[kPath] else nil
	if section == nil or own == nil or own.lit == nil then
		return
	end
	if own.lit[index] then
		user:message(rule.litLine)
		return
	end
	own.lit[index] = true
	run:signal("hint", index)
	local field = user.field
	tourSection(user, field, section)
	setSection(field, section, rule.dark)
	own.lit[index] = false
end

-- Floor starts, restarts and hooks -----------------------------------------------

local starts: { [number]: (Instance) -> () } = {
	[kOverload] = function(instance: Instance)
		floorState(instance, kOverload).kills = 0
	end,
	[kPath] = startPath,
	[kDuel] = startDuels,
	[kBalance] = startBalance,
}

-- Floors cleared by reaching out00: the first touch clears, the next one goes through
local reachFloors: { [number]: string } = {
	[kPath] = floors.floor[kPath].reachedLine,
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
	local floor = theSeed.floorOf(fieldId)
	local state = stateOf(instance)
	if (floor == kDuel or floor == kBalance) and state.eggsTaken[`{floor}:{user.id}`] == nil then
		state.eggsTaken[`{floor}:{user.id}`] = true
		takeEggs(instance, user.id)
	end
end

function floors.onStageClear(instance: Instance, stage: number)
	local floor = floorOfStage(stage)
	stateOf(instance).cleared[floor] = true
	if floor == kDuel then
		instance:cancelTimer(timerName(kDuel, "duel"))
	elseif floor == kBalance then
		instance:cancelTimer(timerName(kBalance, "flip"))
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
	if rewarded ~= 1 or stateOf(instance).cleared[floor] then
		return
	end
	-- 1F's kills and damage share one top line, which the stage's damage goal shows
	if floor == kBalance and templateId == floors.floor[kBalance].mob then
		balanceKill(instance, killerId, x)
	end
end

function floors.onPickUp(instance: Instance, user: User, itemId: number)
	if theSeed.floorOf(user.fieldId) == kDuel and table.find(floors.floor[kDuel].eggs, itemId) ~= nil then
		checkEggs(instance)
	end
end

function floors.onTimer(instance: Instance, name: string)
	local floorText, what = string.match(name, kTimerPattern)
	local floor = tonumber(floorText)
	if floor == nil or what == nil or stateOf(instance).cleared[floor] then
		return
	end
	if floor == kPath then
		darkenPath(instance, what)
	elseif floor == kDuel and what == "duel" then
		runDuel(instance)
	elseif floor == kDuel and what == "markers" then
		hideMarkers(instance)
	elseif floor == kBalance and what == "flip" then
		flipSide(instance)
	end
end

function floors.onSignal(instance: Instance, name: string, characterId: number, first: any, second: any)
	if name == "hint" and type(first) == "number" then
		armPath(instance, first)
	elseif name == "bet" and type(first) == "number" and type(second) == "number" then
		placeBet(instance, characterId, first, second)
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
