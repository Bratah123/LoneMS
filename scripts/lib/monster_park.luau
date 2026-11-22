--!strict
-- Monster Park: the course and Extreme event builders, the vault presentation and the NPC lines
local monsterPark = {}

export type Tier = { name: string, levelMin: number, levelMax: number, ticket: number, piece: number, price: number }

monsterPark.field = {
	lobby = 951000000,
	vault = 951000100,
}

monsterPark.npc = {
	spiegelmann = 9071000,
	gate = 9071004,
	spiegelette = 9071006,
}

monsterPark.coin = 4310020
monsterPark.tierNames = { "beginner", "intermediate", "advanced" }
monsterPark.extremeTier = "extreme"

-- String.wz 4001513 / 4001515 / 4001521: collect 10 for one ticket
monsterPark.piecesPerTicket = 10
monsterPark.extremeExchangePieces = 100

local kStageCount = 6
local kStageFieldStep = 100
local kVaultStage = kStageCount + 1
-- Quest.wz 1343: Time Limit 20 min, Party Size 1+
local kRunSeconds = 1200
local kPartyMax = 6
local kDailyKey = "mpark.entry"
local kDailyLimit = 10
local kNextPortal = "next00"
local kFinalPortal = "final00"
local kClearScreen = "monsterPark/clear"
local kFinalClearScreen = "monsterPark/clearF"
local kBonusStartScreen = "monsterPark/bonusStart"
local kBonusTimeoutScreen = "monsterPark/bonusTimeout"

local kVaultSeconds = 60
-- The timeout banner plays out just before the 60 s vault clock ends
local kVaultTimeoutSeconds = 57
local kVaultTimeoutTimer = "vaultTimeout"
local kVaultRespawnSeconds = 1
local kMaxVaultSpawns = 60
local kSpiegular = 9800141
-- Map.wz 951000100 mobTeleport
local kVaultPoints = {
	{ x = 92, y = -79 },
	{ x = 480, y = -79 },
	{ x = 910, y = -79 },
	{ x = 50, y = 190 },
	{ x = 480, y = 190 },
	{ x = 930, y = 190 },
}

local kRespawnTimers: { string } = {}
local kRespawnTimerPoint: { [string]: number } = {}
for point = 1, #kVaultPoints do
	local name = `vaultRespawn{point}`
	kRespawnTimers[point] = name
	kRespawnTimerPoint[name] = point
end

local kExtremeSeconds = 600
-- Quest.wz 11197-11199 lvmin 100 lvmax 140
local kExtremeLevelMin = 100
local kExtremeLevelMax = 140

monsterPark.text = {
	welcome = "Welcome to Monster Park, a place full of happiness and monsters!",
	curious = "Aren't you curious as to what kinds of experiences you'll have here?",
	noCourse = "There is no course for your level. Monster Park is open to adventurers of Lv. 60 and above.",
	chooseCourse = "Which course would you like to challenge?",
	unavailable = "Monster Park is not available right now.",
	retireAsk = "Do you want to leave Monster Park? Your entry and your ticket will not be returned.",
	maryGreeting = "You'll need an entry ticket to enter the Monster Park. What can I do for you?",
	spiegeletteGreeting = "Welcome to MY Monster Park. You won't find a single gravy stain on any of my workers!",
	bossGreeting = "You wanna see a boss? Have I got a boss for you!",
	full = "Please make room in your Etc inventory first.",
}

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.vaultReady ~= true then
		state.vaultReady = true
		state.vaultSpawns = 0
		state.vaultTimedOut = false
		state.vaultMobPoints = {}
	end
	return state
end

local function nearestPoint(x: number, y: number): number
	local best = 1
	local bestDistance = math.huge
	for point, spot in kVaultPoints do
		local distance = (spot.x - x) ^ 2 + (spot.y - y) ^ 2
		if distance < bestDistance then
			best = point
			bestDistance = distance
		end
	end
	return best
end

local function spawnSpiegular(instance: Instance, state: { [string]: any }, point: number)
	if state.vaultSpawns >= kMaxVaultSpawns or state.vaultTimedOut or instance:field(monsterPark.field.vault) == nil then
		return
	end
	local spot = kVaultPoints[point]
	local mobs = instance:spawnMobs(monsterPark.field.vault, kSpiegular, spot.x, spot.y)
	state.vaultSpawns += 1
	for _, mobId in mobs do
		state.vaultMobPoints[mobId] = point
	end
end

local function onEnter(instance: Instance, user: User, fieldId: number)
	-- The enter event is queued, so the user may have left the vault before it runs
	if fieldId == monsterPark.field.vault and user.fieldId == fieldId then
		user:screenEffect(kBonusStartScreen)
	end
end

local function onStageEnter(instance: Instance, user: User, stage: number)
	if stage ~= kVaultStage then
		return
	end
	local state = stateOf(instance)
	for point = 1, #kVaultPoints do
		spawnSpiegular(instance, state, point)
	end
	instance:setTimer(kVaultTimeoutTimer, kVaultTimeoutSeconds)
end

