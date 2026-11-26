--!strict
local boss = require("lib/boss")
local rootAbyss = require("lib/root_abyss")

local vonBon = {}

local HUB = rootAbyss.HUB
local DOOR_NPC = 1064013
local WEATHER_ITEM = 5120025
local WEATHER_MS = 10000
local LIVES = 5
local SHARED_INSTANCE = 0
local NORMAL_CLOCK_SECONDS = 8 * 60
local CHAOS_CLOCK_SECONDS = 10 * 60
local FAIL_SHOW_SECONDS = 5
local COLLAPSE_LEVEL = 1
local COLLAPSE_MS = 0
local FAIL_STUN_MS = 0
local COLLAPSE_FIRST_DELAY_MS = 0
local CRACK_COUNT = 9
local ZONE_MIN_DISTANCE = 0
local ZONE_STEP_SECONDS = 7
local ZONE_STEP_MS = 1000
local NO_SCRIPTED_TELEPORT = 0
local CHAOS_SCRIPTED_TELEPORT_LEVEL = 14
local TORNADO_TELEPORT_MAX_HP = 10
local RETURN_TELEPORT_MIN_HP = 10
local RETURN_TELEPORT_MAX_HP = 70
local NORMAL_ZONE_MIN_HP = 10
local CHAOS_ZONE_MIN_HP = 40
local COLLAPSE_MIN_HP = 10
local CHAOS_COLLAPSE_MAX_HP = 40
local NORMAL_NEVER_COLLAPSES = 0
local SCRIPTED_TELEPORT_MIN_HP = 10
local TICK_MS = 500
local CRACK_PORTAL_PATTERN = "^Pt0*(%d+)$"
local CLEAR_QUESTS = { 30009, 30014 }
local GARDEN_QUEST = 30015
local QUEST_KEY = "clear"
local QUEST_VALUE = "clear"
local GARDEN_CREDITED_STATE = "vonBonGardenCredited"
local FAILING_STATE = "vonBonFailing"

local NORMAL_GARDEN = 105200100
local NORMAL_CREVASSE = 105200110
local NORMAL_REALM = 105200120
local CHAOS_GARDEN = 105200500
local CHAOS_CREVASSE = 105200510
local CHAOS_REALM = 105200520

vonBon.npc = {
	door = DOOR_NPC,
}

vonBon.text = {
	menu = "#e<Root Abyss: East Garden>#n\r\nThe door to the garden guarded by Von Bon, the eastern Seal Guardian.",
	notLeader = "Only the party leader can apply to enter.",
	leave = "Are you sure you want to leave the battlefield?",
	gardenLocked = "Please get rid of the imps in the garden first.",
	gardenNext = "Shall we move on?",
	gardenStay = "Let's get a little more ready before moving.",
	crackClosed = "The crack is closed.",
}

local function noReqItemMember(name: string, itemId: number): string
	return `#b{name}#k does not have a #t{itemId}#.`
end

local function confirmText(mode: boss.Mode): string
	local seconds: number = mode.fightSeconds or NORMAL_CLOCK_SECONDS
	local minutes = seconds // 60
	return `{vonBon.text.menu}\r\n\r\nWill your party enter #b{mode.label}#k? Every member uses one #b#t{rootAbyss.KEY}##k on entering, and you will have {minutes} minutes.`
end

local function livesIn(crevasse: number, realm: number): boss.Lives
	return {
		count = LIVES,
		pool = "perMember",
		fields = { crevasse, realm },
		display = "deathCountInfo",
		respawn = "room",
	}
end

