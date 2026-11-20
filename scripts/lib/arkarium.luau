--!strict
local boss = require("lib/boss")

local arkarium = {}

arkarium.npc = {
	statue = 2144017,
	crackStatue = 2144018,
}

local CRACK_IN_TIME = 272000000
local LEAFRE_OF_PAST = 272010000
local DIMENSIONAL_SCHISM = 272020000
local TEMPLE_OF_TIME_2 = 272020100
local ENTRANCE = 272020110
local ENTRANCE_PORTAL = "sp"
local ALTAR_PORTAL = "sp"
local SHARED_INSTANCE = 0
local CRACK_LEAFRE_CHOICE = 0
local CRACK_SCHISM_CHOICE = 1

local NORMAL_ALTAR = 272020200
local NORMAL_PRISON_BASE = 272020300
local NORMAL_BACK_IN_TIME = 272020400
local EASY_ALTAR = 272020210
local EASY_PRISON_BASE = 272020310
local EASY_BACK_IN_TIME = 272020410
local PRISON_COUNT = 10

arkarium.text = {
	crackMenu = "#e<Crack in Time>#n\r\nThe past, the future, and somewhere in between... Where will you go?",
	crackLeafre = "Leafre of Past",
	crackSchism = "Dimensional Schism",
	statueMenu = "#e<Boss: Arkarium>#n\r\nChoose a mode.",
	easyChoice = "Easy (Level %d and above)",
	normalChoice = "Normal (Level %d and above)",
	notLeader = "Please have your party leader speak to me.",
	leave = "Will you end the battle and leave Arkarium's Altar?",
	summon = "You face me directly, after ruining all I've worked for.\r\n\r\n#rI suppose I should thank you. If you hadn't gone to the trouble of destroying my life's work, I would feel a slight pang of guilt at making you suffer before I demolish you.#k",
}

local function prisonsFrom(base: number): { number }
	local prisons = {}
	for index = 0, PRISON_COUNT - 1 do
		table.insert(prisons, base + index)
	end
	return prisons
end

local function fieldsOf(altar: number, prisons: { number }, backInTime: number): { number }
	local fields = { altar }
	for _, prison in prisons do
		table.insert(fields, prison)
	end
	table.insert(fields, backInTime)
	return fields
end

local function livesIn(altar: number, prisons: { number }): boss.Lives
	local fields = { altar }
	for _, prison in prisons do
		table.insert(fields, prison)
	end
	return { pool = "shared", count = "field", fields = fields, display = "remainLife" }
end

local function deathReturnsOf(prisons: { number }, backInTime: number): { [number]: number }
	local returns: { [number]: number } = {}
	for _, prison in prisons do
		returns[prison] = backInTime
	end
	return returns
end

local function makeMode(
	key: string,
	label: string,
	menuChoice: string,
	difficulty: number,
	altar: number,
	prisonBase: number,
	backInTime: number,
	encounter: { [string]: number }
): boss.Mode
	local prisons = prisonsFrom(prisonBase)
	encounter.altar = altar
	encounter.prisonBase = prisonBase
	encounter.prisonCount = PRISON_COUNT
	encounter.backInTime = backInTime
	return {
		key = key,
		label = label,
		menuChoice = menuChoice,
		event = `arkarium_{key}`,
		difficulty = difficulty,
		fields = fieldsOf(altar, prisons, backInTime),
		entrance = ENTRANCE,
		entranceNpc = arkarium.npc.statue,
		returnField = ENTRANCE,
		lives = livesIn(altar, prisons),
		deathReturns = deathReturnsOf(prisons, backInTime),
		encounter = encounter,
		altar = altar,
		prisons = prisons,
	}
end

arkarium.mode = {
	easy = makeMode("easy", "Easy Arkarium", arkarium.text.easyChoice, 0, EASY_ALTAR, EASY_PRISON_BASE, EASY_BACK_IN_TIME, {
		standIn = 8860007,
		boss = 8860005,
		clearDummy = 8860004,
		clone = 8860003,
		summonNpc = 2144021,
		rhinne = 2144016,
		npcX = 320,
		npcY = -181,
	}),
	normal = makeMode("normal", "Normal Arkarium", arkarium.text.normalChoice, 1, NORMAL_ALTAR, NORMAL_PRISON_BASE, NORMAL_BACK_IN_TIME, {
		standIn = 8860010,
		boss = 8860000,
		clearDummy = 8860004,
		clone = 8860003,
		summonNpc = 2144010,
		rhinne = 2144016,
		npcX = 320,
		npcY = -181,
	}),
}

local modes: { boss.Mode } = { arkarium.mode.easy, arkarium.mode.normal }
arkarium.modes = modes

