--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")

local common = {}

common.number = 2

common.step = {
	stomach = 33143,
	disguise = 33144,
	intruders = 33145,
	shapeshifter = 33146,
	carrier = 33147,
	francis = 33148,
	complete = 33149,
}

common.units = {
	stomach = 50,
	disguise = 50,
	intruders = 80,
	shapeshifter = 120,
	carrier = 160,
	francis = 100,
	complete = 200,
}

common.quest = {
	athena = 33164,
	sparrows = 33165,
	rations = 33166,
	reportToCygnus = 33167,
	findNeinheart = 33168,
	slap = 33169,
	bossRecord = 33132,
	stage4 = 33133,
	stage5 = 33134,
	stage6 = 33135,
}

common.record = {
	objectiveDone = "no",
	faker = "faker",
	boss = "boss",
	stage4 = "clear",
	stage5 = "clear2",
	stage6 = "clear3",
	dummy = "dummy",
	dummyClear = "clear",
}

common.field = {
	farewellCommon = 350020000,
	farewellCygnus = 350020001,
	farewellPhantom = 350020002,
	evanLivingRoom = 350020004,
	evanYard = 350020005,
	evanYardAfter = 350020006,
	lumiYard = 350020008,
	demonYard = 350020010,
	resistanceSquare = 350020011,
	resistanceQuiet = 350020012,
	dualRoom = 350020014,
	dualRoomAfter = 350020015,
	adventurerHill = 350020016,
	boarding = 350020023,
	departure = 350020090,
	view = 350020091,
	frontDeck = 350020100,
	centralDeck = 350020110,
	mainDeck = 350020120,
	sparrowFront = 350020200,
	sparrowCentral = 350020300,
	waistDeck = 350020400,
	conference = 350020700,
	hallway = 350020800,
	storage = 350021300,
	tiedUp = 350022000,
	raidStorage = 350022010,
	corridor1 = 350022100,
	corridor2 = 350022200,
	corridor3 = 350022300,
	raidWaist = 350022400,
	corridor4 = 350022600,
	corridor5 = 350022700,
	battleDeck = 350023000,
	deck1 = 350023100,
	deck2 = 350023200,
	deck3 = 350023300,
	deck4 = 350023400,
	deck5 = 350023500,
	deck6 = 350023600,
	aboveDeck = 350024000,
	inFog = 350024001,
	midnight = 350024002,
	revealed = 350024010,
	nightConference = 350024100,
	nightWaist = 350024200,
	nightWaistChase = 350024201,
	nightHallway = 350024300,
	bedroom1 = 350024400,
	bedroom2 = 350024500,
	bedroom3 = 350024600,
	barrelDeck = 350024700,
	blueprintDeck = 350024701,
}

common.npc = {
	cygnus = 1540450,
	neinheart = 1540451,
	claudine = 1540452,
	athena = 1540453,
	gupi = 1540454,
	dolpi = 1540455,
	lepi = 1540456,
	kyrin = 1540457,
	francis = 1540460,
	francisBarrel = 1540467,
	francisActor = 1540477,
	francisUpsideDown = 1540468,
	baroq = 1540469,
	hiver = 1540474,
	oz = 1540480,
	athenaActor = 1540550,
	sparrowSoldier = 1540551,
	angryResistance = 1540552,
	angryCygnus = 1540553,
	neinheartFake = 1540558,
	brighton = 1540611,
	belle = 1540612,
	checky = 1540610,
	cygnusSoldier = 1540458,
	mihile = 1540412,
	hawkeye = 1540413,
	mastema = 1540417,
	kaiser = 1540420,
	beta = 1540422,
	ladySyl = 1540423,
	ryden = 1540437,
	sugar = 1540425,
	tess = 1540426,
	rondo = 1540428,
	utah = 1540403,
	anna = 1540402,
	lania = 1540404,
	phantomCygnus = 1540409,
}

