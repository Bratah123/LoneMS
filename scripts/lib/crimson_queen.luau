--!strict
local boss = require("lib/boss")
local rootAbyss = require("lib/root_abyss")

local crimsonQueen = {}

local HUB = rootAbyss.HUB
local DOOR_NPC = 1064014
local LIVES = 5
local SHARED_INSTANCE = 0
local QUEST_STARTED = 1
local NORMAL_FIGHT_SECONDS = 15 * 60
local CHAOS_FIGHT_SECONDS = 20 * 60
local CLEAR_QUESTS = { 30011, 30019 }
local CLEAR_QUEST_KEY = "clear"
local CLEAR_QUEST_VALUE = "clear"
local MAPLE_REWARD_RECORD = 18280
local MAPLE_REWARD_VALUE = "1"
local ROSE_QUEST = 30018
local ROSE_KEY = "rose"
local ROSES_NEEDED = 5
local FIRE_BOMB_SKILL = 183
local ATTRACT_SKILL = 188

local NORMAL_GARDEN = 105200300
local NORMAL_CASTLE = 105200310
local CHAOS_GARDEN = 105200700
local CHAOS_CASTLE = 105200710

crimsonQueen.npc = {
	door = DOOR_NPC,
}

crimsonQueen.text = {
	menu = "#e<Root Abyss: South Garden>#n\r\nThe door to the garden guarded by the Crimson Queen, the southern Seal Guardian.",
	notLeader = "Only a party leader can open the Third Seal Door. If you are alone, form a party first.",
	leave = "Are you sure you want to leave the battlefield?",
}

local function confirmText(mode: boss.Mode): string
	local seconds: number = mode.fightSeconds or NORMAL_FIGHT_SECONDS
	local minutes = seconds // 60
	return `{crimsonQueen.text.menu}\r\n\r\nWill your party enter #b{mode.label}#k? Every member uses one #b#t{rootAbyss.KEY}##k on entering, and you will have {minutes} minutes.`
end

local function livesIn(castle: number): boss.Lives
	return { count = LIVES, pool = "perMember", fields = { castle }, display = "deathCountInfo", respawn = "room" }
end

local function makeMode(
	key: string,
	label: string,
	modeName: string,
	difficulty: number,
	garden: number,
	castle: number,
	fightSeconds: number,
	mapleRewardKey: string,
	mapleRewardQuest: number,
	encounter: { [string]: number }
): boss.Mode
	encounter.garden = garden
	encounter.cave = castle
	return {
		key = key,
		label = label,
		menuChoice = rootAbyss.keyMenuChoice(modeName),
		event = `crimson_queen_{key}`,
		group = `crimson_queen_{key}`,
		difficulty = difficulty,
		fields = { garden, castle },
		garden = garden,
		cave = castle,
		entrance = HUB,
		entranceNpc = DOOR_NPC,
		returnField = HUB,
		fightSeconds = fightSeconds,
		lives = livesIn(castle),
		deathReturns = { [garden] = garden },
		mapleRewardKey = mapleRewardKey,
		mapleRewardQuest = mapleRewardQuest,
		encounter = encounter,
	}
end

crimsonQueen.mode = {
	normal = makeMode(
		"normal",
		"Crimson Queen",
		"Normal Mode",
		1,
		NORMAL_GARDEN,
		NORMAL_CASTLE,
		NORMAL_FIGHT_SECONDS,
		"Q",
		26527,
		{
			simmering = 8920100,
			joyous = 8920101,
			wrathful = 8920102,
			sorrowful = 8920103,
			firstFace = 8920102,
			figure = 1058018,
			box = 1052008,
			mirror = 8920105,
			bomb = 8920104,
		}
	),
	chaos = makeMode(
		"chaos",
		"Chaos Crimson Queen",
		"Chaos Mode",
		3,
		CHAOS_GARDEN,
		CHAOS_CASTLE,
		CHAOS_FIGHT_SECONDS,
		"CQ",
		26531,
		{
			simmering = 8920000,
			joyous = 8920001,
			wrathful = 8920002,
			sorrowful = 8920003,
			firstFace = 8920002,
			figure = 1058019,
			box = 1052009,
			mirror = 8920005,
			bomb = 8920004,
		}
	),
}

local modes: { boss.Mode } = { crimsonQueen.mode.normal, crimsonQueen.mode.chaos }
crimsonQueen.modes = modes

