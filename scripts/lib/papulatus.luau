--!strict
local boss = require("lib/boss")

local papulatus = {}

local MEDAL = 4031172
local PIECE = 4031179
local MACHINE_APPARATUS = 2041025
local ORIGIN_OF_CLOCKTOWER = 220080001
local DEEP_INSIDE_THE_CLOCKTOWER = 220080000
local LUDIBRIUM = 220000000
local ROOM_PORTAL = "st00"
local BOSS_GROUP = "papulatus"
local PIECE_INVENTORY_FULL = "Make room in your Etc inventory for the <Piece of Cracked Dimension> first."

papulatus.item = {
	medal = MEDAL,
	piece = PIECE,
}

papulatus.npc = {
	machineApparatus = MACHINE_APPARATUS,
}

papulatus.mode = {
	normal = {
		key = "normal",
		label = "Papulatus",
		event = "papulatus",
		difficulty = 1,
		fields = { ORIGIN_OF_CLOCKTOWER },
		encounter = {
			firstBody = 8500000,
			summonX = -413,
			summonY = -400,
			summonLimit = 8,
			skillGapMs = 5000,
		},
	} :: boss.Mode,
}

local modes: { boss.Mode } = { papulatus.mode.normal }
papulatus.modes = modes

local function mayReceivePiece(user: User): boolean
	return user:hasItem(PIECE) or user:canHold(PIECE)
end

local function handOutPiece(_instance: Instance, user: User, _mode: boss.Mode, _fieldId: number)
	if user:hasItem(PIECE) then
		return
	end
	if not user:canHold(PIECE) or not user:gainItem(PIECE) then
		user:message(PIECE_INVENTORY_FULL)
	end
end

papulatus.boss = boss.define({
	group = BOSS_GROUP,
	modes = modes,
	pickMode = "entrance",
	exit = DEEP_INSIDE_THE_CLOCKTOWER,
	exitPortal = ROOM_PORTAL,
	returnField = LUDIBRIUM,
	afterClear = "keepClock",
	startOn = "enter",
	sharedRoom = {
		capacity = 12,
		entryPortal = ROOM_PORTAL,
		busyText = "The battle against Papulatus has already begun, so you may not enter this place.",
		fullText = "The room is already in full capacity with people battling against Papulatus.",
	},
	outsideReactors = {
		field = DEEP_INSIDE_THE_CLOCKTOWER,
		names = { "ludigate1", "ludigate2", "ludigate3" },
		idle = 0,
		busy = 1,
	},
	onEnter = handOutPiece,
	text = {
		notLeader = "",
		leave = "Beep... beep... you can make your escape to a safer place through me. Beep ... beep ... would you like to leave this place?",
	},
})

function papulatus.enterRoom(user: User)
	if user:bossEntriesLeft(BOSS_GROUP) <= 0 then
		user:message("You can only enter The Origin of Clocktower twice a day.")
		return
	end
	if not mayReceivePiece(user) then
		user:message(PIECE_INVENTORY_FULL)
		return
	end
	user:enterSharedRoom(papulatus.mode.normal.event)
end

return papulatus
