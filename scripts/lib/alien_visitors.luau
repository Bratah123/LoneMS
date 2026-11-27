--!strict
-- Alien Visitors (PQuest 17206): ids, the three modes, the event builder and Dr. Bing's dialogs
local partyQuest = require("lib/party_quest")

local alienVisitors = {}

export type Mode = {
	event: string,
	name: string,
	-- Kills that open stages 1, 2 and 4
	killGoal: number,
	-- Laid over the PQuest.img row when set
	levelMin: number?,
	memberMax: number?,
	-- Seconds between two potions inside the run
	consumeItemCoolTime: number?,
}

type State = { [string]: any }
type Spot = { x: number, y: number }

alienVisitors.pquest = 17206
-- The entry group all three modes count against
alienVisitors.pqEntry = "alien_visitors"
-- [Battle Content] Alien Visitors, the light bulb guide Dr. Bing ends
alienVisitors.quest = 17206
alienVisitors.mirrorHub = "alienVisitors"

alienVisitors.field = {
	hub = 861000000,
	result = 861000001,
	waiting = 861000050,
	-- Bizarre Alien Dimension 1 to 5
	dimension = { 861000100, 861000200, 861000300, 861000400, 861000500 },
}

alienVisitors.npc = {
	bing = 9390008,
	zet = 9390010,
}

alienVisitors.mob = {
	axe = 9390100,
	magical = 9390101,
	assassin = 9390102,
	spirit = 9390103,
	speedy = 9390104,
	violent = 9390110,
	high = 9390111,
	-- Mob.wz 9390113 revive: the body the rare boss leaves behind
	perfectBody = 9390112,
	perfect = 9390113,
}

-- The event's stage list: the waiting room, the five dimensions, the result room
alienVisitors.stage = {
	waiting = 1,
	violent = 4,
	final = 6,
	result = 7,
}

alienVisitors.modes = {
	normal = { event = "alien_visitors", name = "Alien Visitors", killGoal = 180 },
	ultimate = {
		event = "alien_visitors_ultimate",
		name = "Ultimate",
		killGoal = 100,
		memberMax = 6,
		consumeItemCoolTime = 10,
	},
	chaos = {
		event = "alien_visitors_chaos",
		name = "Chaos",
		killGoal = 100,
		levelMin = 250,
		memberMax = 6,
		consumeItemCoolTime = 10,
	},
} :: { [string]: Mode }

alienVisitors.modeOrder = { "normal", "ultimate", "chaos" }

alienVisitors.rules = {
	rareBossPercent = 10,
	resultSeconds = 120,
}

-- PQuest.img 17206 info
local kLevelMin = 200
local kMemberMax = 4
local kRunMinutes = 25

local kExitPortal = "out00"
local kRareSignal = "rare"
local kRareBoss = "rare"
local kNormalBoss = "normal"
local kQuestStarted = 1
local kFieldsPerRegion = 1000000

-- Map/Effect.img Visitor, by dimension
local kStageEffects = { "Visitor/Stage1", "Visitor/Stage2", "Visitor/Stage3", "Visitor/Stage4", "Visitor/StageF" }
-- Both replay StageF's frames and end on their own boss banner
local kNormalBossEffect = "Visitor/nBoss"
local kRareBossEffect = "Visitor/rBoss"

-- Map.wz 861000300 and 861000500: foothold 4 runs x 471 to 1101 at y 32
local kViolentSpot: Spot = { x = 544, y = 32 }
local kFinalSpot: Spot = { x = 537, y = 32 }

local field = alienVisitors.field
local mob = alienVisitors.mob
local stage = alienVisitors.stage
local rules = alienVisitors.rules

local function modeOf(key: string): Mode
	local mode = alienVisitors.modes[key]
	assert(mode ~= nil, `unknown Alien Visitors mode {key}`)
	return mode
end

local function isEvent(name: string): boolean
	for _, mode in alienVisitors.modes do
		if mode.event == name then
			return true
		end
	end
	return false
end

