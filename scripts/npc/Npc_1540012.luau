--!strict
-- Star Planet Limousine (1540012 / 1540013): a free ride between the Star Planet areas
local starPlanet = require("lib/star_planet")

local stops = {}
local names = {}
for _, stop in starPlanet.limousineStops do
	if stop.field ~= user.fieldId then
		table.insert(stops, stop)
		table.insert(names, stop.name)
	end
end
table.insert(names, "Nowhere, thanks.")

local choice = npc:askMenu("Where would you like to go? The ride is free.", names)
local stop = stops[choice + 1]
if stop ~= nil then
	user:warp(stop.field, stop.portal)
end
