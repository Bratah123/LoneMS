--!strict
local boss = require("lib/boss")

local cygnus = {}

cygnus.npc = {
	informant = 2143004,
	hallowedGuide = 2143003,
}

cygnus.item = {
	dreamKey = 4032923,
	thunderStone = 2430200,
	spiritStones = { 4000660, 4000661, 4000662, 4000663 },
}

local ENTRANCE = 271040000
local CHAMBER = 271040100
local GARDEN = 271040300
local REAR_GARDEN_FIRST_CLEAR = 271040200
local REAR_GARDEN = 271040210
local HALL_OF_HONOR = 271030600
local HALLOWED_GROUND_GATE = 271030200
local KNIGHT_DISTRICT_2 = 271030000
local KNIGHT_DISTRICT_2_RETURN = 271000300
local KNIGHT_DISTRICT_2_RETURN_PORTAL = "in00"
local START_PORTAL = "sp"
local HALLOWED_GROUND_PORTAL = "out00"
local SHARED_INSTANCE = 0

local QUEST_NOT_STARTED = 0
local QUEST_STARTED = 1
local QUEST_COMPLETED = 2
local GARDEN_QUEST = 31149
local GARDEN_FOUND_RECORD = "find"
local DREAM_KEY_QUEST = 31151
local REAR_GARDEN_QUEST = 31154

local DREAM_KEY_RECORD = "cygnus.dream_key"
local DREAM_KEY_PERIOD = "day"
local DREAM_KEY_MADE = 1
local SPIRIT_STONE_COST = 1
local DREAM_KEY_GAINED = 1

type HallowedGround = {
	field: number,
	label: string,
	needsDreamKeyQuest: boolean,
}

local HALLOWED_GROUNDS: { HallowedGround } = {
	{ field = 271030201, label = "Hallowed Ground of Dawn", needsDreamKeyQuest = false },
	{ field = 271030202, label = "Hallowed Ground of Blaze", needsDreamKeyQuest = false },
	{ field = 271030203, label = "Hallowed Ground of Wind", needsDreamKeyQuest = false },
	{ field = 271030204, label = "Hallowed Ground of Night", needsDreamKeyQuest = false },
	{ field = 271030205, label = "Hallowed Ground of Thunder", needsDreamKeyQuest = true },
}

cygnus.text = {
	menu = "#e<Boss: Cygnus Expedition>#n\r\nAre you ready to fight Empress Cygnus?",
	notLeader = "Please have your party leader speak to me.",
	leave = "Would you like to leave the fight?",
	gardenFound = "Let's go report to Alex.",
	gardenNotClear = "You must defeat all the knights before returning to Cygnus's Chamber.",
	hallowedGreeting = "So you want to go to the Hallowed Ground? Oh yeah, we discovered a new Hallowed Ground. I hear the key to the Cygnus Garden can be found there. Please continue doing your best to bring peace to our world.",
	stonesMissing = "The five kinds of stones are not all gathered.",
	noSpace = "You don't have enough inventory space.",
	dreamKeyMade = "You combined all five stones and made a Dream Key.",
	dreamKeyHeld = "You can only carry one Dream Key.",
	dreamKeyMadeToday = "Only one Dream Key can be made per day. Come back tomorrow.",
}

local function noReqItem(itemId: number): string
	return `The party leader needs a #b#t{itemId}##k to enter Cygnus's Chamber.`
end

cygnus.mode = {
	normal = {
		key = "normal",
		label = "Cygnus",
		event = "cygnus",
		difficulty = 1,
		fields = { CHAMBER, GARDEN },
		entrance = ENTRANCE,
		entranceNpc = cygnus.npc.informant,
		lives = { count = 1, pool = "perMember", fields = { CHAMBER, GARDEN }, display = "none" },
		encounter = {
			standIn = 8850012,
			bossX = -150,
			bossY = 115,
			garden = GARDEN,
			weatherItem = 5120043,
			openingMs = 10000,
			genesisAttack = 4,
			genesisDelay = 1500,
			fsmHeal = 1,
			fsmTickMs = 1000,
			gardenWave = 2,
			gardenX = -551,
			gardenY = 113,
		},
	} :: boss.Mode,
}

local modes: { boss.Mode } = { cygnus.mode.normal }
cygnus.modes = modes

local function exitFor(user: User, mode: boss.Mode, cleared: boolean): number
	if cleared and user:questState(REAR_GARDEN_QUEST) ~= QUEST_COMPLETED then
		return REAR_GARDEN_FIRST_CLEAR
	end
	return REAR_GARDEN
end

cygnus.boss = boss.define({
	group = "cygnus",
	modes = modes,
	pickMode = "entrance",
	text = {
		menu = cygnus.text.menu,
		notLeader = cygnus.text.notLeader,
		confirm = function(mode: boss.Mode): string
			return `{cygnus.text.menu}\r\n\r\nWill your party face #b{mode.label}#k? You will have 30 minutes, and a fallen warrior cannot return.`
		end,
		leave = cygnus.text.leave,
		noReqItem = noReqItem,
	},
	exit = exitFor,
	returnField = REAR_GARDEN,
	reqItem = "consume",
	fightSeconds = 30 * 60,
	afterClear = "loot",
	lootSeconds = 5 * 60,
	showClock = true,
	startOn = "enter",
})

local function insideRun(user: User): boolean
	return user.instanceId ~= SHARED_INSTANCE
end

