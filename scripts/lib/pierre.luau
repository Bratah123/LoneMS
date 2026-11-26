--!strict
local boss = require("lib/boss")
local rootAbyss = require("lib/root_abyss")

local pierre = {}

local HUB = rootAbyss.HUB
local DOOR_NPC = 1064012
local LIVES = 5
local SHARED_INSTANCE = 0
local QUEST_STARTED = 1
local NORMAL_FIGHT_SECONDS = 15 * 60
local CHAOS_FIGHT_SECONDS = 20 * 60
local STORY_QUEST = 30010
local INVITATION_QUEST = 30016
local CLEAR_QUEST_KEY = "clear"
local CLEAR_QUEST_VALUE = "clear"
local MAPLE_REWARD_RECORD = 18280
local MAPLE_REWARD_VALUE = "1"
local RED_HAT_SKILL = 189
local BLUE_HAT_SKILL = 190

local NORMAL_GARDEN = 105200200
local NORMAL_TEA_ROOM = 105200210
local CHAOS_GARDEN = 105200600
local CHAOS_TEA_ROOM = 105200610

pierre.npc = {
	door = DOOR_NPC,
}

pierre.text = {
	menu = "#e<Root Abyss: West Garden>#n\r\nThe door to the garden guarded by Pierre, the western Seal Guardian.",
	notLeader = "Only a party leader can open the First Seal Door. If you are alone, form a party first.",
	leave = "Are you sure you want to leave the battlefield?",
}

local function confirmText(mode: boss.Mode): string
	local seconds: number = mode.fightSeconds or NORMAL_FIGHT_SECONDS
	local minutes = seconds // 60
	return `{pierre.text.menu}\r\n\r\nWill your party enter #b{mode.label}#k? Every member uses one #b#t{rootAbyss.KEY}##k on entering, and you will have {minutes} minutes.`
end

local function livesIn(teaRoom: number): boss.Lives
	return { count = LIVES, pool = "perMember", fields = { teaRoom }, display = "deathCountInfo", respawn = "room" }
end

local function makeMode(
	key: string,
	label: string,
	modeName: string,
	difficulty: number,
	garden: number,
	teaRoom: number,
	fightSeconds: number,
	mapleRewardKey: string,
	mapleRewardQuest: number,
	encounter: { [string]: number }
): boss.Mode
	encounter.garden = garden
	encounter.cave = teaRoom
	return {
		key = key,
		label = label,
		menuChoice = rootAbyss.keyMenuChoice(modeName),
		event = `pierre_{key}`,
		group = `pierre_{key}`,
		difficulty = difficulty,
		fields = { garden, teaRoom },
		garden = garden,
		cave = teaRoom,
		entrance = HUB,
		entranceNpc = DOOR_NPC,
		returnField = HUB,
		fightSeconds = fightSeconds,
		lives = livesIn(teaRoom),
		deathReturns = { [garden] = garden },
		mapleRewardKey = mapleRewardKey,
		mapleRewardQuest = mapleRewardQuest,
		encounter = encounter,
	}
end

pierre.mode = {
	normal = makeMode(
		"normal",
		"Pierre",
		"Normal Mode",
		1,
		NORMAL_GARDEN,
		NORMAL_TEA_ROOM,
		NORMAL_FIGHT_SECONDS,
		"P",
		26526,
		{
			white = 8900100,
			box = 1052006,
			hatSpacing = 250,
			hatTrapLevel = 4,
		}
	),
	chaos = makeMode(
		"chaos",
		"Chaos Pierre",
		"Chaos Mode",
		3,
		CHAOS_GARDEN,
		CHAOS_TEA_ROOM,
		CHAOS_FIGHT_SECONDS,
		"CP",
		26530,
		{
			white = 8900000,
			box = 1052007,
			hatSpacing = 200,
			hatTrapLevel = 3,
		}
	),
}

local modes: { boss.Mode } = { pierre.mode.normal, pierre.mode.chaos }
pierre.modes = modes

local function creditInvitation(_instance: Instance, user: User, mode: boss.Mode, fieldId: number)
	if not rootAbyss.isCave(mode, fieldId) or user:questState(INVITATION_QUEST) ~= QUEST_STARTED then
		return
	end
	local quest = user:quest(INVITATION_QUEST)
	if quest:getEx(CLEAR_QUEST_KEY) == CLEAR_QUEST_VALUE then
		return
	end
	quest:setEx(CLEAR_QUEST_KEY, CLEAR_QUEST_VALUE)
	log(`{user.name} entered the {mode.label} tea room {fieldId}, quest {INVITATION_QUEST} credited`)
end

local function creditClear(instance: Instance, mode: boss.Mode)
	local credited = instance:setQuestExFor(STORY_QUEST, CLEAR_QUEST_KEY, CLEAR_QUEST_VALUE)
	log(`{mode.label} run {instance.id} credited quest {STORY_QUEST} to {credited} members`)
	local rewardKey: string = mode.mapleRewardKey
	local rewardQuest: number = mode.mapleRewardQuest
	local rewarded = instance:setQuestExFor(MAPLE_REWARD_RECORD, rewardKey, MAPLE_REWARD_VALUE, rewardQuest)
	log(`{mode.label} run {instance.id} credited record {MAPLE_REWARD_RECORD} {rewardKey} for quest {rewardQuest} to {rewarded} members`)
end

pierre.boss = boss.define({
	group = "pierre",
	modes = modes,
	pickMode = "menu",
	menuOrder = { "normal", "chaos" },
	text = {
		menu = pierre.text.menu,
		notLeader = pierre.text.notLeader,
		confirm = confirmText,
		leave = pierre.text.leave,
	},
	exit = HUB,
	returnField = HUB,
	reqItem = "eachMember",
	fightSeconds = NORMAL_FIGHT_SECONDS,
	afterClear = "keepClock",
	showClock = true,
	startOn = "enter",
	clearDiseases = { RED_HAT_SKILL, BLUE_HAT_SKILL },
	encounter = {
		spawnX = 1000,
		entryItem = 5120098,
		entryLineMs = 1500,
		hatIntervalMinMs = 9500,
		hatIntervalMaxMs = 15000,
		hatDamagePercent = 0,
		hatTrapPercent = 100,
	},
	onEnter = creditInvitation,
	onClear = creditClear,
})

local function modeByTeaRoom(fieldId: number): boss.Mode?
	for _, mode in modes do
		if rootAbyss.isCave(mode, fieldId) then
			return mode
		end
	end
	return nil
end

local function inTeaRoomRun(user: User): boolean
	return modeByTeaRoom(user.fieldId) ~= nil and user.instanceId ~= SHARED_INSTANCE
end

function pierre.talkDoor(npc: Npc, user: User)
	if user.fieldId ~= HUB then
		log(`{user.name} talked to the First Seal Door outside Colossal Root, in field {user.fieldId}`)
		return
	end
	pierre.boss:acceptParty(npc, user)
end

function pierre.openDoor(user: User)
	if user.fieldId ~= HUB then
		log(`{user.name} used a rootafirstDoor portal in field {user.fieldId}, which is not Colossal Root`)
		return
	end
	pierre.boss:openDoor(user)
end

function pierre.openBox(user: User)
	if not inTeaRoomRun(user) then
		log(`{user.name} opened a Pierre box outside a Pierre run, in field {user.fieldId}`)
		return
	end
	pierre.boss:signal(user, "openBox")
end

function pierre.enterTeaRoom(field: Field)
	if modeByTeaRoom(field.id) == nil then
		log(`a Pierre summon script ran in field {field.id}, which is no Pierre tea room`)
	end
end

return pierre
