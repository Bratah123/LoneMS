--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")

local common = {}

common.number = 1

common.step = {
	lair = 33136,
	boogies = 33137,
	forest = 33138,
	empress = 33139,
	promise = 33140,
	price = 33141,
	complete = 33142,
}

common.units = {
	lair = 80,
	boogies = 100,
	forest = 50,
	empress = 50,
	promise = 80,
	price = 120,
	complete = 200,
}

common.quest = {
	bowmen = 33150,
	runFlag = 33151,
	run = 33152,
	siblingsFlag = 33153,
	belle = 33157,
	memories = 33158,
}

common.field = {
	nightSky = 350011000,
	defined = 350011001,
	airship = 350011010,
	landing = 350011020,
	skyJump = 350011021,
	den1 = 350011100,
	den2 = 350011200,
	den3 = 350011300,
	den4 = 350011800,
	den5 = 350011900,
	wireRoute = 350011400,
	wireClimb = 350011410,
	railway = 350011420,
	siloArrival = 350011430,
	siloChain = 350011440,
	siloRun = 350011450,
	chase = 350011500,
	cliff = 350011600,
	dropship = 350011700,
	ereveMorning = 350012000,
	ereveRoad = 350012010,
	ereveGarden = 350012020,
	edelstein = 350012030,
	hospital = 350013000,
	mind1 = 350013100,
	mind2 = 350013200,
	mind3 = 350013300,
	meanwhile = 350013400,
	mind4 = 350013500,
	hospitalAfter = 350013600,
	corridor = 350013601,
}

common.npc = {
	gupi = 1540454,
	dolpi = 1540455,
	lepi = 1540456,
	gupiActor = 1540502,
	dolpiActor = 1540503,
	lepiActor = 1540504,
	cygnus = 1540450,
	neinheart = 1540451,
	claudine = 1540452,
	gelimer = 1540470,
	orchid = 1540490,
	arkarium = 1540528,
	hilla = 1540529,
	boogies = 1540485,
	pulverizer = 1540486,
	flickering = 1540506,
	exitDoor = 1540501,
	belle = 1540511,
	grendel = 1540514,
	memoryGuide = 1540530,
	memoryGuideRabbit = 1540500,
	whiteMage = 1540524,
	curiousSpirit = 1540519,
	gruffSpirit = 1540520,
	aria = 1540481,
	phantom = 1540482,
}

common.item = {
	bunnyDoll = 4000890,
	coveringFire = { 2023418, 2023419, 2023420 },
}

common.scene = {
	airshipIntro = "a1",
	denBriefing = "d1",
	wireRoute = "w1",
	wireClimb = "w2",
	railway = "w3",
	siloChain = "s1",
	siloRun = "r1",
	ereveMorning = "e0",
	ereveGarden = "e2",
	edelstein = "e3",
	hospital = "h1",
	mind1 = "g1",
	mind2 = "g2",
	mind3 = "g3",
	meanwhile = "g4",
	mind4 = "g5",
}

do
	local used: { [string]: string } = {}
	for name, key in common.scene :: { [string]: string } do
		assert(used[key] == nil, `black heaven act 1 scenes {used[key]} and {name} share the key {key}`)
		used[key] = name
	end
end

local sceneQuest = 33120
local seenValue = "1"

function common.theAct(): core.Act
	return core.actByNumber(common.number)
end

function common.next(user: User, key: string, units: number?)
	core.next(user, common.theAct(), key, units)
end

function common.enterChapterAt(user: User, key: string, fieldId: number)
	local chapter = core.chapter(common.theAct(), key)
	if chapter == nil then
		return
	end
	core.setCheckpoint(user, common.number, key)
	direction.finish(user)
	user:createInstance(core.eventName(common.number, key), fieldId, false)
end

function common.finishStep(user: User, questId: number, units: number)
	if user:questState(questId) == 2 then
		return
	end
	core.step(user, questId, true)
	core.exp(user, units)
end

function common.seen(user: User, key: string): boolean
	return user:questEx(sceneQuest, key) == seenValue
end

function common.markSeen(user: User, key: string)
	user:quest(sceneQuest):setEx(key, seenValue)
end

function common.state(user: User): { [string]: any }?
	return user.instanceState
end

function common.say(user: User, npcId: number, face: number, text: string)
	core.say(user, npcId, face, text)
end

function common.plain(user: User, npcId: number, text: string)
	user:speaker(npcId):sayNext(text, { noEsc = true })
end

function common.portrait(user: User, npcId: number, text: string)
	user:speaker(npcId):sayNext(text, { boxChat = true, noEsc = true })
end

function common.me(user: User, text: string)
	core.me(user, text)
end

function common.talkScene(user: User)
	direction.begin(user, { lock = false })
end

function common.endScene(user: User)
	direction.finish(user)
end

function common.spawn(user: User, templateId: number, x: number, y: number, flip: boolean?): number
	local object = user.field:findNpc(templateId)
	if object == 0 then
		object = user.field:spawnNpc(templateId, x, y, { flip = flip })
	end
	return object
end

function common.remove(user: User, templateId: number)
	local object = user.field:findNpc(templateId)
	if object ~= 0 then
		user.field:removeNpc(object)
	end
end

function common.act1Field(fieldId: number): boolean
	return fieldId >= 350011000 and fieldId < 350014000
end

function common.cinematic(user: User, name: string, ms: number)
	user:showDirectionEffect(`Map/Effect2.img/blackHeavenCinematic/{name}`, ms, 0, 0, { z = 0, npc = 0, screenLayer = true })
end

function common.still(user: User, name: string, ms: number)
	user:showDirectionEffect(`Map/Effect2.img/blackHeaven/{name}`, ms, 0, 0, { z = 0, npc = 0, screenLayer = true })
end

function common.screen(user: User, name: string)
	user:screenEffect(`Map/Effect2.img/blackHeaven/{name}`)
end

function common.flagOf(state: { [string]: any }?, key: string): boolean
	return state ~= nil and state[key] == true
end

function common.numberOf(state: { [string]: any }?, key: string): number
	if state == nil then
		return 0
	end
	local value = state[key]
	if type(value) == "number" then
		return value
	end
	return 0
end

return common
