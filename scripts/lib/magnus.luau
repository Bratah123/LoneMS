--!strict
local boss = require("lib/boss")

local magnus = {}

magnus.npc = {
	door = 3001020,
	easyDoor = 3001032,
	exit = 3001021,
}

local ENTRANCE = 401060000
local EASY_ENTRANCE = 401060399
local PANTHEON = 400000000
local BLACK_MARKET = 401040000
local EASY_ROOM = 401060300
local NORMAL_ROOM = 401060200
local HARD_ROOM = 401060100

local function livesIn(room: number): boss.Lives
	return {
		pool = "shared",
		count = "field",
		fields = { room },
		display = "deathCountInfo",
		respawn = "room",
	}
end

magnus.mode = {
	easy = {
		key = "easy",
		label = "Easy Magnus",
		event = "magnus_easy",
		difficulty = 0,
		group = "magnus_easy",
		fields = { EASY_ROOM },
		room = EASY_ROOM,
		entrance = EASY_ENTRANCE,
		entranceNpc = magnus.npc.easyDoor,
		returnField = EASY_ENTRANCE,
		lives = livesIn(EASY_ROOM),
		encounter = {
			boss = 8880010,
			stone1Damage = 10,
			stone2Damage = 30,
			stone2From = 3,
			stone3Damage = 50,
			stage1Interval = 5000,
			stage2Interval = 4500,
			stage3Interval = 4000,
			stage4Interval = 3000,
			stage1Count = 4,
			stage2Count = 5,
			stage3Count = 6,
			stage4Count = 8,
			gasVents = 0,
		},
	} :: boss.Mode,
	normal = {
		key = "normal",
		label = "Magnus",
		event = "magnus_normal",
		menuChoice = "Tyrant's Throne (Normal Mode, Lv. %d+)",
		difficulty = 1,
		group = "magnus_normal",
		fields = { NORMAL_ROOM },
		room = NORMAL_ROOM,
		entrance = ENTRANCE,
		entranceNpc = magnus.npc.door,
		returnField = PANTHEON,
		lives = livesIn(NORMAL_ROOM),
		encounter = {
			boss = 8880002,
			stone1Damage = 50,
			stone2Damage = 100,
			stone2From = 1,
			stone3Damage = 100,
			stage1Interval = 4000,
			stage2Interval = 3500,
			stage3Interval = 3000,
			stage4Interval = 2000,
			stage1Count = 5,
			stage2Count = 7,
			stage3Count = 9,
			stage4Count = 12,
			gasVents = 2,
			gasSkill = 123,
			gasLevel = 12,
			gasIgnoreResist = 1,
			gasSeconds = 5,
			gasInterval1 = 30000,
			gasInterval2 = 25000,
			gasInterval3 = 20000,
			gasInterval4 = 15000,
		},
	} :: boss.Mode,
	hard = {
		key = "hard",
		label = "Hard Magnus",
		event = "magnus_hard",
		menuChoice = "Tyrant's Throne (Hard Mode, Lv. %d+).",
		difficulty = 2,
		group = "magnus_hard",
		fields = { HARD_ROOM },
		room = HARD_ROOM,
		entrance = ENTRANCE,
		entranceNpc = magnus.npc.door,
		returnField = PANTHEON,
		lives = livesIn(HARD_ROOM),
		encounter = {
			boss = 8880000,
			stone1Damage = 50,
			stone2Damage = 100,
			stone2From = 1,
			stone3Damage = 100,
			stage1Interval = 3500,
			stage2Interval = 3000,
			stage3Interval = 2500,
			stage4Interval = 1800,
			stage1Count = 6,
			stage2Count = 8,
			stage3Count = 11,
			stage4Count = 14,
			gasVents = 2,
			gasSkill = 123,
			gasLevel = 12,
			gasIgnoreResist = 1,
			gasSeconds = 5,
			gasInterval1 = 25000,
			gasInterval2 = 20000,
			gasInterval3 = 15000,
			gasInterval4 = 10000,
		},
	} :: boss.Mode,
}

local modes: { boss.Mode } = { magnus.mode.easy, magnus.mode.normal, magnus.mode.hard }
magnus.modes = modes

magnus.boss = boss.define({
	group = "magnus",
	modes = modes,
	pickMode = "entranceMenu",
	menuOrder = { "hard", "normal" },
	text = {
		menu = "Are you ready to move to the Tyrant's Throne and challenge Magnus?",
		menuCancel = "Cancel",
		notLeader = "Only the party leader can lead the way to Magnus's throne. Form a party, and have its leader step through the door.",
		noMode = "The door to Magnus's throne does not open from here.",
		confirm = function(mode: boss.Mode): string
			return `Will your party face #b{mode.label}#k? Your whole party will come along, and you will have 30 minutes.`
		end,
		leave = "Do you want to leave Magnus's throne? You will not be able to come back.",
		stay = "Then go back, and bring the tyrant down.",
		notInside = "The way out of Heliseum is behind you.",
	},
	exit = "forcedReturn",
	fightSeconds = 30 * 60,
	afterClear = "keepClock",
	showClock = true,
	startOn = "script",
	encounter = {
		zone2At = 75,
		zone3At = 50,
		zone4At = 25,
		stone1Type = 1,
		stone1From = 1,
		stone2Type = 6,
		stone3Type = 8,
		stone3From = 3,
		stoneSpeed = 300,
		stoneSpeedFactor = 1,
		stoneSpread = 2000,
	},
})

function magnus.leaveEntrance(user: User)
	user:warp(BLACK_MARKET)
end

return magnus
