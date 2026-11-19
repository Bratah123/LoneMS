--!strict
local boss = require("lib/boss")

local vonLeon = {}

vonLeon.npc = {
	statue = 2161005,
	vonLeon = 2161000,
}

local ENTRANCE = 211070000
local PRISON_KEY = 4032860
local SHARED_INSTANCE = 0

local EASY_ROOM = 211070102
local EASY_PRISON = 211070103
local EASY_ROOF = 211070111
local NORMAL_ROOM = 211070100
local NORMAL_PRISON = 211070101
local NORMAL_ROOF = 211070110

local SUMMON_TEXT = "Are you the warriors who came to defeat me? Or are you from the Anti Black Mage Alliance? It doesn't matter who you are ... There's no need for chitchatting if we are sure about each other's purpose...\r\nBring it on, you fools!"

vonLeon.text = {
	prisonLocked = "The portal is sealed. You need the Key to the Aerial Prison.",
	prisonHint = "Break the boxes to find the Key to the Aerial Prison.",
}

vonLeon.mode = {
	easy = {
		key = "easy",
		label = "Easy Von Leon",
		menuChoice = "Easy Mode (Level %d and above)",
		event = "von_leon_easy",
		difficulty = 0,
		fields = { EASY_ROOM, EASY_PRISON, EASY_ROOF },
		room = EASY_ROOM,
		prison = EASY_PRISON,
		roof = EASY_ROOF,
		deathReturns = { [EASY_PRISON] = EASY_ROOF },
		keepItemsIn = EASY_PRISON,
		encounter = {
			statue = 8840013,
			consumeTemplate = 8840011,
		},
	} :: boss.Mode,
	normal = {
		key = "normal",
		label = "Von Leon",
		menuChoice = "Normal Mode (Level %d and above)",
		event = "von_leon_normal",
		difficulty = 1,
		fields = { NORMAL_ROOM, NORMAL_PRISON, NORMAL_ROOF },
		room = NORMAL_ROOM,
		prison = NORMAL_PRISON,
		roof = NORMAL_ROOF,
		deathReturns = { [NORMAL_PRISON] = NORMAL_ROOF },
		keepItemsIn = NORMAL_PRISON,
		encounter = {
			statue = 8840010,
			consumeTemplate = 0,
		},
	} :: boss.Mode,
}

local modes: { boss.Mode } = { vonLeon.mode.easy, vonLeon.mode.normal }
vonLeon.modes = modes

local function sendPrisonHint(instance: Instance, user: User, mode: boss.Mode, fieldId: number)
	if fieldId == mode.prison then
		user:message(vonLeon.text.prisonHint)
	end
end

vonLeon.boss = boss.define({
	group = "von_leon",
	modes = modes,
	pickMode = "menu",
	text = {
		menu = "<Boss: Von Leon>\r\nChoose a mode.",
		notLeader = "Only the leader of a party may lead the way into the Audience Room.",
		confirm = function(mode: boss.Mode): string
			return `Will your party face #b{mode.label}#k? You will have 30 minutes.`
		end,
		leave = "Would you like to leave the Audience Room?",
	},
	exit = ENTRANCE,
	returnField = ENTRANCE,
	fightSeconds = 30 * 60,
	afterClear = "keepClock",
	showClock = true,
	startOn = "script",
	removeItems = { PRISON_KEY },
	onEnter = sendPrisonHint,
	encounter = {
		startNpc = vonLeon.npc.vonLeon,
		bossX = 6,
		bossY = -183,
		prisonBox = 2112018,
		consumeEvery = 0,
		consumeDelay = 0,
		focusWindow = 15000,
		focusEvery = 5000,
		teleportMinDistance = 400,
		edgeDistance = 300,
		fsmTickMs = 1000,
	},
})

local function modeByRoom(fieldId: number): boss.Mode?
	for _, mode in modes do
		if mode.room == fieldId then
			return mode
		end
	end
	return nil
end

local function modeByPrison(fieldId: number): boss.Mode?
	for _, mode in modes do
		if mode.prison == fieldId then
			return mode
		end
	end
	return nil
end

function vonLeon.talkStatue(npc: Npc, user: User)
	if modeByRoom(user.fieldId) ~= nil then
		vonLeon.boss:leave(npc, user)
		return
	end
	if user.fieldId ~= ENTRANCE then
		log(`{user.name} talked to the Lion King Guardian Statue outside the Audience Room, in field {user.fieldId}`)
		return
	end
	vonLeon.boss:acceptParty(npc, user)
end

function vonLeon.portalNpc(user: User)
	if user.fieldId ~= ENTRANCE and modeByRoom(user.fieldId) == nil then
		log(`{user.name} used a portalNPC portal in field {user.fieldId}, which is no Von Leon field`)
		return
	end
	user:openNpc(vonLeon.npc.statue)
end

function vonLeon.talkVonLeon(npc: Npc, user: User)
	if modeByRoom(user.fieldId) == nil then
		log(`{user.name} talked to Von Leon outside an Audience Room, in field {user.fieldId}`)
		return
	end
	if npc:askAccept(SUMMON_TEXT) then
		vonLeon.boss:signal(user, "summon")
	end
end

function vonLeon.prisonExit(user: User)
	local mode = modeByPrison(user.fieldId)
	if mode == nil or user.instanceId == SHARED_INSTANCE then
		log(`{user.name} used the Aerial Prison exit outside an Aerial Prison copy, in field {user.fieldId}`)
		return
	end
	local held = user:itemCount(PRISON_KEY)
	local keyTaken = held > 0 and user:removeItem(PRISON_KEY, held)
	if not keyTaken and user.field.encounterRunning then
		user:message(vonLeon.text.prisonLocked, "notice")
		return
	end
	user:warp(mode.room)
end

return vonLeon
