--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")

local common = {}

common.number = 3

common.step = {
	danger = 33171,
	helm = 33172,
	mechanic = 33173,
	why = 33174,
	hope = 33175,
	cleared = 33176,
}

common.units = {
	danger = 200,
	helm = 100,
	mechanic = 150,
	why = 150,
	hope = 300,
	cleared = 400,
}

common.quest = {
	brokenShips = 33178,
	fixedShips = 33180,
	rescue = 33181,
	crewTwo = 33182,
	crewThree = 33183,
	allSaved = 33184,
	steel = 33185,
	bolts = 33186,
	fuel = 33187,
	pilot = 33188,
	shipLayer = 33189,
	shipLayerTwo = 33190,
}

common.record = {
	rescued = "no",
	crewTwo = "faker1",
	crewThree = "faker2",
	allSaved = "faker3",
	pilotKill = "kill",
	pilotClear = "clear",
	inputDummy = "dummy",
}

common.field = {
	night = 350031000,
	dawn = 350031001,
	briefing = 350031002,
	conference = 350031003,
	mainDeck = 350031004,
	waistDeck = 350031005,
	hallway = 350031006,
	bedroomOne = 350031007,
	attack = 350031009,
	quietHall = 350031010,
	breach = 350031100,
	crowd = 350031200,
	bedroomTwo = 350031300,
	bedroomThree = 350031400,
	prison = 350031500,
	emptyCell = 350031501,
	pilothouse = 350031600,
	hangarDeck = 350032000,
	aboveDeckOne = 350032100,
	aboveDeckTwo = 350032200,
	aboveDeckThree = 350032300,
	corner = 350032400,
	takeoff = 350032401,
	shooter = 350032500,
	forceField = 350033000,
	rescueFlight = 350033001,
	lastWords = 350033002,
	coreRoom = 350033003,
	hoursLater = 350033004,
	aboveDeckNight = 350033100,
	quarrel = 350033200,
	hearing = 350033201,
	farewell = 350033202,
	smallShip = 350033203,
}

common.npc = {
	cygnus = 1540450,
	neinheart = 1540451,
	claudine = 1540452,
	athena = 1540453,
	kyrin = 1540457,
	cygnusJuror = 1540458,
	resistanceJuror = 1540459,
	francis = 1540460,
	gelimer = 1540470,
	lotus = 1540495,
	checky = 1540610,
	brighton = 1540611,
	belle = 1540612,
	flyingChecky = 1540614,
	flyingBrighton = 1540615,
	flyingBelle = 1540616,
	cygnusSoldier = 1540617,
	resistanceSoldier = 1540618,
	resistanceSoldierTwo = 1540619,
	belleRescue = 1540624,
	brightonRescue = 1540625,
	flyingResistance = 1540627,
	flyingClaudine = 1540628,
	cygnusSoldierTwo = 1540629,
	cygnusSoldierThree = 1540630,
	cygnusSoldierFour = 1540631,
	resistanceSoldierThree = 1540632,
}

common.mob = {
	henchmen = { 8240050, 8240051, 8240052 },
	bunny = 8240029,
}

common.item = {
	steel = 4034229,
	bolts = 4034230,
	fuel = 4034231,
}

common.scene = {
	conference = "c3",
	deck = "d4",
	waist = "w5",
	hallway = "h6",
	bedroomOne = "b1",
	breach = "k1",
	crowd = "k2",
	bedroomTwo = "b2",
	bedroomThree = "b3",
	roomOne = "r1",
	roomTwo = "r2",
	roomThree = "r3",
	quietHall = "hc",
	pilothouse = "p6",
	corner = "g4",
	hangarDeck = "hd",
	takeoff = "t1",
	quietDeck = "a1",
}

common.francisKey = "fr"
common.francisFreed = "1"
common.francisLocked = "2"

do
	local used: { [string]: string } = { [common.francisKey] = "francis" }
	for name, key in common.scene :: { [string]: string } do
		assert(used[key] == nil, `black heaven act 3 scenes {used[key]} and {name} share the key {key}`)
		used[key] = name
	end
end

local soundPath = "SoundEff.img/blackHeaven/"
local resistanceJobLow = 3000
local resistanceJobHigh = 3712
local phantomBeginner = 2003
local phantomJobGroup = 24
local recordSet = "1"

function common.theAct(): core.Act
	return core.actByNumber(common.number)
end

function common.next(user: User, key: string, units: number?)
	core.nextIn(user, common.number, key, units)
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

function common.francisChoice(user: User): string
	return user:questEx(core.actQuest(common.number), common.francisKey)
end

function common.setFrancisChoice(user: User, value: string)
	user:quest(core.actQuest(common.number)):setEx(common.francisKey, value)
end

function common.freedFrancis(user: User): boolean
	return common.francisChoice(user) == common.francisFreed
end

function common.rescueRecord(user: User, key: string): boolean
	return user:questEx(common.quest.rescue, key) == recordSet
end

function common.state(user: User): { [string]: any }?
	return user.instanceState
end

function common.talk(user: User)
	direction.begin(user, { lock = false })
end

function common.cutscene(user: User)
	direction.begin(user)
end

function common.done(user: User)
	direction.finish(user)
end

function common.sound(user: User, name: string)
	user:fieldSound(soundPath .. name)
end

function common.askPortrait(user: User, npcId: number, text: string): boolean
	return user:speaker(npcId):askYesNo(text, { boxChat = true, noEsc = true })
end

function common.askPlain(user: User, npcId: number, text: string): boolean
	return user:speaker(npcId):askYesNo(text, { noEsc = true })
end

function common.askSelf(user: User, text: string, options: { string }): number
	return user:speaker(core.checkNpc):askMenu(text, options, { noEsc = true, playerSpeaks = true })
end

function common.isResistance(user: User): boolean
	return user.job >= resistanceJobLow and user.job <= resistanceJobHigh
end

function common.isPhantom(user: User): boolean
	return user.job == phantomBeginner or user.job // 100 == phantomJobGroup
end

function common.npcAction(user: User, templateId: number, action: string, repeatMs: number?)
	local object = user.field:findNpc(templateId)
	if object ~= 0 then
		user.field:npcAction(object, action, repeatMs)
	end
end

function common.npcReset(user: User, templateId: number)
	local object = user.field:findNpc(templateId)
	if object ~= 0 then
		user.field:npcResetAction(object)
	end
end

function common.flagOf(state: { [string]: any }?, key: string): boolean
	return core.flagOf(state, key)
end

function common.numberOf(state: { [string]: any }?, key: string): number
	return core.numberOf(state, key)
end

return common
