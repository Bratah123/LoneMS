--!strict
-- The Sengoku fields, NPCs and portals Kanna and Hayato share
local sengoku = {}

sengoku.kNotStarted = 0
sengoku.kStarted = 1
sengoku.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
sengoku.kSharedInstance = 0

-- Job::kHayatoJr 4001 and the 41xx line, Job::kKannaJr 4002 and the 42xx line
sengoku.job = {
	hayatoJr = 4001,
	hayato1 = 4100,
	hayato2 = 4110,
	hayato3 = 4111,
	hayato4 = 4112,
	kannaJr = 4002,
	kanna1 = 4200,
	kanna2 = 4210,
	kanna3 = 4211,
	kanna4 = 4212,
}

function sengoku.isHayato(job: number): boolean
	return job == sengoku.job.hayatoJr or math.floor(job / 100) == 41
end

function sengoku.isKanna(job: number): boolean
	return job == sengoku.job.kannaJr or math.floor(job / 100) == 42
end

sengoku.field = {
	momijigaoka = 807000000,
	unfamiliarHillside = 807040000,
	momijigaokaEntrance = 807040100,
	trainingDojo1 = 807030000,
	trainingDojo2 = 807030100,
	trainingDojo3 = 807030200,
	mapleHillRoad1 = 807010000,
	mapleHillRoad2 = 807010100,
	momijigahara1 = 807020000,
	momijigahara2 = 807020100,
	honnoujiEasternWall = 807050200,
	honnoujiEasternWallExterior = 807050201,
	honnoujiTemple = 807050202,
	honnoujiEasternGrounds = 807050203,
	honnoujiEasternWallEscape = 807050204,
}

-- Map.wz portal names the shared portal scripts warp to
sengoku.portal = {
	entranceWest = "west00",
	momijigaokaWest = "west00",
}

-- Map.wz 807020100 portal 4, north00, where a Honnou-ji copy sends the user back
sengoku.honnoujiReturnPortal = 4
-- Map.wz 807000000 portal 4, in00, where a Training Dojo copy sends the user back
sengoku.dojoReturnPortal = 4

-- The Momijigaoka cast both classes meet
sengoku.npc = {
	takeda = 9130000,
	mouri = 9130008,
	kenshin = 9130009,
	haruaki = 9130010,
	sakuno = 9130021,
	sakunoHonnouji = 9130071,
}

return sengoku
