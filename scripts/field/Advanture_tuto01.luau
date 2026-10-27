--!strict
-- Strange Space: Ray of Light (4000001)
local island = require("lib/maple_island")

if island.finish(user, island.quest.birth) then
	island.begin(user, island.quest.headIntoLight)
end
