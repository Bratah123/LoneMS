--!strict
-- Front Yard (100030102), portal east00: the Back Yard, only while Chasing away the Foxes (22008) is started
local evan = require("lib/evan")

if evan.isStarted(user, evan.quest.chasingAwayTheFoxes) then
	user:warp(evan.field.backYard, "west00")
end
user:message("You cannot go to the Back Yard without a reason")
