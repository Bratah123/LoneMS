--!strict
local boss = require("lib/boss")
local rootAbyss = require("lib/root_abyss")

local vellum = {}

local HUB = rootAbyss.HUB
local DOOR_NPC = 1064015
local WEATHER_ITEM = 5120107
local WEATHER_MS = 10000
local LIVES = 5
local SHARED_INSTANCE = 0
local NO_TAIL = 0
local NO_GATE = -1
local NO_DEEP_BREATH = 0
local RANDOM_LAYOUT = 0
local ROW_LAYOUT = 1
local STONE_STUN_SKILL = 123
local NORMAL_FIGHT_SECONDS = 15 * 60
local CHAOS_FIGHT_SECONDS = 20 * 60
local KILL_QUESTS = { 30012, 30021 }
local KILL_QUEST_KEY = "clear"
local KILL_QUEST_VALUE = "clear"

local NORMAL_GARDEN = 105200400
local NORMAL_CAVE = 105200410
local CHAOS_GARDEN = 105200800
local CHAOS_CAVE = 105200810

vellum.npc = {
	door = DOOR_NPC,
}

vellum.text = {
	menu = "#e<Root Abyss: North Garden>#n\r\nThe door to the garden guarded by Vellum, the northern Seal Guardian.",
	notLeader = "Only a party leader can open the Fourth Seal Door. If you are alone, form a party first.",
	leave = "Are you sure you want to leave the battlefield?",
	caveEntry = "Vellum is nowhere to be seen. Take a look around the altar.",
}

local function confirmText(mode: boss.Mode): string
	local seconds: number = mode.fightSeconds or NORMAL_FIGHT_SECONDS
	local minutes = seconds // 60
	return `{vellum.text.menu}\r\n\r\nWill your party enter #b{mode.label}#k? Every member uses one #b#t{rootAbyss.KEY}##k on entering, and you will have {minutes} minutes.`
end

local function livesIn(cave: number): boss.Lives
	return { count = LIVES, pool = "perMember", fields = { cave }, display = "deathCountInfo", respawn = "room" }
end

local function makeMode(
	key: string,
	label: string,
	menuChoice: string,
	difficulty: number,
	garden: number,
	cave: number,
	fightSeconds: number,
	encounter: { [string]: number }
): boss.Mode
	encounter.garden = garden
	encounter.cave = cave
	return {
		key = key,
		label = label,
		menuChoice = menuChoice,
		event = `vellum_{key}`,
		group = `vellum_{key}`,
		difficulty = difficulty,
		fields = { garden, cave },
		garden = garden,
		cave = cave,
		entrance = HUB,
		entranceNpc = DOOR_NPC,
		returnField = HUB,
		fightSeconds = fightSeconds,
		lives = livesIn(cave),
		deathReturns = { [garden] = garden },
		encounter = encounter,
	}
end

vellum.mode = {
	normal = makeMode("normal", "Normal Vellum", rootAbyss.keyMenuChoice("Normal Mode"), 1, NORMAL_GARDEN, NORMAL_CAVE, NORMAL_FIGHT_SECONDS, {
		boss = 8930100,
		tail = NO_TAIL,
		tailCap = 0,
		altar = 1058020,
		stoneIntervalMs = 20000,
		stoneCountMin = 8,
		stoneCountMax = 10,
		stoneLayout = RANDOM_LAYOUT,
		stoneSlots = 0,
		stoneSpacing = 0,
		stoneStunLevel = 44,
		gate1Attack = 1,
		gate1Hp = 81,
		gate2Attack = 7,
		gate2Hp = 61,
		gate3Attack = 8,
		gate3Hp = 41,
		deepBreathLevel = NO_DEEP_BREATH,
		deepBreathHp = 0,
	}),
	chaos = makeMode("chaos", "Chaos Vellum", rootAbyss.keyMenuChoice("Chaos Mode"), 3, CHAOS_GARDEN, CHAOS_CAVE, CHAOS_FIGHT_SECONDS, {
		boss = 8930000,
		tail = 8930001,
		tailCap = 6,
		altar = 1058021,
		stoneIntervalMs = 5000,
		stoneCountMin = 10,
		stoneCountMax = 14,
		stoneLayout = ROW_LAYOUT,
		stoneSlots = 16,
		stoneSpacing = 250,
		stoneStunLevel = 43,
		gate1Attack = 7,
		gate1Hp = 81,
		gate2Attack = 12,
		gate2Hp = 61,
		gate3Attack = NO_GATE,
		gate3Hp = 0,
		deepBreathLevel = 13,
		deepBreathHp = 41,
	}),
}

local modes: { boss.Mode } = { vellum.mode.normal, vellum.mode.chaos }
vellum.modes = modes

local function creditKill(instance: Instance)
	for _, quest in KILL_QUESTS do
		local credited = instance:setQuestExFor(quest, KILL_QUEST_KEY, KILL_QUEST_VALUE)
		log(`Vellum run {instance.id} credited quest {quest} to {credited} members`)
	end
end

vellum.boss = boss.define({
	group = "vellum",
	modes = modes,
	pickMode = "menu",
	menuOrder = { "normal", "chaos" },
	text = {
		menu = vellum.text.menu,
		notLeader = vellum.text.notLeader,
		confirm = confirmText,
		leave = vellum.text.leave,
	},
	exit = HUB,
	returnField = HUB,
	reqItem = "eachMember",
	fightSeconds = NORMAL_FIGHT_SECONDS,
	afterClear = "keepClock",
	showClock = true,
	startOn = "enter",
	encounter = {
		weatherItem = WEATHER_ITEM,
		weatherMs = WEATHER_MS,
		stoneStunSkill = STONE_STUN_SKILL,
	},
	onClear = function(instance: Instance, _: boss.Mode)
		creditKill(instance)
	end,
})

local function modeByCave(fieldId: number): boss.Mode?
	for _, mode in modes do
		if rootAbyss.isCave(mode, fieldId) then
			return mode
		end
	end
	return nil
end

function vellum.talkDoor(npc: Npc, user: User)
	if user.fieldId ~= HUB then
		log(`{user.name} talked to the Fourth Seal Door outside Colossal Root, in field {user.fieldId}`)
		return
	end
	vellum.boss:acceptParty(npc, user)
end

function vellum.openDoor(user: User)
	if user.fieldId ~= HUB then
		log(`{user.name} used a rootaforthDoor portal in field {user.fieldId}, which is not Colossal Root`)
		return
	end
	vellum.boss:openDoor(user)
end

function vellum.touchAltar(user: User)
	if modeByCave(user.fieldId) == nil or user.instanceId == SHARED_INSTANCE then
		log(`{user.name} touched a Vellum altar outside a Vellum run, in field {user.fieldId}`)
		return
	end
	vellum.boss:signal(user, "summon")
end

function vellum.enterCave(field: Field)
	local mode = modeByCave(field.id)
	if mode == nil then
		log(`abysscave_ent ran in field {field.id}, which is no Vellum cave`)
		return
	end
	local encounter = mode.encounter
	if field.encounterCleared or (encounter ~= nil and field:mobCount(encounter.boss) > 0) then
		return
	end
	field:blowWeather(WEATHER_ITEM, vellum.text.caveEntry)
end

return vellum