local function onMobDie(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number, x: number, y: number)
	if fieldId ~= monsterPark.field.vault or templateId ~= kSpiegular then
		return
	end
	local state = stateOf(instance)
	local point: number = state.vaultMobPoints[mobId] or nearestPoint(x, y)
	state.vaultMobPoints[mobId] = nil
	if state.vaultTimedOut or state.vaultSpawns >= kMaxVaultSpawns then
		return
	end
	instance:setTimer(kRespawnTimers[point], kVaultRespawnSeconds)
end

local function onTimer(instance: Instance, name: string)
	local state = stateOf(instance)
	if name == kVaultTimeoutTimer then
		state.vaultTimedOut = true
		if instance:field(monsterPark.field.vault) ~= nil then
			instance:screenEffect(monsterPark.field.vault, kBonusTimeoutScreen)
		end
		return
	end
	local point = kRespawnTimerPoint[name]
	if point ~= nil then
		spawnSpiegular(instance, state, point)
	end
end

-- A regular course's event table without its partyQuest, which each event file sets itself
function monsterPark.event(slug: string): { [string]: any }
	local course = monsterParkCourse(slug)
	assert(course ~= nil, `unknown Monster Park course {slug}`)
	local vault = monsterPark.field.vault
	local fields: { number } = {}
	local stages: { { [string]: any } } = {}
	for index = 1, kStageCount do
		local stageField = course.field + (index - 1) * kStageFieldStep
		local final = index == kStageCount
		table.insert(fields, stageField)
		table.insert(stages, {
			field = stageField,
			clear = { kind = "kill" },
			clearScreen = if final then kFinalClearScreen else kClearScreen,
			exit = if final
				then { portal = kFinalPortal, to = vault }
				else { portal = kNextPortal, to = stageField + kStageFieldStep },
		})
	end
	table.insert(fields, vault)
	table.insert(stages, { field = vault, reward = true, timeLimit = kVaultSeconds })
	return {
		fields = fields,
		returnField = monsterPark.field.lobby,
		showClock = true,
		stages = stages,
		onEnter = onEnter,
		onStageEnter = onStageEnter,
		onMobDie = onMobDie,
		onTimer = onTimer,
	}
end

function monsterPark.partyQuest(slug: string): { [string]: any }
	local course = monsterParkCourse(slug)
	assert(course ~= nil, `unknown Monster Park course {slug}`)
	return {
		entryFields = { monsterPark.field.lobby },
		solo = true,
		leaderOnly = true,
		closeBelowMin = false,
		levelMin = course.levelMin,
		levelMax = course.levelMax,
		memberMin = 1,
		memberMax = kPartyMax,
		timeLimit = kRunSeconds,
		daily = { key = kDailyKey, limit = kDailyLimit },
		sharedPickups = { monsterPark.coin },
		items = {},
	}
end

-- An Extreme field's event table without its partyQuest
function monsterPark.extremeEvent(slug: string): { [string]: any }
	local extreme = monsterParkExtreme(slug)
	assert(extreme ~= nil, `unknown Monster Park Extreme field {slug}`)
	local fieldId = extreme.field
	return {
		fields = { fieldId },
		returnField = monsterPark.field.lobby,
		showClock = true,
		stages = {
			{
				field = fieldId,
				timeLimit = kExtremeSeconds,
				clear = { kind = "killCount", mobs = { [extreme.bossLastForm] = 1 } },
				clearScreen = kFinalClearScreen,
			},
		},
	}
end

function monsterPark.extremePartyQuest(slug: string): { [string]: any }
	assert(monsterParkExtreme(slug) ~= nil, `unknown Monster Park Extreme field {slug}`)
	return {
		entryFields = { monsterPark.field.lobby },
		solo = true,
		leaderOnly = true,
		closeBelowMin = false,
		levelMin = kExtremeLevelMin,
		levelMax = kExtremeLevelMax,
		memberMin = 1,
		memberMax = kPartyMax,
		mobScaling = "party",
		sharedPickups = { monsterPark.coin },
		items = {},
	}
end

-- 1 for Beginner up to 3 for Advanced, 1 outside every tier
function monsterPark.tierNumber(user: User): number
	local tier = user:monsterParkTier()
	if tier == nil then
		return 1
	end
	return table.find(monsterPark.tierNames, tier.name) or 1
end

-- The gate's tier when the user's level is inside its band, else nil after a chat line
function monsterPark.gateTier(user: User, tierName: string): Tier?
	local tier = user:monsterParkTier(tierName)
	if tier == nil then
		user:message(monsterPark.text.unavailable)
		return nil
	end
	if user.level < tier.levelMin or user.level > tier.levelMax then
		user:message(`This gate is for Lv. {tier.levelMin}-{tier.levelMax}.`)
		return nil
	end
	return tier
end

-- A lobby course gate: the band, then the Gate's course list
function monsterPark.enterGate(user: User, tierName: string)
	if monsterPark.gateTier(user, tierName) ~= nil then
		user:openNpc(monsterPark.npc.gate)
	end
end

function monsterPark.entriesLine(user: User): string
	local entries, limit = user:monsterParkEntries()
	return `Entries today: #b{entries} / {limit}#k`
end

function monsterPark.withCommas(value: number): string
	local text = tostring(math.floor(value))
	local count = 0
	repeat
		text, count = string.gsub(text, "^(-?%d+)(%d%d%d)", "%1,%2")
	until count == 0
	return text
end

return monsterPark
