--!strict
local boss = require("lib/boss")

local hilla = {}

hilla.npc = {
	medina = 2184000,
	exitMedina = 2184001,
}

local ENTRANCE = 262030000
local SPAWN_PORTAL = "sp"
local BACK_PORTAL = "st00"
local FAIL_SHOW_SECONDS = 5
local FAIL_EFFECT = "hillah/fail"
local HARD_LIVES = 15
local BLOODFANG_COUNT = 3

hilla.mode = {
	normal = {
		key = "normal",
		label = "Normal Hilla",
		event = "hilla",
		difficulty = 1,
		fields = { 262030100, 262030200, 262030300, 262030310 },
		corridors = { 262030100, 262030200 },
		bossRoom = 262030300,
		abode = 262030310,
		encounter = {
			bloodfang1 = 8870003,
			bloodfang2 = 8870004,
			bloodfangCount = BLOODFANG_COUNT,
		},
	} :: boss.Mode,
	hard = {
		key = "hard",
		label = "Hard Hilla",
		event = "hilla_hard",
		difficulty = 2,
		fields = { 262031100, 262031110, 262031200, 262031210, 262031300, 262031310 },
		corridors = { 262031100, 262031200 },
		bossRoom = 262031300,
		abode = 262031310,
		encounter = {
			bloodfang1 = 8870103,
			bloodfang2 = 8870104,
			bloodfangCount = BLOODFANG_COUNT,
		},
		lives = {
			count = HARD_LIVES,
			fields = { 262031300 },
			display = "remainLife",
		} :: boss.Lives,
	} :: boss.Mode,
}

local modes: { boss.Mode } = { hilla.mode.normal, hilla.mode.hard }
hilla.modes = modes

hilla.boss = boss.define({
	group = "hilla",
	modes = modes,
	pickMode = "menu",
	text = {
		menu = "Hilla waits at the top of her tower. Which Hilla will your party face?",
		notLeader = "Only the party leader can lead the way into Hilla's Tower. Form a party, and have its leader talk to me.",
		confirm = function(mode: boss.Mode): string
			return `Will your party enter #b{mode.label}#k's tower? Your whole party will come along.`
		end,
		leave = "Do you want to leave Hilla's Tower? You will not be able to come back.",
		stay = "Then go, and bring Hilla down.",
		notInside = "May the light of Azwan guide you.",
	},
	exit = ENTRANCE,
	exitPortal = SPAWN_PORTAL,
	fightSeconds = 30 * 60,
	afterClear = "keepClock",
	showClock = true,
	startOn = "script",
	onClear = function(instance: Instance, mode: boss.Mode)
		instance:npcShow(mode.bossRoom, hilla.npc.exitMedina, true)
	end,
	onLivesGone = function(instance: Instance, mode: boss.Mode)
		instance:screenEffect(mode.bossRoom, FAIL_EFFECT)
		instance:setTimeLimit(FAIL_SHOW_SECONDS)
	end,
})

function hilla.nextRoom(user: User)
	local mode = hilla.boss:modeByField(user.fieldId)
	local corridors: { number } = if mode ~= nil then mode.corridors else {}
	local index = table.find(corridors, user.fieldId)
	if mode == nil or index == nil then
		log(`{user.name} used hillah_next outside a Hilla corridor, in field {user.fieldId}`)
		return
	end
	if user.field:mobCount() > 0 then
		user:message("You must defeat every monster in this corridor before you can move on.")
		return
	end
	if hilla.boss:signal(user, "next") then
		return
	end
	local nextField: number = corridors[index + 1] or mode.bossRoom
	user:warp(nextField, SPAWN_PORTAL)
end

local function leaveOutOfLives(user: User)
	local medina = user:speaker(hilla.npc.exitMedina)
	if not medina:askYesNo("You have no lives left, and Hilla's Tower will not let you back in. Do you want to leave?") then
		medina:sayOk("Then wait here until the battle is over.")
		return
	end
	user:warp(ENTRANCE, SPAWN_PORTAL)
end

function hilla.back(user: User)
	local mode = hilla.boss:modeByField(user.fieldId)
	if mode == nil or user.fieldId ~= mode.abode then
		log(`{user.name} used back_hillah outside a Hilla abode, in field {user.fieldId}`)
		return
	end
	if user:outOfLivesIn(mode.bossRoom) then
		leaveOutOfLives(user)
		return
	end
	if hilla.boss:signal(user, "back") then
		return
	end
	user:warp(mode.bossRoom, BACK_PORTAL)
end

return hilla
