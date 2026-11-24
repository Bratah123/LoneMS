--!strict
-- Glacial Water (2022007), Ice Cliff (921120700): fill Empty Bottle (4032649) into Ancient Glacial Water (2022698)
local shammos = require("lib/shammos")

local spot = shammos.potionSpot
if math.abs(user.x - spot.x) > spot.reachX or math.abs(user.y - spot.y) > spot.reachY then
	npc:sayOk("You are too far away from the spring. Climb to the top of the Ice Cliff first.")
	return
end

local bottle = shammos.item.emptyBottle
local water = shammos.item.glacialWater
if user:itemCount(bottle) < 1 then
	npc:sayOk(`You need an #t{bottle}# from Shammos at the Ice Ravine Entrance to collect #t{water}#.`)
	return
end

if not user:exchange({ [bottle] = -1, [water] = 1 }) then
	npc:sayOk("Make some room in your Use inventory first.")
	return
end

if npc:askYesNo(`You filled the bottle with #t{water}#! Would you like to return to the Ice Ravine Entrance?`) then
	user:warp(shammos.field.lobby, "out00")
end
