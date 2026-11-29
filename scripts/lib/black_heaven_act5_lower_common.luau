--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")

local common = {}

common.number = 5

common.step = {
	trust = 33273,
	d3First = 33274,
	d3Second = 33275,
	d1Third = 33276,
	clear = 33277,
}

common.units = {
	trust = 150,
	d3First = 100,
	d3Second = 100,
	d1Third = 150,
	clear = 200,
}

common.quest = {
	button1 = 33233,
	pipes1 = 33234,
	machine1 = 33235,
	button2 = 33236,
	pipes2 = 33237,
	machine2 = 33238,
	button3 = 33239,
	lever = 33247,
	claudine = 33248,
	athena = 33249,
	gasMask = 33250,
	martini = 33251,
	document1 = 33252,
	document2 = 33253,
	document3 = 33254,
	lightSwitch = 33255,
}

common.field = {
	deepHold = 350053000,
	roomOneFall = 350053900,
	roomOne = 350053920,
	roomOneOpen = 350053940,
	corridorTwo = 350053004,
	roomTwo = 350053100,
	roomTwoChase = 350053150,
	roomTwoHunt = 350053200,
	roomTwoBack = 350053250,
	roomTwoPuzzle = 350053300,
	roomTwoDoor = 350053350,
	corridorThree = 350053005,
	roomThree = 350053400,
	roomThreeHunt = 350053450,
	roomThreeBack = 350053500,
	roomThreePuzzle = 350053550,
	roomThreeDoor = 350053600,
	corridorFour = 350053006,
	trap = 350053650,
	siegeOne = 350053700,
	caughtOne = 350053750,
	siegeTwo = 350053800,
	caughtTwo = 350053850,
	rescue = 350053007,
	d3FirstHub = 350054000,
	d3FirstLift = 350054001,
	d3Climb = 350054100,
	d3Steps = 350054200,
	d3Drop = 350054300,
	d3FirstSecret = 350054500,
	d3SecondHub = 350055000,
	d3SecondLift = 350055001,
	d3Run = 350055100,
	d3Crack = 350055200,
	d3Fan = 350055300,
	d3Stairs = 350055400,
	d3SecondSecret = 350055500,
	d1ThirdHub = 350056000,
	d1ThirdSpare = 350056001,
	d7Lift = 350056009,
	glassOne = 350056100,
	glassTwo = 350056200,
	glassThree = 350056300,
	hangar = 350056400,
	drive = 350056500,
	d7Hub = 350058000,
	cargoOne = 350058050,
	leverRoom = 350058100,
	cargoTwo = 350058150,
	claudineRoom = 350058200,
	athenaRoom = 350058250,
	cargoThree = 350058300,
	gasCorridor = 350058500,
	lab = 350058600,
	labDark = 350058601,
	memory = 350058602,
	labAfter = 350058603,
	elevatorDeck = 350058700,
	elevator = 350058800,
	coreTop = 350058850,
}

common.npc = {
	orchid = 1540490,
	orchidActor = 1540709,
	francis = 1540460,
	gelimer = 1540470,
	monitor = 1540716,
	fallingPulverizer = 1540749,
	button = 1540703,
	puzzleDirections = 1540708,
	neinheart = 1540451,
	neinheartActor = 1540732,
	claudine = 1540452,
	claudineActor = 1540721,
	athena = 1540453,
	athenaActor = 1540722,
	athenaFalling = 1540498,
	belle = 1540616,
	brighton = 1540615,
	lever = 1540720,
	martini = 1540724,
	gasMaskRack = 1540723,
	hiddenDoor = 1540743,
	elevatorDoor = 1540711,
	finalElevatorDoor = 1540710,
	demolishizer = 1540753,
}

common.item = {
	pipePiece1 = 4034271,
	pipePiece2 = 4034278,
}

common.follower = {
	neinheart = 80001636,
	athena = 80001637,
	claudine = 80001638,
	belle = 80001615,
	brighton = 80001616,
}

common.skill = {
	demolishizer = 80001592,
}

common.mob = {
	repairoid = 8240084,
	failuroid = 8240089,
	laseroid = 8240090,
	lifteroid = 8240086,
	glassWall = 8240110,
	driveWall = 8240096,
}

common.scene = {
	trust = "L1",
	roomOneFall = "L2",
	corridorTwo = "L3",
	corridorThree = "L4",
	corridorFour = "L5",
	trap = "L6",
	d3First = "L7",
	d3Second = "L8",
	d1Third = "L9",
	glassStay = "LA",
	d7 = "LB",
	gas = "LC",
	ride = "LD",
	d3Steps = "LE",
}

do
	local used: { [string]: string } = {}
	for name, key in common.scene :: { [string]: string } do
		assert(used[key] == nil, `black heaven act 5 lower scenes {used[key]} and {name} share the key {key}`)
		used[key] = name
	end
end

local soundPath = "SoundEff.img/blackHeaven/"
local chapterCreateGapMs = 3000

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

function common.done(user: User)
	direction.finish(user)
end

function common.sound(user: User, name: string)
	user:fieldSound(soundPath .. name)
end

function common.next(user: User, key: string, units: number?)
	core.nextIn(user, common.number, key, units)
end

function common.nextAfterGap(user: User, key: string, units: number?)
	common.talk(user)
	user:delay(chapterCreateGapMs)
	common.next(user, key, units)
end

function common.npcAction(user: User, templateId: number, action: string)
	local object = user.field:findNpc(templateId)
	if object ~= 0 then
		user.field:npcAction(object, action)
	end
end

function common.escort(user: User, skills: { number })
	for _, skill in skills do
		user:createFollower(skill)
	end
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

function common.reactorState(instance: Instance, fieldId: number, name: string): number
	local field = instance:field(fieldId)
	if field == nil then
		return -1
	end
	local reactor = field:reactorByName(name)
	if reactor == nil then
		return -1
	end
	return reactor.state or -1
end

function common.setReactor(instance: Instance, fieldId: number, name: string, state: number)
	local field = instance:field(fieldId)
	if field == nil then
		return
	end
	local reactor = field:reactorByName(name)
	if reactor ~= nil and reactor.state ~= state then
		field:setReactorState(name, state)
	end
end

function common.questDone(user: User, questId: number): boolean
	return user:questState(questId) == 2
end

function common.finishQuest(user: User, questId: number)
	local quest = user:quest(questId)
	if quest.state == 0 then
		quest:forceStart()
	end
	if quest.state ~= 2 then
		quest:forceComplete()
	end
end

return common
