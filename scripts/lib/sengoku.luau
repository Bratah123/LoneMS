--!strict
-- The Sengoku fields, NPCs and portals Kanna and Hayato share, with the Hayato branch points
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

export type HayatoFieldHook = (user: User, field: Field) -> boolean
export type HayatoPortalHook = (user: User, portal: Portal) -> boolean

-- The Hayato branch of a shared field or portal script, built by the Hayato line: true once handled
local function fieldNotYetBuilt(_user: User, _field: Field): boolean
	return false
end

local function portalNotYetBuilt(_user: User, _portal: Portal): boolean
	return false
end

local function npcNotYetBuilt(_npc: Npc, _user: User): boolean
	return false
end

export type HayatoNpcHook = (npc: Npc, user: User) -> boolean

export type HayatoHooks = {
	-- The npc scripts of the shared Momijigaoka cast, before their Kanna steps
	npcTalk: HayatoNpcHook,
	-- hayatoJobChange, 807040000: the 4001 -> 4100 job change
	jobChange: HayatoFieldHook,
	-- momiji_Enter, 807000000
	momijigaokaEnter: HayatoFieldHook,
	-- q57104portal, 807040000 / 807040100 east00
	hillsidePortal: HayatoPortalHook,
	-- momijiTraining, 807000000 in00
	trainingDojo: HayatoPortalHook,
	-- enterHonnouji, 807020100 north00
	enterHonnouji: HayatoPortalHook,
	-- q57141p, 807050200 west00 and 807050204 out00
	honnoujiPortal: HayatoPortalHook,
	-- q57141d, 807050201-807050204
	honnoujiScene: HayatoFieldHook,
}

local hayato: HayatoHooks = {
	npcTalk = npcNotYetBuilt,
	jobChange = fieldNotYetBuilt,
	momijigaokaEnter = fieldNotYetBuilt,
	hillsidePortal = portalNotYetBuilt,
	trainingDojo = portalNotYetBuilt,
	enterHonnouji = portalNotYetBuilt,
	honnoujiPortal = portalNotYetBuilt,
	honnoujiScene = fieldNotYetBuilt,
}
sengoku.hayato = hayato

return sengoku
