--!strict
-- Tower of Oz floors 16-24 (event the_seed_3): each floor's rule, its scripts and its hooks
local theSeed = require("lib/the_seed")

local floors = {}

floors.stretch = 3
local kFirstFloor, kLastFloor = theSeed.stretchFloors(floors.stretch)

-- Every tower map's first portal is its spawn point sp
local kStartPortal = 0
local kTimerPattern = "^(%d+):(.+)$"
local kEffect = "Effect/OnUserEff.img/aquarisTower/"

local kCrocos, kDark, kCoconuts, kEscort, kTinWoodman, kEliza, kClouds, kCards, kSongs = 16, 17, 18, 19, 20, 21, 22, 23, 24

floors.floor = {
	-- 200 Crocos / Ligators ([E] hotline text; 300 after the revamp)
	[kCrocos] = {
		mobs = { 9309004, 9309005 },
		kills = 200,
	},
	-- The dark (fieldType 9) is drawn by the client; reaching out00 clears
	[kDark] = {
		reachedLine = "You found the exit in the dark! Step in again to go on.",
	},
	-- Coconut 2432476 (runOnPickup) from 21 shuffled "box" reactors and 3 trees
	[kCoconuts] = {
		coconut = 2432476,
		goal = 10,
		itemBox = 9922002,
		-- 7 item boxes of 2-3 and 3 trees hold 17-24 coconuts, room for the drops that expire
		boxCoconuts = { min = 2, max = 3 },
		tree = 9922003,
		treeCoconuts = 1,
		-- aquaris18FMob0 / Mob1 boxes release Clangs / Lorangs
		mobBoxes = { [9921000] = 9309006, [9921001] = 9309007 },
		boxMobs = 10,
		spread = 20,
		progressLine = "Coconuts gathered: %d / %d",
		mobLine = "The box was full of %s!",
		mobNames = { [9309006] = "Clangs", [9309007] = "Lorangs" },
	},
	-- Fleta 9309123 (escort=1, not map life) walks a random nodeInfo route from key 46 (-1229, 104)
	[kEscort] = {
		fleta = 9309123,
		start = { x = -1229, y = 104 },
		route = { random = true },
		fallenLine = "Fleta has fallen! The floor starts over from the beginning.",
		earlyLine = "Fleta made it! She needs a moment to catch her breath before the way opens.",
	},
	-- Tin Woodman 9309205 is not map life; the event spawns him on the floor's first entry
	[kTinWoodman] = {
		guardian = 9309205,
		at = { x = 1025, y = 155 },
	},
	-- 300 kills of the Orbis mobs ([O]; 200 from 2021), then Eliza 9309100 (not map life)
	[kEliza] = {
		mobs = { 9309009, 9309010, 9309011 },
		kills = 300,
		eliza = 9309100,
		at = { x = -292, y = 83 },
		appearLine = "Eliza has appeared!",
	},
	-- Every stage22trap on the cloud floor costs a minute and drops the climber on the last landing passed
	[kClouds] = {
		fallMs = 60000,
		debounceMs = 2000,
		checkpoints = {
			{ portal = "in00", x = -1584 },
			{ portal = "hid00", x = -1259 },
			{ portal = "hid01", x = 45 },
			{ portal = "hid02", x = 895 },
		},
		fallLine = "You fell through the clouds! A minute is gone from your clock.",
		reachedLine = "You made it across the clouds! Step in again to go on.",
	},
	-- Seal Breaker Card 2432448 (runOnPickup): a number 1-8 and a colour, an 8 is the wild violet card
	[kCards] = {
		card = 2432448,
		colours = { "r", "g", "y", "b" },
		violet = "v",
		wildNumber = 8,
		-- A seal starts at a random state 0-6 and is tricked at its last state 7
		sealTop = 6,
		tricked = 7,
		seals = {
			redCard = { reactor = "r", colour = "r" },
			yellowCard = { reactor = "y", colour = "y" },
			greenCard = { reactor = "g", colour = "g" },
			blueCard = { reactor = "b", colour = "b" },
		},
		names = { r = "Red", g = "Green", y = "Yellow", b = "Blue", v = "Violet" },
		cardLine = "Card Obtained: %s",
		noCardLine = "You need a Seal Breaker Card. The Hectors and White Fangs carry them.",
		wrongColourLine = "This seal only answers to a %s or a Violet card.",
		tooLowLine = "Your card's number is not higher than this seal's.",
		doneLine = "This seal is already tricked.",
		trickedLine = "You have tricked the %s seal!",
	},
	-- Four music stands up01-04; the right town lifts the party to in01-04 (portals 2-5), 4 answers clear
	[kSongs] = {
		dorothy = 2540002,
		penaltyMs = 300000,
		answerMax = 32,
		stands = { up01 = 1, up02 = 2, up03 = 3, up04 = 4 },
		landings = { 2, 3, 4, 5 },
		questions = 4,
		askLine = "Listen carefully! In which town do you hear this music? You'd better spell it right or I won't accept your answer!",
		rightLine = "You got it right!",
		wrongLine = "You got it wrong! Five minutes are gone from your clock.",
		notYetLine = "Answer the question on the stand below first.",
		doneLine = "That one is already answered. Climb on!",
		noSongLine = "Step up to a music stand first, and listen.",
		lateLine = "Someone else already answered that one.",
		-- [E] OzConstants initFloor24Songs; every path checked against the v162 Sound.wz
		songs = {
			{ town = "Ariant", bgm = "Bgm14/Ariant" },
			{ town = "Aquarium", bgm = "Bgm11/Aquarium" },
			{ town = "Edelstein", bgm = "Bgm22/EdelsteinCity" },
			{ town = "El Nath", bgm = "Bgm03/SnowyVillage" },
			{ town = "Ellinia", bgm = "Bgm02/WhenTheMorningComes" },
			{ town = "Elluel", bgm = "Bgm25/WindAndFlower" },
			{ town = "Ereve", bgm = "Bgm18/QueensGarden" },
			{ town = "Fox Point Village", bgm = "Bgm36/foxvillage" },
			{ town = "Heliseum Reclamation HQ", bgm = "Bgm28/retake" },
			{ town = "Henesys", bgm = "Bgm00/FloralLife" },
			{ town = "Herb Town", bgm = "Bgm15/WhiteHerb" },
			{ town = "Kerning City", bgm = "Bgm01/BadGuys" },
			{ town = "Korean Folk Town", bgm = "Bgm11/DownTown" },
			{ town = "Leafre", bgm = "Bgm13/Leafre" },
			{ town = "Lith Harbor", bgm = "Bgm02/AboveTheTreetops" },
			{ town = "Ludibrium", bgm = "Bgm06/FantasticThinking" },
			{ town = "Lumiere", bgm = "Bgm19/FlytotheMoon" },
			{ town = "Magatia", bgm = "Bgm12/Dispute" },
			{ town = "Mu Lung", bgm = "Bgm15/MureungHill" },
			{ town = "Nautilus", bgm = "Bgm15/Nautilus" },
			{ town = "Omega Sector", bgm = "Bgm08/LetsMarch" },
			{ town = "Orbis", bgm = "Bgm04/Shinin'Harbor" },
			{ town = "Pantheon", bgm = "Bgm27/Pantheon" },
			{ town = "Perion", bgm = "Bgm00/Nightmare" },
			{ town = "Rien", bgm = "Bgm19/RienVillage" },
			{ town = "Sleepywood", bgm = "Bgm00/SleepyWood" },
		},
	},
}

