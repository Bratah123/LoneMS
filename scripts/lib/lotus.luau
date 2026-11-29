--!strict
local boss = require("lib/boss")

local lotus = {}

local LOBBY = 350060300
local CORE_ROOM = 350060400
local SECOND_ROOM = 350060500
local THIRD_ROOM = 350060600
local BLACK_HEAVEN_HUB = 913050010
local BOSS_GROUP = "lotus"
local SELF_SPEAKER = 0
local FRAGMENT = 4034369
local FALLEN_LOTUS = 8950006
local PLAYER_SPEAKS = { playerSpeaks = true }
local ROOMS = { CORE_ROOM, SECOND_ROOM, THIRD_ROOM }

lotus.field = {
	lobby = LOBBY,
	coreRoom = CORE_ROOM,
	secondRoom = SECOND_ROOM,
	thirdRoom = THIRD_ROOM,
	hub = BLACK_HEAVEN_HUB,
}

lotus.text = {
	noParty = "Please create a party before going in.",
	leaveCleared = "You have defeated Lotus. Do you want to leave?",
	noRoomForFragment = "Make room in your Etc inventory first.",
}

lotus.mode = {
	hard = {
		key = "hard",
		label = "Hard Lotus",
		event = "lotus",
		difficulty = 2,
		menuChoice = "Go to the Black Heaven Core (Hard Mode). (Lv. %d+)",
		fields = ROOMS,
		returnField = LOBBY,
		encounter = {
			room1 = CORE_ROOM,
			room2 = SECOND_ROOM,
			room3 = THIRD_ROOM,
			core = 8950000,
			body2 = 8950001,
			body3 = 8950002,
			fallenBody = FALLEN_LOTUS,
			hp1 = 2000000000000,
			hp2 = 2700000000000,
			hp3 = 3400000000000,
		},
	} :: boss.Mode,
}

local modes: { boss.Mode } = { lotus.mode.hard }
lotus.modes = modes

local function keepClearedRunOpen(instance: Instance, _mode: boss.Mode)
	if instance.encounterCleared then
		log(`Lotus instance {instance.id}: every member inside is out of lives after the clear, the run stays open`)
		return
	end
	instance:finish()
end

lotus.boss = boss.define({
	group = BOSS_GROUP,
	modes = modes,
	pickMode = "menu",
	text = {
		menu = "Do you want to head to Black Heaven Core to fight Lotus?",
		menuCancel = "Never mind.",
		notLeader = "Only the party leader can request to enter.",
		leave = "Are you sure you want to leave the battlefield and abandon your party members?",
		notInside = "There is no battlefield to leave here.",
	},
	exit = LOBBY,
	fightSeconds = 30 * 60,
	afterClear = "keepClock",
	showClock = true,
	strictPortals = true,
	startOn = "script",
	lives = {
		count = 5,
		pool = "perMember",
		fields = ROOMS,
		display = "deathCountInfo",
		respawn = "room",
	},
	clearDiseases = { 120, 122, 123, 126, 132 },
	onLivesGone = keepClearedRunOpen,
	encounter = {
		noticeMs = 2000,
		laserFallbackMs = 8000,
		laserChange = 50,
		laserReverse = 65,
		laserFaster = 20,
		laserHoldMs = 2000,
		laserMaxStep = 4,
		laserReverseLevel = 1,
		laserStepLowLevel = 2,
		laserStepHighLevel = 3,
		botSeconds = 2,
		botLimit = 12,
		botFirstMs = 5000,
		debrisMs = 1500,
		debrisCount = 1,
		debrisSpeed = 300,
		debrisSpeedFactor = 1,
		debrisSpread = 1000,
		debrisStunLevel = 1,
		debris1Type = 48,
		debris1Damage = 10,
		debris1Stun = 1,
		debris1From = 1,
		debris2Type = 49,
		debris2Damage = 20,
		debris2Stun = 2,
		debris2From = 1,
		debris3Type = 50,
		debris3Damage = 30,
		debris3Stun = 3,
		debris3From = 1,
		debris4Type = 51,
		debris4Damage = 30,
		debris4Stun = 2,
		debris4From = 2,
		debris5Type = 52,
		debris5Damage = 100,
		debris5Stun = 0,
		debris5From = 3,
		beamCount = 2,
		slabFallMs = 1200,
		floorDelayMs = 1500,
		sphereRehitMs = 1000,
		ultimateFirstSeconds = 180,
		skillGapMs = 2000,
		strikeGraceMs = 150,
		wipeSeconds = 3,
		whiteOutMs = 2760,
	},
})

local function playerBox(user: User): Npc
	local speaker = user:speaker(SELF_SPEAKER)
	local box = {}
	function box.sayOk(_self: any, text: string)
		speaker:sayOk(text, PLAYER_SPEAKS)
	end
	function box.sayNext(_self: any, text: string)
		speaker:sayNext(text, PLAYER_SPEAKS)
	end
	function box.askYesNo(_self: any, text: string): boolean
		return speaker:askYesNo(text, PLAYER_SPEAKS)
	end
	function box.askMenu(_self: any, text: string, choices: { string }): number
		return speaker:askMenu(text, choices, PLAYER_SPEAKS)
	end
	return (box :: any) :: Npc
end

local function hasParty(user: User): boolean
	return user.partyLeader or #user:partyMembers() > 1
end

function lotus.door(user: User)
	local box = playerBox(user)
	if not hasParty(user) then
		box:sayOk(lotus.text.noParty)
		return
	end
	lotus.boss:acceptParty(box, user)
end

local function lotusDefeated(user: User): boolean
	local field = user.field
	return field.encounterCleared or (user.fieldId == THIRD_ROOM and field:mobCount(FALLEN_LOTUS) > 0)
end

function lotus.leave(user: User)
	if lotus.boss:modeByField(user.fieldId) == nil then
		log(`{user.name} used a Lotus room exit in field {user.fieldId}, which is no Lotus room`)
		return
	end
	local question = if lotusDefeated(user) then lotus.text.leaveCleared else lotus.boss.spec.text.leave
	if not playerBox(user):askYesNo(question) then
		return
	end
	user:warp(LOBBY)
end

function lotus.leaveLobby(user: User)
	user:warp(BLACK_HEAVEN_HUB)
end

function lotus.platform(user: User, portal: string)
	if user.instanceId == 0 or lotus.boss:modeByField(user.fieldId) == nil then
		return
	end
	user:teleport(portal)
end

function lotus.finishFragmentHunt(npc: Npc, user: User, quest: Quest)
	if not quest:canComplete() then
		return
	end
	if not user:canHold(FRAGMENT) then
		npc:sayOk(lotus.text.noRoomForFragment)
		return
	end
	if quest:complete() then
		user:gainItem(FRAGMENT)
	end
end

return lotus
