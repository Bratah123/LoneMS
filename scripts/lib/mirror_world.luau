--!strict
-- The Mirror World: Zero's Temple, the Time Gate, the towns, the dungeon portals and the story skip line
local mirrorWorld = {}

mirrorWorld.field = {
	zeroTemple = 320000000,
	subspaceBridge = 320000100,
	leafre = 321100000,
	ariant = 322000000,
	henesys = 323000000,
	happyValley = 324000000,
	edelstein = 325000000,
	magatia = 326000000,
	ludibrium = 327000000,
	darkTempleOfTime = 328000000,
	kritias = 329000000,
}

mirrorWorld.npc = {
	dungeonEntrance = 2400023,
	mapleWorldPortal = 2400025,
	timeGate = 2400026,
}

-- CWvsContext::UI_Open 0x16AFBC0 type 168 (case 106) creates CUITimeGate
mirrorWorld.timeGateUi = 168

-- Subspace Bridge (320000100) in00 leads back to the temple's out01
mirrorWorld.bridgeFromTemplePortal = "in00"

-- Etc/TimeGate.img village keys and the Mirror World town each one opens
local timeGateTowns: { [string]: number } = {
	CR = mirrorWorld.field.kritias,
	LF = mirrorWorld.field.leafre,
	AR = mirrorWorld.field.ariant,
	HN = mirrorWorld.field.henesys,
	MR = mirrorWorld.field.happyValley,
	ED = mirrorWorld.field.edelstein,
	MG = mirrorWorld.field.magatia,
	RD = mirrorWorld.field.ludibrium,
	TT = mirrorWorld.field.darkTempleOfTime,
}

-- The Maple World towns the Maple World Portal (2400025) reaches
mirrorWorld.mapleTowns = {
	100000000, -- Henesys
	240000000, -- Leafre
	260000000, -- Ariant
	250000000, -- Mu Lung
	310000000, -- Edelstein
	261000000, -- Magatia
	220000000, -- Ludibrium
	270000000, -- Temple of Time
}

-- TimeGate_<key>: the village's Mirror World town
function mirrorWorld.timeGateWarp(user: User, npc: Npc, key: string)
	local town = timeGateTowns[key]
	if town == nil then
		npc:sayOk("The light of this gate flickers, but no village answers on the other side.")
		return
	end
	user:warp(town)
end

-- nextDungeonN (+N) and beforeDungeonN (-N) inside a mirror dungeon run
function mirrorWorld.stageMove(user: User, offset: number)
	local target = user:mirrorDungeonStage(offset)
	if target == 0 then
		if offset > 0 then
			user:message("Defeat every monster here before you move on.")
		end
		return
	end
	user:warp(target)
end

-- NPCs whose talk belongs to the skipped Zero story
function mirrorWorld.storySkipped(npc: Npc)
	npc:sayOk("The story of Alpha and Beta is already behind you on this server, so I have nothing more for you right now.")
end

-- Portals into the scenes of the skipped Zero story
function mirrorWorld.storyPortalSkipped(user: User)
	user:message("This way leads into the Zero story, which is already behind you on this server.")
end

return mirrorWorld