-- 1 to 5 for a Bizarre Alien Dimension, nil for any other field
local function dimensionOf(fieldId: number): number?
	return table.find(field.dimension, fieldId)
end

local function stageOf(fieldId: number): number?
	if fieldId == field.waiting then
		return stage.waiting
	end
	if fieldId == field.result then
		return stage.result
	end
	local dimension = dimensionOf(fieldId)
	if dimension ~= nil then
		return dimension + 1
	end
	return nil
end

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] {instance.name}: {text}`)
end

local function stateOf(instance: Instance): State
	local state = instance.state
	if state.ready ~= true then
		state.ready = true
		state.failed = false
		state.forceRare = false
		state.cleared = {}
		state.intro = {}
		state.finalDown = false
	end
	return state
end

-- True the first time a member is shown a dimension's intro
local function markIntro(state: State, dimension: number, characterId: number): boolean
	local seen = state.intro[dimension]
	if seen == nil then
		seen = {}
		state.intro[dimension] = seen
	end
	if seen[characterId] == true then
		return false
	end
	seen[characterId] = true
	return true
end

local function spawnBoss(instance: Instance, fieldId: number, mobId: number, spot: Spot): boolean
	local spawned = instance:spawnMobs(fieldId, mobId, spot.x, spot.y)
	if #spawned == 0 then
		logRun(instance, `mob {mobId} was refused a spawn in field {fieldId}, the stage cannot clear`)
		return false
	end
	return true
end

-- Whether a final boss, or the body the rare one leaves, stands in dimension 5
local function finalBossAlive(instance: Instance): boolean
	local fieldId = field.dimension[5]
	return instance:mobCount(fieldId, mob.high) > 0
		or instance:mobCount(fieldId, mob.perfect) > 0
		or instance:mobCount(fieldId, mob.perfectBody) > 0
end

local function startFinal(instance: Instance, state: State)
	local fieldId = field.dimension[5]
	local alive = finalBossAlive(instance)
	if not alive then
		-- A stage reset after the boss died starts the fight over
		state.finalBoss = nil
		state.finalDown = false
	end
	if state.finalBoss == nil then
		local rare = state.forceRare == true or math.random(1, 100) <= rules.rareBossPercent
		state.forceRare = false
		state.finalBoss = if rare then kRareBoss else kNormalBoss
	end
	local rare = state.finalBoss == kRareBoss
	if not alive then
		spawnBoss(instance, fieldId, if rare then mob.perfect else mob.high, kFinalSpot)
		logRun(instance, `final boss is {state.finalBoss}`)
	end
	local copy = instance:field(fieldId)
	if copy == nil then
		return
	end
	instance:fieldEffect(fieldId, "screen", if rare then kRareBossEffect else kNormalBossEffect)
	for _, member in copy:users() do
		markIntro(state, 5, member.id)
	end
end

local function onStart(instance: Instance)
	stateOf(instance)
end

local function onEnter(instance: Instance, user: User, fieldId: number)
	local dimension = dimensionOf(fieldId)
	-- The enter event is queued, so the user may have left the field before it runs
	if dimension == nil or user.fieldId ~= fieldId then
		return
	end
	if markIntro(stateOf(instance), dimension, user.id) then
		user:screenEffect(kStageEffects[dimension])
	end
end

local function onStageEnter(instance: Instance, _user: User, stageIndex: number)
	local state = stateOf(instance)
	state.cleared[stageIndex] = nil
	if stageIndex == stage.waiting then
		instance:clearStage()
	elseif stageIndex == stage.violent then
		if instance:mobCount(field.dimension[3], mob.violent) == 0 then
			spawnBoss(instance, field.dimension[3], mob.violent, kViolentSpot)
		end
	elseif stageIndex == stage.final then
		startFinal(instance, state)
	end
end

local function onStageClear(instance: Instance, stageIndex: number)
	stateOf(instance).cleared[stageIndex] = true
end

local function onMobDie(instance: Instance, templateId: number, fieldId: number, _killerId: number)
	if fieldId ~= field.dimension[5] or (templateId ~= mob.high and templateId ~= mob.perfectBody) then
		return
	end
	local state = stateOf(instance)
	if state.failed == true or state.finalDown == true or instance.stage ~= stage.final then
		return
	end
	if instance:clearStage() then
		state.finalDown = true
		logRun(instance, `final boss {templateId} defeated`)
	else
		logRun(instance, "the final stage clear was refused")
	end
end

local function onSignal(instance: Instance, name: string, _characterId: number)
	if name ~= kRareSignal then
		return
	end
	local state = stateOf(instance)
	if state.failed == true then
		return
	end
	if state.finalBoss ~= nil then
		logRun(instance, `the final boss is already {state.finalBoss}, the rare signal changes nothing`)
		return
	end
	state.forceRare = true
	logRun(instance, "the final boss is forced rare")
end

local function onFail(instance: Instance, reason: string)
	stateOf(instance).failed = true
	logRun(instance, `failed ({reason}) at stage {instance.stage}`)
end

-- A mode's event table without its partyQuest, which each event file sets itself
function alienVisitors.event(key: string): { [string]: any }
	local mode = modeOf(key)
	local dimension = field.dimension
	local fields = { field.waiting, dimension[1], dimension[2], dimension[3], dimension[4], dimension[5], field.result }
	local deathReturns: { [number]: number } = {}
	for _, fieldId in fields do
		deathReturns[fieldId] = fieldId
	end
	return {
		fields = fields,
		returnField = field.hub,
		fieldScripts = false,
		strictPortals = true,
		showClock = true,
		deathReturns = deathReturns,
		stages = {
			{
				field = field.waiting,
				clear = { kind = "script" },
				silentClear = true,
				exit = { portal = kExitPortal, to = dimension[1] },
			},
			{
				field = dimension[1],
				clear = { kind = "killTotal", count = mode.killGoal, mobs = { mob.axe, mob.magical } },
				silentClear = true,
				exit = { portal = kExitPortal, to = dimension[2] },
			},
			{
				field = dimension[2],
				clear = { kind = "killTotal", count = mode.killGoal, mobs = { mob.assassin, mob.magical } },
				silentClear = true,
				exit = { portal = kExitPortal, to = dimension[3] },
			},
			{
				field = dimension[3],
				clear = { kind = "killCount", mobs = { [mob.violent] = 1 } },
				silentClear = true,
				exit = { portal = kExitPortal, to = dimension[4] },
			},
			{
				field = dimension[4],
				clear = { kind = "killTotal", count = mode.killGoal, mobs = { mob.spirit, mob.speedy } },
				silentClear = true,
				exit = { portal = kExitPortal, to = dimension[5] },
			},
			{
				field = dimension[5],
				clear = { kind = "script" },
				silentClear = true,
				exit = { portal = kExitPortal, to = field.result },
			},
			{
				field = field.result,
				reward = true,
				timeLimit = rules.resultSeconds,
				exit = { portal = kExitPortal, to = field.hub, leaves = true },
			},
		},
		onStart = onStart,
		onEnter = onEnter,
		onStageEnter = onStageEnter,
		onStageClear = onStageClear,
		onMobDie = onMobDie,
		onSignal = onSignal,
		onFail = onFail,
	}
end

function alienVisitors.partyQuest(key: string): { [string]: any }
	local mode = modeOf(key)
	return {
		pquest = alienVisitors.pquest,
		pqEntry = alienVisitors.pqEntry,
		entryFields = { field.hub },
		-- A player without a party may enter alone
		solo = true,
		rejoin = false,
		levelMin = mode.levelMin,
		memberMax = mode.memberMax,
		consumeItemCoolTime = mode.consumeItemCoolTime,
	}
end

-- The user's run when it is one of the three modes
function alienVisitors.runOf(user: User): PartyQuest?
	local run = user.partyQuest
	if run ~= nil and isEvent(run.name) then
		return run
	end
	return nil
end

-- Whether out00 of the run field the user stands in lets them through
function alienVisitors.portalOpen(run: PartyQuest, fieldId: number): boolean
	if fieldId == field.result then
		return true
	end
	local index = stageOf(fieldId)
	local state = run.state
	if index == nil or state == nil or type(state.cleared) ~= "table" then
		return false
	end
	return state.cleared[index] == true
end

function alienVisitors.statusLine(run: PartyQuest, fieldId: number): string
	if alienVisitors.portalOpen(run, fieldId) then
		return "The way forward is open."
	end
	local index = stageOf(fieldId)
	if index == stage.violent or index == stage.final then
		return "The way forward opens once the Visitor guarding this zone is down."
	end
	return "The way forward opens once enough Visitors are down."
end

local function modeLine(user: User, mode: Mode): string
	local line = `{mode.name} (Lv. {mode.levelMin or kLevelMin}+, party of 1-{mode.memberMax or kMemberMax})`
	local limit = user:partyQuestLimit(mode.event)
	if limit <= 0 then
		return line
	end
	local left = math.max(limit - user:partyQuestCount(mode.event), 0)
	return `{line} #b{left} / {limit} entries left#k`
