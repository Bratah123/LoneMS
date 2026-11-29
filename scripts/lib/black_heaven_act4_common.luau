--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")

local common = {}

common.number = 4

common.step = {
	encounter = 33191,
	partsLeft = 33192,
	partsRight = 33193,
	target = 33194,
	infiltration = 33195,
	unstoppable = 33196,
	cleared = 33197,
}

common.units = {
	encounter = 300,
	partsLeft = 150,
	partsRight = 150,
	target = 200,
	infiltration = 300,
	unstoppable = 350,
	cleared = 400,
}

common.quest = {
	destroy = 33198,
	records = 33200,
	heart = 33201,
	partsLeft = 33202,
	partsRight = 33203,
	helmet = 33204,
	underAttack = 33205,
	stash = 33206,
	ambush = 33210,
	dpad = 33211,
}

common.recordKey = {
	monoeye = "monoeye",
	androidHelmet = "androidHelmet",
	underAttack = "underAttack",
	tremble = "tremble",
}

common.field = {
	gate = 350040000,
	letter = 350040001,
	gateHub = 350040002,
	drop = 350040010,
	maze = 350040020,
	unholy = 350040030,
	unseen = 350040031,
	highPathWalk = 350040040,
	highPathHub = 350040041,
	highDefense = 350040050,
	androidCrowd = 350040080,
	shelterWalk = 350040090,
	refuge = 350040100,
	towerView = 350040110,
	refugeAlarm = 350040120,
	partsLeftField = 350040130,
	partsRightField = 350040150,
	refugeSide = 350040160,
	refugeHub = 350040161,
	refugeDefense = 350040170,
	tentRoom = 350040190,
	memory = 350040191,
	tentAfter = 350040192,
	tower = 350040200,
	towerMid = 350040220,
	towerTop = 350040240,
	transmitter = 350040260,
	farewell = 350040261,
	beam = 350040270,
	leftBehind = 350040280,
	shipView = 350040290,
	inspectionEntrance = 350042000,
	inspection = 350042001,
	deckHub = 350042002,
	officers = 350042050,
	deck1 = 350042100,
	deck2 = 350042150,
	deck3 = 350042200,
	deck4 = 350042250,
	deck5 = 350042300,
	deck6 = 350042350,
	deck7 = 350042400,
	deck8 = 350042450,
	deck9 = 350042500,
	flare = 350042600,
	signalFlare = 350042601,
	afterFlare = 350042602,
	wreck = 350042603,
	chase = 350042700,
	chaseHub = 350042720,
	deadEnd = 350043000,
	aboveDeck = 350043001,
	secretEntrance = 350044000,
	secretPath = 350044001,
	hospital = 350044002,
	heavenView = 350044010,
}

common.npc = {
	gupi = 1540454,
	dolpi = 1540455,
	lepi = 1540456,
	gupiActor = 1540502,
	dolpiActor = 1540503,
	lepiActor = 1540504,
	gupiTearful = 1540700,
	dolpiTearful = 1540701,
	lepiTearful = 1540702,
	francis = 1540460,
	oneEye = 1540650,
	threeHands = 1540651,
	bitterbot = 1540652,
	oneEyeRefuge = 1540663,
	beryl = 1540488,
	tent = 1540662,
	dpad = 1540678,
	scanner = 1540656,
	huggingAndroid = 1540655,
	huggingAndroidB = 1540680,
	demolishizerBody = 1540679,
	pulverizer = 1540486,
	claudine = 1540452,
	claudineActor = 1540628,
	belle = 1540616,
	brighton = 1540615,
	checky = 1540614,
	irvin = 1540704,
	orchid = 1540658,
	gelimer = 1540470,
}

common.mob = {
	surveillance = 8240056,
	watchman = 8240060,
	guard = 8240075,
	giantAndroid = 8240057,
	giantAndroidBoss = 8240059,
	demolishizer = 8240067,
}

common.deckObstacles = { 8240005, 8240006, 8240007, 8240071, 8240072, 8240073 }

common.item = {
	bentPlate = 4034235,
	giantScrew = 4034237,
	uselessBulb = 4034234,
	blinkingLight = 4034236,
	computerChip = 4034238,
}

common.skill = {
	demolishizer = 80001592,
}

common.siblingFollowers = { 80001594, 80001595, 80001596 }

common.stealthKind = "stealth"

common.scene = {
	opening = "o",
	letter = "lt",
	siblings = "sb",
	maze = "mz",
	stealth = "st",
	highPath = "hp",
	refuge = "rf",
	towerView = "tv",
	tower = "tw",
	transmitter = "tr",
	deck = "dk",
	riding = "rd",
	chase = "ch",
	edelstein = "ed",
}

do
	local used: { [string]: string } = {}
	for name, key in common.scene :: { [string]: string } do
		assert(used[key] == nil, `black heaven act 4 scenes {used[key]} and {name} share the key {key}`)
		used[key] = name
	end
end

local soundPath = "SoundEff.img/blackHeaven/"
local onUserEffectPath = "Effect/OnUserEff.img/blackHeaven/"
local banRepeatSeconds = 2

local chainSignal = "chaining"
local chainTimer = "chainFallback"
local chainFallbackSeconds = 10
local chapterCreateGapMs = 3000

