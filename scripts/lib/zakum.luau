--!strict
local boss = require("lib/boss")

local zakum = {}

zakum.npc = {
	adobis = 2030008,
	entranceAdobis = 2030013,
	amon = 2030010,
}

zakum.item = {
	eyeOfFire = 4001017,
	eyeOfFireChunk = 4001796,
}

export type Mode = {
	name: string,
	event: string,
	entrance: number,
	altar: number,
	minLevel: number,
	offering: number,
}

zakum.mode = {
	easy = {
		name = "Easy",
		event = "zakum_easy",
		entrance = 211042402,
		altar = 280030200,
		minLevel = 50,
		offering = zakum.item.eyeOfFireChunk,
	} :: Mode,
	normal = {
		name = "Normal",
		event = "zakum",
		entrance = 211042400,
		altar = 280030100,
		minLevel = 90,
		offering = zakum.item.eyeOfFire,
	} :: Mode,
	chaos = {
		name = "Chaos",
		event = "zakum_chaos",
		entrance = 211042401,
		altar = 280030000,
		minLevel = 90,
		offering = zakum.item.eyeOfFire,
	} :: Mode,
}

local modes: { Mode } = { zakum.mode.easy, zakum.mode.normal, zakum.mode.chaos }
zakum.modes = modes

local ENTRANCE_SPAWN_PORTAL = "sp"
local FIGHT_SECONDS = 60 * 60
local LOOT_SECONDS = 2 * 60
-- kZakumSummonSignal in game/constants/boss_constants.h
local SUMMON_SIGNAL = 1

function zakum.modeByEntrance(fieldId: number): Mode?
	for _, mode in zakum.modes do
		if mode.entrance == fieldId then
			return mode
		end
	end
	return nil
end

function zakum.offeringLevel(itemId: number): number
	local level = math.huge
	for _, mode in zakum.modes do
		if mode.offering == itemId then
			level = math.min(level, mode.minLevel)
		end
	end
	return level
end

local function modeChoices(): { string }
	local choices = {}
	for _, mode in zakum.modes do
		table.insert(choices, `#b{mode.name} Zakum#k (Lv. {mode.minLevel}+)`)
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
	if user.level < mode.minLevel then
		adobis:sayOk(`You must be at least level {mode.minLevel} to face {mode.name} Zakum.`)
		return
	end
	user:warp(mode.entrance, ENTRANCE_SPAWN_PORTAL)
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
	local choice = npc:askMenu("In the deepest part of Zakum Dungeon rests the strongest of foes. Is there anyone who dares challenge Zakum?", {
		`I need #b#t{zakum.item.eyeOfFire}##k for Normal or Chaos Zakum.`,
		`I need #b#t{zakum.item.eyeOfFireChunk}##k for Easy Zakum.`,
		"How do I challenge Zakum?",
	})
	if choice == 0 then
		zakum.giveOffering(npc, user, zakum.item.eyeOfFire)
	elseif choice == 1 then
		zakum.giveOffering(npc, user, zakum.item.eyeOfFireChunk)
	else
		npc:sayNext("Pass through the door beside me and pick the altar you are ready for. Inside, gather your party and have the party leader talk to me.")
		npc:sayOk(`Once you stand on the altar, drop #b#t{zakum.item.eyeOfFire}##k on it, or #b#t{zakum.item.eyeOfFireChunk}##k for Easy Zakum, and Zakum will rise. Its body cannot be hurt while any of its arms remain.`)
	end
end

function zakum.acceptParty(npc: Npc, user: User)
	local mode = zakum.modeByEntrance(user.fieldId)
	if mode == nil then
		npc:sayOk("Talk to me if you wish to challenge Zakum.")
		return
	end
	if not user.partyLeader then
		npc:sayOk("You must form a party to challenge Zakum. Only the party leader may lead it into the altar.")
		return
	end
	if not boss.checkEntry(npc, user, "zakum") then
		return
	end
	if not npc:askYesNo(`Will your party enter the altar of #b{mode.name} Zakum#k? Your whole party will come along.\r\nSomeone must offer #b#t{mode.offering}##k on the altar to summon it.`) then
		npc:sayOk("Come back when your party is ready.")
		return
	end
	user:createInstance(mode.event, nil, true)
end

function zakum.leaveAltar(npc: Npc, user: User)
	if not npc:askYesNo("Do you want to leave the altar? You will have to start over to come back.") then
		npc:sayOk("It won't get any easier up ahead...")
		return
	end
	user:warp(user.field.forcedReturn, ENTRANCE_SPAWN_PORTAL)
end

function zakum.summon(user: User, reactor: Reactor)
	if not user.field:signalEncounter(SUMMON_SIGNAL) then
		log(`{user.name} made offering {reactor.id} in field {user.fieldId} with no Zakum to summon`)
	end
end

function zakum.event(mode: Mode)
	return {
		fields = { mode.altar },
		bossEntry = "zakum",
		timeLimit = FIGHT_SECONDS,
		onEnter = function(instance: Instance, user: User, fieldId: number)
			instance:startEncounter()
		end,
		onEncounterEnd = function(instance: Instance, result: string)
			if result == "cleared" then
				instance:setTimeLimit(LOOT_SECONDS)
			else
				instance:finish()
			end
		end,
	}
end

return zakum