end

local function explain(npc: Npc, user: User)
	local ultimate = alienVisitors.modes.ultimate
	npc:sayNext(
		`That spaceship tore a #bdimensional crack#k open when it crashed, and the Visitors' own dimension lies on the other side. I need a party to clear its five zones within {kRunMinutes} minutes.`
	)
	npc:sayNext(
		"Zones 1, 2 and 4 open once enough Visitors are down. The #bViolent Visitor#k guards zone 3 and the #bHigh Visitor#k guards zone 5. Each zone is ranked by how fast you clear it, and your ranks decide the bonus EXP you get at the end."
	)
	local text =
		`The two bosses may drop pieces of the #bAlien Fragment#k set. #b{ultimate.name}#k and #b{alienVisitors.modes.chaos.name}#k send you against far stronger Visitors, a potion works only once every {ultimate.consumeItemCoolTime or 0} seconds there, and a cleared run may put a piece straight into your bag.`
	local limit = user:partyQuestLimit(ultimate.event)
	if limit > 0 then
		text ..= ` You can go in {limit} times a day, whichever mission you pick.`
	end
	npc:sayOk(text)
end

local function entry(npc: Npc, user: User)
	local guide = user:quest(alienVisitors.quest)
	if guide.state == kQuestStarted and guide:canComplete() then
		guide:complete()
	end
	local choices: { string } = {}
	for index, key in alienVisitors.modeOrder do
		choices[index] = modeLine(user, modeOf(key))
	end
	table.insert(choices, "What is this place?")
	local choice = npc:askMenu(
		"Aliens are real, and they are right on the other side of that crack! Which mission will your party take?",
		choices
	)
	if choice == #alienVisitors.modeOrder then
		explain(npc, user)
		return
	end
	local key = alienVisitors.modeOrder[choice + 1]
	if key ~= nil then
		partyQuest.start(npc, user, modeOf(key).event)
	end
end

-- Dr. Bing, also reached from the hub portal in00 and the run portal close00
function alienVisitors.talk(npc: Npc, user: User)
	local fieldId = user.fieldId
	local run = alienVisitors.runOf(user)
	if run ~= nil then
		if fieldId == field.result then
			if npc:askYesNo("Outstanding work in there! Shall I send you back to the crash site?") then
				user:leaveInstance()
			end
			return
		end
		local status = alienVisitors.statusLine(run, fieldId)
		if
			npc:askYesNo(
				`{status}\r\n\r\nDo you want to give up and go back to the crash site? You alone will leave, and your entry will not be returned.`
			)
		then
			user:leaveInstance()
		end
		return
	end
	if fieldId == field.hub then
		entry(npc, user)
		return
	end
	if fieldId // kFieldsPerRegion == field.hub // kFieldsPerRegion then
		npc:sayOk("There is no mission running here. I will send you back to the crash site.")
		user:warp(field.hub)
		return
	end
	npc:sayOk("I can't believe it! Aliens are real!")
end

return alienVisitors