floors.checkpoints = {
	[theSeed.fieldOf(kClouds)] = floors.floor[kClouds].checkpoints,
}

-- The guardian floor's lives: Map.wz deathCount (3), shown by LP 652
floors.lives = {
	count = "field",
	fields = { theSeed.fieldOf(kTinWoodman) },
	display = "deathCountInfo",
}

-- The stage overrides theSeed.stretch merges
floors.stages = {
	[kCrocos] = {
		clear = { kind = "killTotal", count = floors.floor[kCrocos].kills, mobs = floors.floor[kCrocos].mobs },
	},
	[kTinWoodman] = {
		clear = { kind = "killCount", mobs = { [floors.floor[kTinWoodman].guardian] = 1 } },
	},
	[kEliza] = {
		clear = { kind = "killCount", mobs = { [floors.floor[kEliza].eliza] = 1 } },
	},
}

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.floors == nil then
		state.floors = {}
		state.started = {}
		state.cleared = {}
		state.greeted = {}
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

-- The floor's run state as a floor script sees it, nil outside this floor's run
local function runFloor(user: User, floor: number): (PartyQuest?, { [string]: any }?)
	local run = user.partyQuest
	if run == nil or theSeed.floorOf(user.fieldId) ~= floor then
		return nil, nil
	end
	local all = run.state.floors
	return run, if all ~= nil then all[floor] else nil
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

local function countKill(instance: Instance, floor: number, templateId: number): number?
	local rule = floors.floor[floor]
	if table.find(rule.mobs, templateId) == nil then
		return nil
	end
	local own = floorState(instance, floor)
	own.kills = (own.kills or 0) + 1
	if own.kills <= rule.kills then
		theSeed.progress(instance, own.kills, rule.kills)
	end
	return own.kills