arkarium.boss = boss.define({
	group = "arkarium",
	modes = modes,
	pickMode = "menu",
	menuOrder = { "easy", "normal" },
	text = {
		menu = arkarium.text.statueMenu,
		notLeader = arkarium.text.notLeader,
		confirm = function(mode: boss.Mode): string
			return `Will your party face #b{mode.label}#k? You will have 30 minutes.`
		end,
		leave = arkarium.text.leave,
	},
	exit = ENTRANCE,
	exitPortal = ENTRANCE_PORTAL,
	returnField = ENTRANCE,
	fightSeconds = 30 * 60,
	afterClear = "keepClock",
	showClock = true,
	startOn = "script",
	clearDiseases = { 174, 175, 177, 128 },
	encounter = {
		cloneX = 34,
		cloneY = 95,
		entryWeather = 5120056,
		banishWeather = 5120057,
		lastWaveWeather = 5120057,
		clearWeather = 5120026,
	},
})

local function modeByAltar(fieldId: number): boss.Mode?
	for _, mode in modes do
		if mode.altar == fieldId then
			return mode
		end
	end
	return nil
end

local function modeByPrison(fieldId: number): boss.Mode?
	for _, mode in modes do
		if table.find(mode.prisons, fieldId) ~= nil then
			return mode
		end
	end
	return nil
end

function arkarium.talkStatue(npc: Npc, user: User)
	if modeByAltar(user.fieldId) ~= nil then
		arkarium.boss:leave(npc, user)
		return
	end
	if user.fieldId ~= ENTRANCE then
		log(`{user.name} talked to the Netherworld Altar Statue outside Arkarium's Altar, in field {user.fieldId}`)
		return
	end
	arkarium.boss:acceptParty(npc, user)
end

function arkarium.portalNpc(user: User)
	if user.fieldId ~= ENTRANCE and modeByAltar(user.fieldId) == nil then
		log(`{user.name} used a portalNPC1 portal in field {user.fieldId}, which is no Arkarium field`)
		return
	end
	user:openNpc(arkarium.npc.statue)
end

function arkarium.talkArkarium(npc: Npc, user: User)
	if modeByAltar(user.fieldId) == nil then
		log(`{user.name} talked to Arkarium outside an altar, in field {user.fieldId}`)
		return
	end
	if not user.partyLeader then
		npc:sayOk(arkarium.text.notLeader)
		return
	end
	if npc:askAccept(arkarium.text.summon) then
		arkarium.boss:signal(user, "summon")
	end
end

function arkarium.prisonEnter(user: User)
	if modeByPrison(user.fieldId) == nil or user.instanceId == SHARED_INSTANCE then
		log(`{user.name} entered a Sinister Inner Lot outside an Arkarium run, in field {user.fieldId}`)
		return
	end
	arkarium.boss:signal(user, "prisonEnter")
end

function arkarium.prisonExit(user: User)
	local mode = modeByPrison(user.fieldId)
	if mode == nil or user.instanceId == SHARED_INSTANCE then
		log(`{user.name} used the Sinister Inner Lot exit outside an Arkarium run, in field {user.fieldId}`)
		return
	end
	if user.field.encounterRunning then
		arkarium.boss:signal(user, "prisonExit")
		return
	end
	user:warp(mode.altar, ALTAR_PORTAL)
end

function arkarium.openCrack(user: User)
	if user.fieldId ~= CRACK_IN_TIME then
		log(`{user.name} used a timeCrack portal in field {user.fieldId}, which is not the Crack in Time`)
		return
	end
	user:openNpc(arkarium.npc.crackStatue)
end

function arkarium.talkCrack(npc: Npc, user: User)
	if user.fieldId ~= CRACK_IN_TIME then
		log(`{user.name} talked to the Crack in Time statue in field {user.fieldId}`)
		return
	end
	local choice = npc:askMenu(
		arkarium.text.crackMenu,
		{ `#b{arkarium.text.crackLeafre}#k`, `#b{arkarium.text.crackSchism}#k` }
	)
	if choice == CRACK_LEAFRE_CHOICE then
		user:warp(LEAFRE_OF_PAST)
	elseif choice == CRACK_SCHISM_CHOICE then
		user:warp(DIMENSIONAL_SCHISM)
	end
end

function arkarium.walkToEntrance(user: User)
	if user.fieldId ~= TEMPLE_OF_TIME_2 then
		log(`{user.name} used a check_eNum portal in field {user.fieldId}, which is not the Distorted Temple of Time`)
		return
	end
	user:warp(ENTRANCE, ENTRANCE_PORTAL)
end

return arkarium
