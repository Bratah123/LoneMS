--!strict
-- Star Planet hub travel, shared by the hub portals, field scripts and the Limousine
local starPlanet = {}

starPlanet.channelSelectUi = 238
starPlanet.gateway = 340000009
starPlanet.plaza = 340000010
starPlanet.mainEntrance = 340000012
starPlanet.westAvenue = 340000014
starPlanet.eastAvenue = 340000015
starPlanet.arenaStreet = 340000016
starPlanet.luxuryGoods = 340000019
starPlanet.guideQuest = 43701
starPlanet.guideNpc = 1540211

-- The Limousine's stops, in menu order, each at its own arrival portal
starPlanet.limousineStops = {
	{ field = 340000010, portal = "targetPtTaxi", name = "Central Plaza" },
	{ field = 340000012, portal = "targetPt01", name = "Main Entrance" },
	{ field = 340000016, portal = "targetPtTaxi", name = "Star Arena Street" },
}

-- SP_collison_Pt: each edge group of portals walks to the next area's
-- targetPt portal, matched by the Map.wz portal positions
local walkLinks: { [number]: { [string]: { field: number, portal: string } } } = {
	[340000010] = {
		west00 = { field = 340000014, portal = "targetPt01" },
		center01 = { field = 340000011, portal = "targetPt00" },
		center00 = { field = 340000012, portal = "targetPt01" },
		center02 = { field = 340000012, portal = "targetPt01" },
		center03 = { field = 340000012, portal = "targetPt01" },
		west01 = { field = 340000012, portal = "targetPt01" },
		east01 = { field = 340000013, portal = "targetPt01" },
		east00 = { field = 340000015, portal = "targetPt01" },
	},
	[340000011] = {
		north00 = { field = 340000010, portal = "targetPt01" },
		north01 = { field = 340000014, portal = "targetPt02" },
	},
	[340000012] = {
		north00 = { field = 340000010, portal = "targetPt02" },
		north01 = { field = 340000010, portal = "targetPt02" },
		north02 = { field = 340000010, portal = "targetPt02" },
		north03 = { field = 340000010, portal = "targetPt02" },
	},
	[340000013] = {
		north00 = { field = 340000010, portal = "targetPt03" },
		north01 = { field = 340000015, portal = "targetPt02" },
	},
	[340000014] = {
		east00 = { field = 340000010, portal = "targetPt00" },
		south00 = { field = 340000011, portal = "targetPt01" },
		north00 = { field = 340000016, portal = "targetPt00" },
	},
	[340000015] = {
		west00 = { field = 340000010, portal = "targetPt04" },
		south00 = { field = 340000013, portal = "targetPt00" },
		north00 = { field = 340000016, portal = "targetPt01" },
	},
	[340000016] = {
		west00 = { field = 340000014, portal = "targetPt00" },
		east00 = { field = 340000015, portal = "targetPt00" },
	},
}

-- The plaza elevators EL_00 / EL_01 and the street's EL_02 / EL_03, side by side
local elevatorExits: { [string]: { field: number, portal: string } } = {
	EL_00 = { field = 340000016, portal = "EL_02" },
	EL_01 = { field = 340000016, portal = "EL_03" },
	EL_02 = { field = 340000010, portal = "EL_00" },
	EL_03 = { field = 340000010, portal = "EL_01" },
}

-- The Luxury Goods Department returns to the avenue's targetPt03 by cash00
starPlanet.luxuryReturnPortal = "targetPt03"

function starPlanet.openChannelSelect(user: User)
	user:openUI(starPlanet.channelSelectUi)
end

-- Ends the script with the warp back to the field saved on entry
function starPlanet.leave(user: User): never
	return user:leaveStarPlanet()
end

function starPlanet.rideElevator(user: User, portalName: string)
	local exit = elevatorExits[portalName]
	if exit ~= nil then
		user:warp(exit.field, exit.portal)
	end
end

-- north00_1_1 and north00 are one edge group
function starPlanet.walk(user: User, portalName: string)
	local links = walkLinks[user.fieldId]
	local group = string.gsub(portalName, "_%d+$", "")
	while string.find(group, "_%d+$") do
		group = string.gsub(group, "_%d+$", "")
	end
	local link = if links ~= nil then links[group] else nil
	if link ~= nil then
		user:warp(link.field, link.portal)
	end
end

function starPlanet.startGuide(user: User)
	local quest = user:quest(starPlanet.guideQuest)
	if quest.state == 0 and quest:canStart(starPlanet.guideNpc) then
		quest:start(starPlanet.guideNpc)
	end
end

return starPlanet