local function creditClear(instance: Instance, mode: boss.Mode)
	for _, quest in CLEAR_QUESTS do
		local credited = instance:setQuestExFor(quest, CLEAR_QUEST_KEY, CLEAR_QUEST_VALUE)
		log(`{mode.label} run {instance.id} credited quest {quest} to {credited} members`)
	end
	local rewardKey: string = mode.mapleRewardKey
	local rewardQuest: number = mode.mapleRewardQuest
	local credited = instance:setQuestExFor(MAPLE_REWARD_RECORD, rewardKey, MAPLE_REWARD_VALUE, rewardQuest)
	log(`{mode.label} run {instance.id} credited record {MAPLE_REWARD_RECORD} {rewardKey} for quest {rewardQuest} to {credited} members`)
end

crimsonQueen.boss = boss.define({
	group = "crimson_queen",
	modes = modes,
	pickMode = "menu",
	menuOrder = { "normal", "chaos" },
	text = {
		menu = crimsonQueen.text.menu,
		notLeader = crimsonQueen.text.notLeader,
		confirm = confirmText,
		leave = crimsonQueen.text.leave,
	},
	exit = HUB,
	returnField = HUB,
	reqItem = "eachMember",
	fightSeconds = NORMAL_FIGHT_SECONDS,
	afterClear = "keepClock",
	showClock = true,
	startOn = "enter",
	clearDiseases = { FIRE_BOMB_SKILL, ATTRACT_SKILL },
	encounter = {
		pig = 1064009,
		entryItem = 5120107,
		entryLineMs = 10000,
		wakeLineMs = 3000,
		lastWakeLineMs = 5000,
		faceLineMs = 3000,
	},
	onClear = creditClear,
})

local function modeByCastle(fieldId: number): boss.Mode?
	for _, mode in modes do
		if rootAbyss.isCave(mode, fieldId) then
			return mode
		end
	end
	return nil
end

local function modeByGarden(fieldId: number): boss.Mode?
	for _, mode in modes do
		if rootAbyss.isGarden(mode, fieldId) then
			return mode
		end
	end
	return nil
end

local function inCastleRun(user: User): boolean
	return modeByCastle(user.fieldId) ~= nil and user.instanceId ~= SHARED_INSTANCE
end

local function inGardenRun(user: User): boolean
	return modeByGarden(user.fieldId) ~= nil and user.instanceId ~= SHARED_INSTANCE
end

function crimsonQueen.talkDoor(npc: Npc, user: User)
	if user.fieldId ~= HUB then
		log(`{user.name} talked to the Third Seal Door outside Colossal Root, in field {user.fieldId}`)
		return
	end
	crimsonQueen.boss:acceptParty(npc, user)
end

function crimsonQueen.openDoor(user: User)
	if user.fieldId ~= HUB then
		log(`{user.name} used a rootathirdDoor portal in field {user.fieldId}, which is not Colossal Root`)
		return
	end
	crimsonQueen.boss:openDoor(user)
end

function crimsonQueen.wake(user: User)
	if not inCastleRun(user) then
		log(`{user.name} woke a Crimson Queen figure outside a Crimson Queen run, in field {user.fieldId}`)
		return
	end
	crimsonQueen.boss:signal(user, "wake")
end

function crimsonQueen.openBox(user: User)
	if not inCastleRun(user) then
		log(`{user.name} opened a Crimson Queen box outside a Crimson Queen run, in field {user.fieldId}`)
		return
	end
	crimsonQueen.boss:signal(user, "openBox")
end

function crimsonQueen.paintRose(user: User)
	if not inGardenRun(user) then
		log(`{user.name} touched a Root Abyss rose outside a Crimson Queen garden run, in field {user.fieldId}`)
		return
	end
	if user:questState(ROSE_QUEST) ~= QUEST_STARTED then
		return
	end
	local quest = user:quest(ROSE_QUEST)
	local painted = math.floor(tonumber(quest:getEx(ROSE_KEY)) or 0)
	if painted >= ROSES_NEEDED then
		return
	end
	quest:setEx(ROSE_KEY, tostring(painted + 1))
end

function crimsonQueen.enterCastle(field: Field)
	if modeByCastle(field.id) == nil then
		log(`queen_summon0 ran in field {field.id}, which is no Crimson Queen castle`)
	end
end

return crimsonQueen
