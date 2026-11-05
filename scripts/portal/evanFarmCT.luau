--!strict
-- Farm Center (100030300), portal west00: the Large Forest Trail once Strange Farm (22010) is started
local evan = require("lib/evan")

if user:questState(evan.quest.strangeFarm) ~= evan.kNotStarted then
	user:warp(evan.field.largeForestTrail, "east00")
end
user:message("You are not allowed to leave the farm yet.")