local function encounterOf(
	garden: number,
	crevasse: number,
	realm: number,
	bossId: number,
	spirit: number,
	reactor: number,
	clockSeconds: number,
	scriptedTeleportLevel: number,
	zoneMinHp: number,
	collapseMaxHp: number
): { [string]: number }
	return {
		garden = garden,
		crevasse = crevasse,
		realm = realm,
		boss = bossId,
		spirit = spirit,
		reactor = reactor,
		clockSeconds = clockSeconds,
		collapseLevel = COLLAPSE_LEVEL,
		collapseMs = COLLAPSE_MS,
		failStunMs = FAIL_STUN_MS,
		collapseFirstDelayMs = COLLAPSE_FIRST_DELAY_MS,
		crackCount = CRACK_COUNT,
		zoneMinDistance = ZONE_MIN_DISTANCE,
		zoneStepSeconds = ZONE_STEP_SECONDS,
		zoneStepMs = ZONE_STEP_MS,
		scriptedTeleportLevel = scriptedTeleportLevel,
		tornadoTeleportMaxHp = TORNADO_TELEPORT_MAX_HP,
		returnTeleportMinHp = RETURN_TELEPORT_MIN_HP,
		returnTeleportMaxHp = RETURN_TELEPORT_MAX_HP,
		zoneMinHp = zoneMinHp,
		collapseMinHp = COLLAPSE_MIN_HP,
		collapseMaxHp = collapseMaxHp,
		scriptedTeleportMinHp = SCRIPTED_TELEPORT_MIN_HP,
		tickMs = TICK_MS,
	}
end

local function makeMode(
	key: string,
	label: string,
	modeName: string,
	difficulty: number,
	garden: number,
	crevasse: number,
	realm: number,
	clockSeconds: number,
	encounter: { [string]: number }
): boss.Mode
	return {
		key = key,
		label = label,
		menuChoice = rootAbyss.keyMenuChoice(modeName),
		event = `von_bon_{key}`,
		group = `von_bon_{key}`,
		difficulty = difficulty,
		fields = { garden, crevasse, realm },
		garden = garden,
		crevasse = crevasse,
		cave = crevasse,
		realm = realm,
		entrance = HUB,
		entranceNpc = DOOR_NPC,
		returnField = HUB,
		fightSeconds = clockSeconds,
		lives = livesIn(crevasse, realm),
		deathReturns = { [garden] = garden, [realm] = crevasse },
		encounter = encounter,
	}
end

vonBon.mode = {
	normal = makeMode(
		"normal",
		"Von Bon",
		"Normal Mode",
		1,
		NORMAL_GARDEN,
		NORMAL_CREVASSE,
		NORMAL_REALM,
		NORMAL_CLOCK_SECONDS,
		encounterOf(
			NORMAL_GARDEN,
			NORMAL_CREVASSE,
			NORMAL_REALM,
			8910100,
			8910101,
			1058016,
			NORMAL_CLOCK_SECONDS,
			NO_SCRIPTED_TELEPORT,
			NORMAL_ZONE_MIN_HP,
			NORMAL_NEVER_COLLAPSES
		)
	),
	chaos = makeMode(
		"chaos",
		"Chaos Von Bon",
		"Chaos Mode",
		3,
		CHAOS_GARDEN,
		CHAOS_CREVASSE,
		CHAOS_REALM,
		CHAOS_CLOCK_SECONDS,
		encounterOf(
			CHAOS_GARDEN,
			CHAOS_CREVASSE,
			CHAOS_REALM,
			8910000,
			8910001,
			1058017,
			CHAOS_CLOCK_SECONDS,
			CHAOS_SCRIPTED_TELEPORT_LEVEL,
			CHAOS_ZONE_MIN_HP,
			CHAOS_COLLAPSE_MAX_HP
		)
	),
}

local modes: { boss.Mode } = { vonBon.mode.normal, vonBon.mode.chaos }
vonBon.modes = modes

local function creditClear(instance: Instance)
	for _, quest in CLEAR_QUESTS do
		local credited = instance:setQuestExFor(quest, QUEST_KEY, QUEST_VALUE)
		log(`Von Bon run {instance.id} credited quest {quest} to {credited} members`)
	end
end