end

-- 18F --------------------------------------------------------------------------

local function dropCoconuts(instance: Instance, count: number, x: number, y: number)
	local rule = floors.floor[kCoconuts]
	local field = fieldOf(instance, kCoconuts)
	if field == nil then
		return
	end
	-- One drop per coconut: a runOnPickup stack counts as one pickup
	for index = 1, count do
		local offset = (index - (count + 1) / 2) * rule.spread
		field:dropItemAt(rule.coconut, x + offset, y)
	end
end

local function breakBox(instance: Instance, templateId: number, x: number, y: number)
	local rule = floors.floor[kCoconuts]
	if templateId == rule.itemBox then
		dropCoconuts(instance, math.random(rule.boxCoconuts.min, rule.boxCoconuts.max), x, y)
	elseif templateId == rule.tree then
		dropCoconuts(instance, rule.treeCoconuts, x, y)
	elseif rule.mobBoxes[templateId] ~= nil then
		local mob = rule.mobBoxes[templateId]
		instance:spawnMobs(theSeed.fieldOf(kCoconuts), mob, x, y, rule.boxMobs)
		notice(instance, kCoconuts, string.format(rule.mobLine, rule.mobNames[mob]))
	end
end

local function pickCoconut(instance: Instance)
	local rule = floors.floor[kCoconuts]
	local own = floorState(instance, kCoconuts)
	own.coconuts = (own.coconuts or 0) + 1
	instance:staticScreenMessage(0, string.format(rule.progressLine, math.min(own.coconuts, rule.goal), rule.goal))
	if own.coconuts >= rule.goal then
		instance:clearStage()
	end
end

-- 19F --------------------------------------------------------------------------

local function startEscort(instance: Instance, restart: boolean)
	local rule = floors.floor[kEscort]
	local own = floorState(instance, kEscort)
	local field = fieldOf(instance, kEscort)
	if field == nil then
		return
	end
	local spawned = instance:spawnMobs(theSeed.fieldOf(kEscort), rule.fleta, rule.start.x, rule.start.y, 1)
	own.fleta = spawned[1]
	own.rested = false
	own.arrived = false
	if own.fleta ~= nil then
		field:startEscort(own.fleta, rule.route)
	end
	local minSeconds = field:escortMinTime()
	instance:cancelTimer(timerName(kEscort, "rest"))
	if minSeconds > 0 then
		instance:setTimer(timerName(kEscort, "rest"), minSeconds)
	else
		own.rested = true
	end
	if restart then
		notice(instance, kEscort, rule.fallenLine)
	end
end

local function escortStep(instance: Instance, mobId: number, arrived: number)
	local own = floorState(instance, kEscort)
	if arrived ~= 1 or mobId ~= own.fleta then
		return
	end
	own.arrived = true
	if own.rested then
		instance:clearStage()
	else
		notice(instance, kEscort, floors.floor[kEscort].earlyLine)
	end
end

local function escortRested(instance: Instance)
	local own = floorState(instance, kEscort)
	own.rested = true
	if own.arrived then
		instance:clearStage()
	end
end

-- 20F --------------------------------------------------------------------------

local function spawnGuardian(instance: Instance)
	local rule = floors.floor[kTinWoodman]
	local fieldId = theSeed.fieldOf(kTinWoodman)
	if instance:mobCount(fieldId, rule.guardian) == 0 then
		instance:spawnMobs(fieldId, rule.guardian, rule.at.x, rule.at.y, 1)
	end
end

-- 21F --------------------------------------------------------------------------

local function elizaKill(instance: Instance, templateId: number)
	local rule = floors.floor[kEliza]
	local kills = countKill(instance, kEliza, templateId)
	local own = floorState(instance, kEliza)
	if kills == nil or kills < rule.kills or own.elizaOut then
		return
	end
	own.elizaOut = true
	instance:spawnMobs(theSeed.fieldOf(kEliza), rule.eliza, rule.at.x, rule.at.y, 1)
	notice(instance, kEliza, rule.appearLine)
end

-- 22F: stage22trap ---------------------------------------------------------------

function floors.cloudFall(user: User)
	local rule = floors.floor[kClouds]
	local _, own = runFloor(user, kClouds)
	if own ~= nil then
		own.falls = own.falls or {}
		own.fellAt = own.fellAt or {}
		local now = user.seed:elapsedMs()
		local last = own.fellAt[user.id]
		if last ~= nil and now - last < rule.debounceMs then
			return
		end
		own.fellAt[user.id] = now
		own.falls[user.id] = (own.falls[user.id] or 0) + 1
	end
	user.seed:addTime(-rule.fallMs)
	user:message(rule.fallLine)
	theSeed.teleport(user, theSeed.checkpointOf(user) or rule.checkpoints[1].portal)