function cygnus.talk(npc: Npc, user: User)
	if user.fieldId == CHAMBER then
		cygnus.boss:leave(npc, user)
		return
	end
	if user.fieldId ~= ENTRANCE then
		log(`{user.name} talked to the Cygnus informant outside the Cygnus Garden, in field {user.fieldId}`)
		return
	end
	cygnus.boss:acceptParty(npc, user)
end

function cygnus.portalNpc(user: User)
	if user.fieldId ~= ENTRANCE and user.fieldId ~= CHAMBER then
		log(`{user.name} used an in_cygnus portal in field {user.fieldId}, which is no Cygnus field`)
		return
	end
	user:openNpc(cygnus.npc.informant)
end

function cygnus.returnFromGarden(user: User)
	if user.fieldId ~= GARDEN or not insideRun(user) then
		log(`{user.name} used the Scrubby Garden exit outside a Cygnus run, in field {user.fieldId}`)
		return
	end
	if user.field:mobCount() > 0 then
		user:message(cygnus.text.gardenNotClear, "notice")
		return
	end
	user:warp(CHAMBER, START_PORTAL)
end

function cygnus.leaveRearGarden(user: User)
	if user.fieldId ~= REAR_GARDEN_FIRST_CLEAR and user.fieldId ~= REAR_GARDEN then
		log(`{user.name} used an out_cygnusBackGarden portal in field {user.fieldId}, which is no rear garden`)
		return
	end
	user:warp(ENTRANCE, START_PORTAL)
end

function cygnus.enterGarden(user: User)
	if user.fieldId ~= HALL_OF_HONOR then
		log(`{user.name} used an in_cygnusGarden portal in field {user.fieldId}, which is not the Hall of Honor`)
		return
	end
	local quest = user:quest(GARDEN_QUEST)
	if quest.state == QUEST_STARTED and quest.record ~= GARDEN_FOUND_RECORD then
		quest:setRecord(GARDEN_FOUND_RECORD)
		user:message(cygnus.text.gardenFound)
	end
	user:warp(ENTRANCE, START_PORTAL)
end

function cygnus.leaveKnightDistrict(user: User)
	if user.fieldId ~= KNIGHT_DISTRICT_2 then
		log(`{user.name} used a BPReturn_Cygnus portal in field {user.fieldId}, which is not Knight District 2`)
		return
	end
	user:warp(KNIGHT_DISTRICT_2_RETURN, KNIGHT_DISTRICT_2_RETURN_PORTAL)
end

function cygnus.openHallowedGuide(user: User)
	if user.fieldId ~= HALLOWED_GROUND_GATE then
		log(`{user.name} used a spirit00 portal in field {user.fieldId}, which is not the Hallowed Ground gate`)
		return
	end
	user:openNpc(cygnus.npc.hallowedGuide)
end

local function hallowedGroundsFor(user: User): { HallowedGround }
	local thunderOpen = user:questState(DREAM_KEY_QUEST) ~= QUEST_NOT_STARTED
	local grounds: { HallowedGround } = {}
	for _, ground in HALLOWED_GROUNDS do
		if thunderOpen or not ground.needsDreamKeyQuest then
			table.insert(grounds, ground)
		end
	end
	return grounds
end

function cygnus.talkHallowedGuide(npc: Npc, user: User)
	local grounds = hallowedGroundsFor(user)
	local choices: { string } = {}
	for _, ground in grounds do
		table.insert(choices, `#b{ground.label}#k`)
	end
	local choice = npc:askMenu(cygnus.text.hallowedGreeting, choices)
	local ground = grounds[choice + 1]
	if ground == nil then
		log(`{user.name} picked Hallowed Ground choice {choice} of {#grounds}`)
		return
	end
	user:warp(ground.field, HALLOWED_GROUND_PORTAL)
end

local function holdsSpiritStones(user: User): boolean
	for _, stone in cygnus.item.spiritStones do
		if not user:hasItem(stone, SPIRIT_STONE_COST) then
			return false
		end
	end
	return true
end

local function dreamKeyExchange(): { [number]: number }
	local items: { [number]: number } = { [cygnus.item.dreamKey] = DREAM_KEY_GAINED }
	for _, stone in cygnus.item.spiritStones do
		items[stone] = -SPIRIT_STONE_COST
	end
	return items
end

function cygnus.makeDreamKey(npc: Npc, user: User)
	if not holdsSpiritStones(user) then
		npc:sayOk(cygnus.text.stonesMissing)
		return
	end
	if user:hasItem(cygnus.item.dreamKey) then
		npc:sayOk(cygnus.text.dreamKeyHeld)
		return
	end
	if user:timedRecord(DREAM_KEY_RECORD, DREAM_KEY_PERIOD) >= DREAM_KEY_MADE then
		npc:sayOk(cygnus.text.dreamKeyMadeToday)
		return
	end
	local exchange = dreamKeyExchange()
	if not user:canExchange(exchange) then
		npc:sayOk(cygnus.text.noSpace)
		return
	end
	if not user:exchange(exchange) then
		log(`{user.name} lost the Dream Key exchange after canExchange passed`)
		npc:sayOk(cygnus.text.noSpace)
		return
	end
	if not user:setTimedRecord(DREAM_KEY_RECORD, DREAM_KEY_PERIOD, DREAM_KEY_MADE) then
		log(`{user.name} made a Dream Key but today's mark was not saved`)
	end
	npc:sayOk(cygnus.text.dreamKeyMade)
end

return cygnus
