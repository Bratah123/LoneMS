--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")

local common = {}

common.number = 6

common.step = {
	lotus = 33278,
	gelimer = 33279,
	ending = 33280,
}

common.units = {
	lotus = 100,
	gelimer = 100,
	farewell = 450,
}

common.quest = {
	athena = 33281,
	claudine = 33282,
	neinheart = 33283,
	cygnus = 33284,
	memories = 33287,
	whereDidSheGo = 33289,
	poisonGas = 33265,
}

common.tremble = {
	normal = { 33259, 33260, 33264 },
	easy = { 33290, 33291, 33292 },
}

common.field = {
	lobby = 350060000,
	coreHub = 350061000,
	lotusWakes = 350061100,
	forestOfPeace = 350061110,
	lastWords = 350061120,
	hoursLater = 350061130,
	aboveEdelstein = 350061140,
	corridorHub = 350062000,
	corridor2 = 350062110,
	corridor3 = 350062130,
	corridor4 = 350062150,
	quarters = 350062100,
	gasRoom = 350062170,
	edelsteinDark = 350062171,
	edelsteinBombs = 350062172,
	amongClouds = 350062173,
	orchidVow = 350062200,
	poisonHub = 350062400,
	duel = 350062410,
	escapePod = 350062500,
	podLaunch = 350062501,
	podBurst = 350062600,
	sinking = 350062900,
	pickup = 350063000,
	catwalk1 = 350063001,
	catwalk2 = 350063002,
	deck1 = 350063003,
	deck2 = 350063004,
	falling = 350063005,
	warEnded = 350063006,
	lumiereProw = 350063007,
	lumiereDeck = 350063100,
	edelsteinBright = 350063101,
	farewellDeck = 350063200,
	walkOff = 350063201,
	credits = 350063202,
	deepForest = 350063500,
}

common.npc = {
	gelimer = 1540470,
	gelimerActor = 1540714,
	orchid = 1540490,
	orchidActor = 1540740,
	lotus = 1540495,
	francis = 1540460,
	francisActor = 1540484,
	athena = 1540453,
	athenaActor = 1540736,
	claudine = 1540452,
	claudineActor = 1540737,
	neinheart = 1540451,
	neinheartActor = 1540741,
	cygnus = 1540450,
	gupi = 1540454,
	dolpi = 1540455,
	lepi = 1540456,
	gupiActor = 1540733,
	checky = 1540610,
	cutie = 1540536,
	elex = 1540742,
	arkarium = 1540528,
	guwaru = 1540707,
	xenoroidA = 1540754,
	xenoroidB = 1540755,
	escapeShip = 1540730,
	lever = 1540717,
	youngOrchid = 1540522,
	youngLotus = 1540523,
	moco = 1540446,
}

common.scene = {
	arrival = "ar",
	attempt = "la",
	lotusWakes = "c1",
	forest = "c2",
	lastWords = "c3",
	quarters = "q1",
	poisonTalk = "p0",
	podTalk = "p5",
	sinking = "e0",
	handOver = "e1",
	deadEnd = "e2",
	teardrop = "e3",
}

do
	local used: { [string]: string } = {}
	for name, key in common.scene :: { [string]: string } do
		assert(used[key] == nil, `black heaven act 6 scenes {used[key]} and {name} share the key {key}`)
		used[key] = name
	end
end

common.sound = {
	explosion = "SoundEff.img/blackHeaven/explosion3",
	lever = "SoundEff.img/blackHeaven/lever",
	gas = "Ambience.img/gal_gas",
	whiteOut = "Field.img/BlackHeavenBoss/WhiteOut",
}

function common.theAct(): core.Act
	return core.actByNumber(common.number)
end

function common.next(user: User, key: string, units: number?)
	core.next(user, common.theAct(), key, units)
end

function common.enterAt(user: User, key: string, fieldId: number)
	core.enterChapterAt(user, common.number, key, fieldId)
end

function common.seen(user: User, key: string): boolean
	return core.seen(user, common.number, key)
end

function common.markSeen(user: User, key: string)
	core.markSeen(user, common.number, key)
end

function common.unmark(user: User, key: string)
	user:quest(core.actQuest(common.number)):removeEx(key)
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

function common.me(user: User, text: string)
	core.me(user, text)
end

function common.ask(user: User, text: string): boolean
	return user:speaker(core.checkNpc):askYesNo(text, { noEsc = true, playerSpeaks = true })
end

function common.say(user: User, npcId: number, face: number, text: string)
	core.say(user, npcId, face, text)
end

function common.plain(user: User, npcId: number, text: string)
	core.plain(user, npcId, text)
end

function common.portrait(user: User, npcId: number, text: string)
	core.portrait(user, npcId, text)
end

function common.spawn(user: User, templateId: number, x: number, y: number, flip: boolean?): number
	return core.spawnNpc(user, templateId, x, y, flip)
end

function common.remove(user: User, templateId: number)
	core.removeNpc(user, templateId)
end

function common.act(user: User, templateId: number, action: string)
	local object = user.field:findNpc(templateId)
	if object ~= 0 then
		user.field:npcAction(object, action)
	end
end

function common.whiteFlash(user: User, ms: number)
	user:blind(true, 255, 255, 255, 255, ms)
	user:delay(ms)
	user:blind(false, 0, 255, 255, 255, ms)
end

function common.fadeBlack(user: User, ms: number)
	user:blind(true, 255, 0, 0, 0, ms)
	user:delay(ms)
end

function common.clearBlack(user: User, ms: number)
	user:blind(false, 0, 0, 0, 0, ms)
end

function common.questDone(quest: Quest)
	if quest.state == 0 then
		quest:forceStart()
	end
	if quest.state ~= 2 then
		quest:forceComplete()
	end
end

function common.actRunning(user: User): boolean
	return user:questState(core.actQuest(common.number)) == 1
end

return common