common.mob = {
	baroq = 8240039,
	francis = 8240038,
	doll = 8240029,
	flyingDisguise = 8240018,
	carrier = 8240019,
	carrierScenery = 8240046,
	missile = 8240020,
	bomberA = 8240010,
	bomberB = 8240012,
	eleanor = 8240049,
}

common.item = {
	hardtack = 2010029,
	starSugar = 2010030,
}

common.rations = 50

common.scene = {
	farewell = "fw",
	boarded = "bd",
	departed = "dp",
	sparrowCaught = "sp",
	siblings = "sb",
	raidBriefing = "r0",
	raidWaist = "r4",
	battleBriefing = "d0",
	victory = "g0",
	fog = "g1",
	reveal = "g2",
	midnight = "n0",
	nightMeeting = "n1",
	chase = "n2",
}

do
	local used: { [string]: string } = {}
	for name, key in common.scene :: { [string]: string } do
		assert(#key <= 3, `black heaven act 2 scene key {key} is longer than 3 characters`)
		assert(used[key] == nil, `black heaven act 2 scenes {used[key]} and {name} share the key {key}`)
		used[key] = name
	end
end

local chapterCreateGapMs = 3000

function common.next(user: User, key: string)
	core.nextIn(user, common.number, key, nil)
end

function common.nextAfterGap(user: User, key: string)
	direction.begin(user)
	user:delay(chapterCreateGapMs)
	common.next(user, key)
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

function common.lock(user: User)
	direction.begin(user)
end

function common.done(user: User)
	direction.finish(user)
end

function common.startQuest(user: User, questId: number)
	local quest = user:quest(questId)
	if quest.state == 0 then
		quest:forceStart()
	end
end

function common.finishQuest(user: User, questId: number)
	local quest = user:quest(questId)
	if quest.state == 0 then
		quest:forceStart()
	end
	if quest.state == 1 then
		quest:forceComplete()
	end
end

function common.finishStep(user: User, questId: number, units: number)
	common.startQuest(user, questId)
	core.finishStep(user, questId, units)
end

function common.questDone(user: User, questId: number): boolean
	return user:questState(questId) == 2
end

function common.questOpen(user: User, questId: number): boolean
	return user:questState(questId) == 1
end

function common.finishDummy(user: User, questId: number)
	core.record(user, core.quest.inputDone, common.record.dummy, common.record.dummyClear)
	common.finishQuest(user, questId)
end

function common.spawn(user: User, templateId: number, x: number, y: number, flip: boolean?): number
	return core.spawnNpc(user, templateId, x, y, flip)
end

function common.remove(user: User, templateId: number)
	core.removeNpc(user, templateId)
end

function common.npcAction(user: User, templateId: number, action: string)
	local object = user.field:findNpc(templateId)
	if object ~= 0 then
		user.field:npcAction(object, action)
	end
end

function common.avatarEffect(user: User, name: string)
	user:showAvatarOriented(`Effect/OnUserEff.img/blackHeaven/{name}`)
end

local soundPath = "SoundEff.img/blackHeaven/"

function common.sound(user: User, name: string)
	user:fieldSound(soundPath .. name)
end

function common.fieldUsers(instance: Instance, fieldId: number): { number }
	local ids: { number } = {}
	local field = instance:field(fieldId)
	if field ~= nil then
		for _, entry in field:users() do
			table.insert(ids, entry.id)
		end
	end
	return ids
end

function common.tell(instance: Instance, fieldId: number, text: string)
	for _, id in common.fieldUsers(instance, fieldId) do
		instance:message(id, text)
	end
end

function common.credited(instance: Instance, killerId: number, fieldId: number): number
	if killerId ~= 0 then
		return killerId
	end
	local here = common.fieldUsers(instance, fieldId)
	if #here > 0 then
		return here[1]
	end
	local members = instance:members()
	return members[1] or 0
end

return common