function common.next(user: User, key: string, units: number?)
	core.nextIn(user, common.number, key, units)
end

function common.chain(user: User, key: string, units: number?)
	user:signalInstance(chainSignal, user.fieldId)
	common.next(user, key, units)
end

function common.chainAfterGap(user: User, key: string, units: number?)
	direction.begin(user, { lock = false })
	user:delay(chapterCreateGapMs)
	common.chain(user, key, units)
end

local function stillIn(instance: Instance, fieldId: number, characterId: number): boolean
	local field = instance:field(fieldId)
	if field == nil then
		return false
	end
	for _, entry in field:users() do
		if entry.id == characterId then
			return true
		end
	end
	return false
end

local function noteChain(instance: Instance, characterId: number, fieldId: any)
	if type(fieldId) ~= "number" then
		return
	end
	local state = instance.state
	local waiting = state.chainWaiting
	if type(waiting) ~= "table" then
		waiting = {}
		state.chainWaiting = waiting
	end
	waiting[tostring(characterId)] = fieldId
	instance:setTimer(chainTimer, chainFallbackSeconds)
end

local function sendStuckToHub(instance: Instance)
	local state = instance.state
	local waiting = state.chainWaiting
	state.chainWaiting = nil
	if type(waiting) ~= "table" then
		return
	end
	for key, fieldId in waiting do
		local characterId = tonumber(key)
		if characterId ~= nil and type(fieldId) == "number" and stillIn(instance, fieldId, characterId) then
			instance:message(characterId, "The way ahead didn't open. Talk to the guide here to pick up where you left off.")
			instance:warp(characterId, core.hub, 0)
		end
	end
end

function common.withChainFallback(hooks: core.Hooks): core.Hooks
	local onSignal = hooks.onSignal
	local onTimer = hooks.onTimer
	local wrapped = table.clone(hooks)
	wrapped.onSignal = function(instance: Instance, name: string, characterId: number, a: any, b: any, c: any, d: any)
		if name == chainSignal then
			noteChain(instance, characterId, a)
			return
		end
		if onSignal ~= nil then
			onSignal(instance, name, characterId, a, b, c, d)
		end
	end
	wrapped.onTimer = function(instance: Instance, name: string)
		if name == chainTimer then
			sendStuckToHub(instance)
			return
		end
		if onTimer ~= nil then
			onTimer(instance, name)
		end
	end
	return wrapped
end

function common.seen(user: User, key: string): boolean
	return core.seen(user, common.number, key)
end

function common.markSeen(user: User, key: string)
	core.markSeen(user, common.number, key)
end

function common.state(user: User): { [string]: any }?
	return user.instanceState
end

function common.talk(user: User)
	direction.begin(user, { lock = false })
end

function common.endScene(user: User)
	direction.finish(user)
end

function common.sound(user: User, name: string)
	user:fieldSound(soundPath .. name)
end

function common.avatarEffect(user: User, name: string)
	user:showAvatarOriented(onUserEffectPath .. name)
end

function common.npcAction(user: User, templateId: number, action: string)
	local object = user.field:findNpc(templateId)
	if object ~= 0 then
		user.field:npcAction(object, action)
	end
end

function common.follow(user: User)
	for _, skill in common.siblingFollowers do
		user:createFollower(skill)
	end
end

function common.record(user: User, key: string): string
	return user:questEx(common.quest.records, key)
end

function common.setRecord(user: User, key: string, value: string)
	core.record(user, common.quest.records, key, value)
end

function common.retryInput(user: User, index: number, question: string): boolean
	while not core.input(user, index) do
		if not user:speaker(core.checkNpc):askYesNo(question, { noEsc = true, playerSpeaks = true }) then
			return false
		end
	end
	return true
end

function common.fieldUsers(instance: Instance, fieldId: number): { { id: number, x: number, y: number, alive: boolean } }
	local field = instance:field(fieldId)
	if field == nil then
		return {}
	end
	return field:users()
end

function common.tell(instance: Instance, fieldId: number, text: string)
	for _, entry in common.fieldUsers(instance, fieldId) do
		instance:message(entry.id, text)
	end
end

function common.warpLiving(instance: Instance, fromField: number, toField: number)
	for _, entry in common.fieldUsers(instance, fromField) do
		if entry.alive then
			instance:warp(entry.id, toField, 0)
		end
	end
end

function common.spawnOnce(instance: Instance, fieldId: number, mobId: number, spots: { { x: number, y: number } })
	if instance:mobCount(fieldId, mobId) > 0 then
		return
	end
	for _, spot in spots do
		instance:spawnMobs(fieldId, mobId, spot.x, spot.y, 1)
	end
end

function common.freshBan(instance: Instance, characterId: number): boolean
	local state = instance.state
	local last = state.banAt
	if type(last) ~= "table" then
		last = {}
		state.banAt = last
	end
	local key = tostring(characterId)
	local now = os.time()
	local previous = last[key]
	if type(previous) == "number" and now - previous < banRepeatSeconds then
		return false
	end
	last[key] = now
	return true
end

function common.remaining(state: { [string]: any }?, deadlineKey: string, fallback: number): number
	if state == nil then
		return fallback
	end
	local deadline = state[deadlineKey]
	if type(deadline) == "number" then
		return math.max(1, deadline - os.time())
	end
	return fallback
end

return common