end

-- 23F: consume_2432448 and s23<colour>Card -----------------------------------------

local function cardName(card: { [string]: any }): string
	local rule = floors.floor[kCards]
	if card.colour == rule.violet then
		return rule.names[rule.violet]
	end
	return `{rule.names[card.colour]} {card.number}`
end

local function startCards(instance: Instance)
	local rule = floors.floor[kCards]
	local own = floorState(instance, kCards)
	own.cards = {}
	own.seals = {}
	own.trickedSeals = {}
	own.drawn = 0
	local field = fieldOf(instance, kCards)
	for _, seal in rule.seals do
		local value = math.random(0, rule.sealTop)
		own.seals[seal.reactor] = value
		if field ~= nil then
			field:setReactorState(seal.reactor, value)
		end
	end
end

function floors.drawCard(user: User)
	local rule = floors.floor[kCards]
	local _, own = runFloor(user, kCards)
	if own == nil or own.cards == nil then
		return
	end
	local number = math.random(1, rule.wildNumber)
	local colour = if number == rule.wildNumber then rule.violet else rule.colours[math.random(#rule.colours)]
	local card = { colour = colour, number = number }
	own.cards[user.id] = card
	own.drawn += 1
	if colour == rule.violet then
		user:showAvatarOriented(`{kEffect}cardChange/{colour}`)
	else
		user:showAvatarOriented(`{kEffect}card/{colour}/{number}`)
	end
	user:progressMessage(string.format(rule.cardLine, cardName(card)))
end

function floors.trickSeal(user: User, portal: Portal)
	local rule = floors.floor[kCards]
	local seal = rule.seals[portal.name]
	local run, own = runFloor(user, kCards)
	if seal == nil or run == nil or own == nil or own.seals == nil then
		return
	end
	if own.trickedSeals[seal.reactor] then
		user:message(rule.doneLine)
		return
	end
	local card = own.cards[user.id]
	if card == nil then
		user:message(rule.noCardLine)
		return
	end
	if card.colour ~= rule.violet and card.colour ~= seal.colour then
		user:showAvatarOriented(`{kEffect}failed`)
		user:message(string.format(rule.wrongColourLine, rule.names[seal.colour]))
		return
	end
	if card.number <= own.seals[seal.reactor] then
		user:showAvatarOriented(`{kEffect}failed`)
		user:message(rule.tooLowLine)
		return
	end
	own.cards[user.id] = nil
	own.trickedSeals[seal.reactor] = true
	own.seals[seal.reactor] = rule.tricked
	user.field:setReactorState(seal.reactor, rule.tricked)
	user:showAvatarOriented(`{kEffect}cardChange/{card.colour}`)
	user.field:weatherNotice(
		string.format(rule.trickedLine, rule.names[seal.colour]),
		theSeed.notice.alicia,
		theSeed.notice.ms
	)
	for _, other in rule.seals do
		if not own.trickedSeals[other.reactor] then
			return
		end
	end
	run:clearStage()
end

-- 24F: stage24_up01-04 and checkAnswerOn24F ----------------------------------------

local function startSongs(instance: Instance)
	local own = floorState(instance, kSongs)
	own.answered = 0
	own.used = {}
	own.song = nil
end

local function pickSong(own: { [string]: any }): { [string]: any }
	local rule = floors.floor[kSongs]
	local open: { number } = {}
	for index in rule.songs do
		if not own.used[index] then
			table.insert(open, index)
		end
	end
	if #open == 0 then
		own.used = {}
		return pickSong(own)
	end
	local index = open[math.random(#open)]
	own.used[index] = true
	return rule.songs[index]
end

function floors.musicStand(user: User, portal: Portal)
	local rule = floors.floor[kSongs]
	local stand = rule.stands[portal.name]
	local _, own = runFloor(user, kSongs)
	if stand == nil or own == nil or own.used == nil then
		return
	end
	if stand <= own.answered then
		user:message(rule.doneLine)
		return
	end
	if stand > own.answered + 1 then
		user:message(rule.notYetLine)
		return
	end
	if own.song == nil then
		own.song = pickSong(own)
	end
	user:changeBgm(own.song.bgm)
	user:openNpc(rule.dorothy)
end

local function trimmed(text: string): string
	return string.lower(string.match(text, "^%s*(.-)%s*$") or "")
end

function floors.checkAnswer(npc: Npc, user: User)
	local rule = floors.floor[kSongs]
	local run, own = runFloor(user, kSongs)
	if run == nil or own == nil or own.song == nil then
		npc:sayOk(rule.noSongLine)
		return
	end
	local song = own.song
	local question = own.answered + 1
	local answer = npc:askText(rule.askLine, "", 1, rule.answerMax)
	if own.song ~= song or own.answered + 1 ~= question then
		npc:sayOk(rule.lateLine)
		return
	end
	if trimmed(answer) ~= string.lower(song.town) then
		user.seed:addTime(-rule.penaltyMs)
		npc:sayOk(rule.wrongLine)
		return
	end
	own.answered = question
	own.song = nil
	npc:sayOk(rule.rightLine)
	run:signal("song", question)
end

local function songAnswered(instance: Instance, question: number)
	local rule = floors.floor[kSongs]
	local landing = rule.landings[question]
	if landing == nil then
		return
	end
	instance:warpAll(theSeed.fieldOf(kSongs), landing)
	if question >= rule.questions then
		instance:clearStage()
	end
end

-- Floor starts, restarts and hooks -----------------------------------------------

local starts: { [number]: (Instance, boolean) -> () } = {
	[kCrocos] = function(instance: Instance)
		floorState(instance, kCrocos).kills = 0
	end,
	[kCoconuts] = function(instance: Instance)
		floorState(instance, kCoconuts).coconuts = 0
	end,
	[kEscort] = startEscort,
	[kTinWoodman] = spawnGuardian,
	[kEliza] = function(instance: Instance)
		local own = floorState(instance, kEliza)
		own.kills = 0
		own.elizaOut = false
	end,
	[kCards] = startCards,
	[kSongs] = startSongs,
}

-- Floors cleared by reaching out00: the first touch clears, the next one goes through
local reachFloors: { [number]: string } = {
	[kDark] = floors.floor[kDark].reachedLine,
	[kClouds] = floors.floor[kClouds].reachedLine,
}

local function floorOfStage(stage: number): number
	return kFirstFloor + stage - 1
end

local function current(instance: Instance, fieldId: number): number?
	local floor = theSeed.floorOf(fieldId)
	local state = stateOf(instance)
	if floor ~= floorOfStage(instance.stage) or state.cleared[floor] then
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
	state.floors[floor] = {}
	if restart then
		instance:warpAll(theSeed.fieldOf(floor), kStartPortal)
	end
	local start = starts[floor]
	if start ~= nil then
		start(instance, restart)
	end
	if reachFloors[floor] ~= nil then
		instance:openPortal(theSeed.fieldOf(floor), "out00")
	end
end

function floors.onStageClear(instance: Instance, stage: number)
	local floor = floorOfStage(stage)
	stateOf(instance).cleared[floor] = true
	if floor == kEscort then
		instance:cancelTimer(timerName(kEscort, "rest"))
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
	if floor == kEscort and templateId == floors.floor[kEscort].fleta then
		if not floorState(instance, kEscort).arrived then
			instance:resetStage()
		end
		return
	end
	if floor == nil or rewarded ~= 1 then
		return
	end
	if floor == kCrocos then
		countKill(instance, kCrocos, templateId)
	elseif floor == kEliza then
		elizaKill(instance, templateId)
	end
end

function floors.onReactorDestroy(
	instance: Instance,
	templateId: number,
	name: string,
	fieldId: number,
	characterId: number,
	x: number,
	y: number
)
	if current(instance, fieldId) == kCoconuts then
		breakBox(instance, templateId, x, y)
	end
end

function floors.onPickUp(instance: Instance, user: User, itemId: number)
	if current(instance, user.fieldId) == kCoconuts and itemId == floors.floor[kCoconuts].coconut then
		pickCoconut(instance)
	end
end

function floors.onEscort(instance: Instance, mobId: number, index: number, arrived: number)
	if not stateOf(instance).cleared[kEscort] then
		escortStep(instance, mobId, arrived)
	end
end

function floors.onTimer(instance: Instance, name: string)
	local floorText, what = string.match(name, kTimerPattern)
	local floor = tonumber(floorText)
	if floor == nil or what == nil or stateOf(instance).cleared[floor] then
		return
	end
	if floor == kEscort and what == "rest" then
		escortRested(instance)
	end
end

function floors.onSignal(instance: Instance, name: string, characterId: number, first: any)
	if name == "song" and type(first) == "number" and not stateOf(instance).cleared[kSongs] then
		songAnswered(instance, first)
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
