--!strict
local boss = require("lib/boss")

local horntail = {}

export type Mode = {
	name: string,
	label: string,
	event: string,
	difficulty: number,
	trial1: number,
	trial2: number,
	cave: number,
}

horntail.mode = {
	easy = {
		name = "Easy",
		label = "Easy Horntail",
		event = "horntail_easy",
		difficulty = 0,
		trial1 = 240060002,
		trial2 = 240060102,
		cave = 240060300,
	} :: Mode,
	normal = {
		name = "Normal",
		label = "Normal Horntail",
		event = "horntail",
		difficulty = 1,
		trial1 = 240060000,
		trial2 = 240060100,
		cave = 240060200,
	} :: Mode,
	chaos = {
		name = "Chaos",
		label = "Chaos Horntail",
		event = "horntail_chaos",
		difficulty = 3,
		trial1 = 240060001,
		trial2 = 240060101,
		cave = 240060201,
	} :: Mode,
}

local modes: { Mode } = { horntail.mode.easy, horntail.mode.normal, horntail.mode.chaos }
horntail.modes = modes

local BOSS_GROUP = "horntail"
local SQUAD_FIELD = 240050400
local SQUAD_SPAWN_PORTAL = "sp"
local FIGHT_SECONDS = 60 * 60
local LOOT_SECONDS = 2 * 60

local SUMMON_HEAD_SIGNAL = 1
local NEXT_ROOM_SIGNAL = 2
local SUMMON_SIGNAL = 3

function horntail.modeByField(fieldId: number): Mode?
	for _, mode in horntail.modes do
		if mode.trial1 == fieldId or mode.trial2 == fieldId or mode.cave == fieldId then
			return mode
		end
	end
	return nil
end

local function modeChoices(): { string }
	local choices = {}
	for _, mode in horntail.modes do
		table.insert(choices, `#b{mode.label}#k (Lv. {bossGradeMinLevel(BOSS_GROUP, mode.difficulty)}+)`)
	end
	return choices
end

local function meetsGrade(npc: Npc, user: User, mode: Mode): boolean
	local blocked = user:bossGradeBlocked(BOSS_GROUP, mode.difficulty, true)
	if blocked == nil then
		return true
	end
	npc:sayOk(`#b{blocked}#k does not meet the requirements for #b{mode.label}#k.`)
	return false
end

function horntail.acceptParty(npc: Npc, user: User)
	if not user.partyLeader then
		npc:sayOk("Only the party leader can enter. Form a party, and have its leader talk to me.")
		return
	end
	local choice = npc:askMenu("Organize the Horntail Party. Which Horntail will your party face?", modeChoices())
	local mode = horntail.modes[choice + 1]
	if mode == nil then
		return
	end
	if not meetsGrade(npc, user, mode) then
		return
	end
	if not boss.checkEntry(npc, user, BOSS_GROUP) then
		return
	end
	if not npc:askYesNo(`Will your party enter #b{mode.label}#k? Your whole party will come along.`) then
		npc:sayOk("Come back when your party is ready.")
		return
	end
	if not meetsGrade(npc, user, mode) then
		return
	end
	user:createInstance(mode.event, nil, true)
end

function horntail.leave(npc: Npc, user: User)
	if horntail.modeByField(user.fieldId) == nil then
		npc:sayOk("The Crystal of Roots glows quietly.")
		return
	end
	if not npc:askYesNo("Do you want to leave? You will not be able to come back.") then
		return
	end
	user:warp(SQUAD_FIELD, SQUAD_SPAWN_PORTAL)
end

local function signal(user: User, signalId: number, action: string)
	if not user.field:signalEncounter(signalId, user.id) then
		log(`{user.name} tried to {action} in field {user.fieldId} with no Horntail encounter running`)
	end
end

function horntail.summonHead(user: User)
	signal(user, SUMMON_HEAD_SIGNAL, "summon a head")
end

function horntail.nextRoom(user: User)
	signal(user, NEXT_ROOM_SIGNAL, "move to the next room")
end

function horntail.summon(user: User, reactor: Reactor)
	signal(user, SUMMON_SIGNAL, `summon Horntail with reactor {reactor.id}`)
end

function horntail.event(mode: Mode)
	return {
		fields = { mode.trial1, mode.trial2, mode.cave },
		bossEntry = BOSS_GROUP,
		timeLimit = FIGHT_SECONDS,
		onEnter = function(instance: Instance, user: User, fieldId: number)
			if not instance.encounterRunning then
				instance:startEncounter()
			end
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

return horntail
