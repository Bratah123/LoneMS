--!strict
local NORMAL_CORE_ROOM = 350060160
local NORMAL_SECOND_ROOM = 350060180
local NORMAL_THIRD_ROOM = 350060200
local EASY_CORE_ROOM = 350060220
local EASY_SECOND_ROOM = 350060240
local EASY_THIRD_ROOM = 350060260
local FALLEN_LOTUS = 8950006
local STORY_LIVES = 5

export type StoryFight = {
	fields: { number },
	entry: number,
	encounter: { [string]: number },
	lives: { [string]: any },
}

local function pacing(): { [string]: number }
	return {
		noticeMs = 2000,
		laserFallbackMs = 8000,
		laserChange = 50,
		laserReverse = 65,
		laserFaster = 20,
		laserHoldMs = 2000,
		laserMaxStep = 4,
		laserReverseLevel = 4,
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
		debris2Stun = 1,
		debris2From = 1,
		debris3Type = 50,
		debris3Damage = 30,
		debris3Stun = 1,
		debris3From = 1,
		beamCount = 2,
		slabFallMs = 1200,
		floorDelayMs = 1500,
		sphereRehitMs = 1000,
		ultimateFirstSeconds = 180,
		skillGapMs = 2000,
		strikeGraceMs = 150,
		wipeSeconds = 3,
		whiteOutMs = 2760,
	}
end

local function fight(rooms: { number }, bodies: { number }): StoryFight
	local encounter = pacing()
	encounter.room1 = rooms[1]
	encounter.room2 = rooms[2]
	encounter.room3 = rooms[3]
	encounter.core = bodies[1]
	encounter.body2 = bodies[2]
	encounter.body3 = bodies[3]
	encounter.fallenBody = FALLEN_LOTUS
	encounter.hp1 = 0
	encounter.hp2 = 0
	encounter.hp3 = 0
	return {
		fields = { rooms[1], rooms[2], rooms[3] },
		entry = rooms[1],
		encounter = encounter,
		lives = {
			count = STORY_LIVES,
			pool = "perMember",
			fields = { rooms[2], rooms[3] },
			display = "deathCountInfo",
			respawn = "room",
		},
	}
end

return {
	normal = fight(
		{ NORMAL_CORE_ROOM, NORMAL_SECOND_ROOM, NORMAL_THIRD_ROOM },
		{ 8240097, 8240098, 8240099 }
	),
	easy = fight({ EASY_CORE_ROOM, EASY_SECOND_ROOM, EASY_THIRD_ROOM }, { 8240103, 8240104, 8240105 }),
}
