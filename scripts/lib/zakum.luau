--!strict
local boss = require("lib/boss")

local zakum = {}

zakum.npc = {
	adobis = 2030008,
	entranceAdobis = 2030013,
	amon = 2030010,
}

local BOSS_GROUP = "zakum"
local ENTRANCE_SPAWN_PORTAL = "sp"
local ARM_COUNT = 8

zakum.mode = {
	easy = {
		key = "easy",
		label = "Easy Zakum",
		event = "zakum_easy",
		difficulty = 0,
		fields = { 280030200 },
		entrance = 211042402,
		encounter = {
			firstBody = 8800020,
			secondBody = 8800021,
			lastBody = 8800022,
			firstArm = 8800023,
			armCount = ARM_COUNT,
		},
	} :: boss.Mode,
	normal = {
		key = "normal",
		label = "Normal Zakum",
		event = "zakum",
		difficulty = 1,
		fields = { 280030100 },
		entrance = 211042400,
		encounter = {
			firstBody = 8800000,
			secondBody = 8800001,
			lastBody = 8800002,
			firstArm = 8800003,
			armCount = ARM_COUNT,
		},
	} :: boss.Mode,
	chaos = {
		key = "chaos",
		label = "Chaos Zakum",
		event = "zakum_chaos",
		difficulty = 3,
		fields = { 280030000 },
		entrance = 211042401,
		encounter = {
			firstBody = 8800100,
			secondBody = 8800101,
			lastBody = 8800102,
			firstArm = 8800103,
			armCount = ARM_COUNT,
		},
	} :: boss.Mode,
}

local modes: { boss.Mode } = { zakum.mode.easy, zakum.mode.normal, zakum.mode.chaos }
zakum.modes = modes

local function offeringOf(mode: boss.Mode): number
	return bossGradeReqItem(BOSS_GROUP, mode.difficulty :: number)
end

local function minLevelOf(mode: boss.Mode): number
	return bossGradeMinLevel(BOSS_GROUP, mode.difficulty :: number)
end

zakum.boss = boss.define({
	group = BOSS_GROUP,
	modes = modes,
	pickMode = "entrance",
	text = {
		notLeader = "You must form a party to challenge Zakum. Only the party leader may lead it into the altar.",
		noMode = "Talk to me if you wish to challenge Zakum.",
		confirm = function(mode: boss.Mode): string
			return `Will your party enter the altar of #b{mode.label}#k? Your whole party will come along.\r\nSomeone must offer #b#t{offeringOf(mode)}##k on the altar to summon it.`
		end,
		leave = "Do you want to leave the altar? You will have to start over to come back.",
		stay = "It won't get any easier up ahead...",
	},
	exit = "forcedReturn",
	exitPortal = ENTRANCE_SPAWN_PORTAL,
	fightSeconds = 60 * 60,
	afterClear = "keepClock",
	startOn = "enter",
})

function zakum.offeringLevel(itemId: number): number
	local level = math.huge
	for _, mode in zakum.modes do
		if offeringOf(mode) == itemId then
			level = math.min(level, minLevelOf(mode))
		end
	end
	return level
end

local function modeChoices(): { string }
	local choices = {}
	for _, mode in zakum.modes do
		table.insert(choices, `#b{mode.label}#k (Lv. {minLevelOf(mode)}+)`)
	end
	return choices
end

function zakum.enterGate(user: User)
	local adobis = user:speaker(zakum.npc.adobis)
	local choice = adobis:askMenu("Beyond this door lies the altar of Zakum. Which altar will you head for?", modeChoices())
	local mode = zakum.modes[choice + 1]
	if mode == nil then
		return
	end
	local entrance = mode.entrance
	if entrance == nil then
		return
	end
	local minLevel = minLevelOf(mode)
	if user.level < minLevel then
		adobis:sayOk(`You must be at least level {minLevel} to face {mode.label}.`)
		return
	end
	user:warp(entrance, ENTRANCE_SPAWN_PORTAL)
end

function zakum.giveOffering(npc: Npc, user: User, itemId: number)
	if user:hasItem(itemId) then
		npc:sayOk(`You already carry #b#t{itemId}##k. Offer it at the altar to summon Zakum.`)
		return
	end
	local level = zakum.offeringLevel(itemId)
	if user.level < level then
		npc:sayOk(`#b#t{itemId}##k is too dangerous in your hands. Come back at level {level}.`)
		return
	end
	if not user:canHold(itemId) then
		npc:sayOk("Make some room in your Etc inventory first.")
		return
	end
	user:gainItem(itemId)
	npc:sayOk(`Here is #b#t{itemId}##k. Drop it on the altar inside, and Zakum will rise.`)
end

function zakum.talkAtDoor(npc: Npc, user: User)
	local eyeOfFire = offeringOf(zakum.mode.normal)
	local eyeOfFireChunk = offeringOf(zakum.mode.easy)
	local choice = npc:askMenu("In the deepest part of Zakum Dungeon rests the strongest of foes. Is there anyone who dares challenge Zakum?", {
		`I need #b#t{eyeOfFire}##k for Normal or Chaos Zakum.`,
		`I need #b#t{eyeOfFireChunk}##k for Easy Zakum.`,
		"How do I challenge Zakum?",
	})
	if choice == 0 then
		zakum.giveOffering(npc, user, eyeOfFire)
	elseif choice == 1 then
		zakum.giveOffering(npc, user, eyeOfFireChunk)
	else
		npc:sayNext("Pass through the door beside me and pick the altar you are ready for. Inside, gather your party and have the party leader talk to me.")
		npc:sayOk(`Once you stand on the altar, drop #b#t{eyeOfFire}##k on it, or #b#t{eyeOfFireChunk}##k for Easy Zakum, and Zakum will rise. Its body cannot be hurt while any of its arms remain.`)
	end
end

return zakum
