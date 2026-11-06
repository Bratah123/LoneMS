--!strict
-- Cold Forest 3 (140090300) west00: to Cold Forest 4 once Abilities Lost (21012) is done
local aran = require("lib/aran")

if aran.isCompleted(user, aran.quest.abilitiesLost) then
	user:warp(aran.field.coldForest4, "east00")
end
user:message("You must complete the quest before proceeding to the next map.", "notice")
