--!strict
-- Monster Park Shuttle (9071003), also the Quick Move button: towns to the lobby and back
local monsterPark = require("lib/monster_park")

-- Etc.wz MapObjectInfo shuttle towns, portal mPark00 where the Map.wz town has one
local kTowns: { { name: string, field: number, portal: string? } } = {
	{ name = "Henesys", field = 100000000, portal = "mPark00" },
	{ name = "Nautilus", field = 120000100 },
	{ name = "Orbis", field = 200000000, portal = "mPark00" },
	{ name = "El Nath", field = 211000000, portal = "mPark00" },
	{ name = "Ludibrium", field = 220000000, portal = "mPark00" },
	{ name = "Omega Sector", field = 221000000, portal = "mPark00" },
	{ name = "Korean Folk Town", field = 222000000, portal = "mPark00" },
	{ name = "Aquarium", field = 230000000, portal = "mPark00" },
	{ name = "Leafre", field = 240000000, portal = "mPark00" },
	{ name = "Kritias", field = 241000120, portal = "mPark00" },
	{ name = "Mu Lung", field = 250000000, portal = "mPark00" },
	{ name = "Herb Town", field = 251000000, portal = "mPark00" },
	{ name = "Ariant", field = 260000000, portal = "mPark00" },
	{ name = "Magatia", field = 261000000, portal = "mPark00" },
	{ name = "Edelstein", field = 310000000, portal = "mPark00" },
	{ name = "Pantheon", field = 400000000 },
	{ name = "Singapore", field = 540000000, portal = "mPark00" },
	{ name = "Boat Quay Town", field = 541000000, portal = "mPark00" },
	{ name = "Trend Zone Metropolis", field = 550000000, portal = "mPark00" },
	{ name = "Kampung Village", field = 551000000, portal = "mPark00" },
	{ name = "New Leaf City", field = 600000000, portal = "mPark00" },
	{ name = "Mushroom Shrine", field = 800000000, portal = "mPark00" },
	{ name = "Showa Town", field = 801000000, portal = "mPark00" },
	{ name = "Momijigaoka", field = 807000000 },
	{ name = "San Commerci", field = 865000000 },
}

local function leaveLobby()
	local choices: { string } = {}
	for _, town in kTowns do
		table.insert(choices, town.name)
	end
	local town = kTowns[npc:askMenu("Where would you like to go?#b", choices) + 1]
	if town == nil then
		return
	end
	user:warp(town.field, town.portal)
end

if user.fieldId == monsterPark.field.lobby then
	leaveLobby()
	return
end
if npc:askYesNo("Would you like to take the shuttle to #bMonster Park#k?") then
	user:warp(monsterPark.field.lobby)
end
