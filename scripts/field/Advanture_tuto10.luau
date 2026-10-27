--!strict
-- Maple Road: Above the Maple Tree (4000010)
local island = require("lib/maple_island")

if island.finish(user, island.quest.headIntoLight) then
	island.begin(user, island.quest.mapleTree)
end