local function creditGarden(instance: Instance, mode: boss.Mode, fieldId: number)
	if fieldId ~= mode.garden or instance.state[GARDEN_CREDITED_STATE] == true then
		return
	end
	if instance:mobCount(mode.garden) > 0 then
		return
	end
	instance.state[GARDEN_CREDITED_STATE] = true
	local credited = instance:setQuestExFor(GARDEN_QUEST, QUEST_KEY, QUEST_VALUE)
	log(`Von Bon run {instance.id} cleared garden {fieldId} and credited quest {GARDEN_QUEST} to {credited} members`)
end

local function failRun(instance: Instance, mode: boss.Mode)
	if instance.state[FAILING_STATE] == true then
		return
	end
	instance.state[FAILING_STATE] = true
	log(`{mode.label} run {instance.id} ran out of lives and ends in {FAIL_SHOW_SECONDS} seconds`)
	instance:setTimeLimit(FAIL_SHOW_SECONDS)
end

vonBon.boss = boss.define({
	group = "von_bon",
	modes = modes,
	pickMode = "menu",
	menuOrder = { "normal", "chaos" },
	text = {
		menu = vonBon.text.menu,
		notLeader = vonBon.text.notLeader,
		noReqItemMember = noReqItemMember,
		confirm = confirmText,
		leave = vonBon.text.leave,
	},
	exit = HUB,
	returnField = HUB,
	reqItem = "eachMember",
	fightSeconds = CHAOS_CLOCK_SECONDS,
	afterClear = "keepClock",
	strictPortals = true,
	drainFields = { NORMAL_REALM, CHAOS_REALM },
	showClock = true,
	startOn = "enter",
	encounter = {
		weatherItem = WEATHER_ITEM,
		weatherMs = WEATHER_MS,
	},
	onClear = function(instance: Instance, _: boss.Mode)
		creditClear(instance)
	end,
	onMobDie = function(instance: Instance, mode: boss.Mode, fieldId: number, _: number)
		creditGarden(instance, mode, fieldId)
	end,
	onLivesGone = failRun,
})

local function modeByCrevasse(fieldId: number): boss.Mode?
	for _, mode in modes do
		if rootAbyss.isCave(mode, fieldId) then
			return mode
		end
	end
	return nil
end

local function inCrevasseRun(user: User): boolean
	return modeByCrevasse(user.fieldId) ~= nil and user.instanceId ~= SHARED_INSTANCE
end

function vonBon.talkDoor(npc: Npc, user: User)
	if user.fieldId ~= HUB then
		log(`{user.name} talked to the East Garden door outside Colossal Root, in field {user.fieldId}`)
		return
	end
	vonBon.boss:acceptParty(npc, user)
end

function vonBon.openDoor(user: User)
	if user.fieldId ~= HUB then
		log(`{user.name} used a rootasecondDoor portal in field {user.fieldId}, which is not Colossal Root`)
		return
	end
	vonBon.boss:openDoor(user)
end

function vonBon.touchStatue(user: User)
	if not inCrevasseRun(user) then
		log(`{user.name} touched a Von Bon statue outside a Von Bon run, in field {user.fieldId}`)
		return
	end
	vonBon.boss:signal(user, "summon")
end

local function crackNumber(portal: Portal?): number?
	if portal == nil then
		return nil
	end
	local digits = string.match(portal.name, CRACK_PORTAL_PATTERN)
	if digits == nil then
		return nil
	end
	return tonumber(digits)
end

function vonBon.enterRealm(user: User, portal: Portal?)
	if not inCrevasseRun(user) then
		log(`{user.name} used a Von Bon crack outside a Von Bon run, in field {user.fieldId}`)
		if portal ~= nil then
			portal:refuse()
		end
		return
	end
	local crack = crackNumber(portal)
	if crack == nil then
		log(`{user.name} used a Von Bon crack with no crack portal name in field {user.fieldId}`)
		return
	end
	if vonBon.boss:signal(user, "enterRealm", crack) then
		return
	end
	user:progressMessage(vonBon.text.crackClosed)
end

return vonBon
