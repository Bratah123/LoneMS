--!strict
-- Cold Forest 1 (140090100) west00: to Cold Forest 2 once The Return of the Hero (21010) is done
local aran = require("lib/aran")

if aran.isCompleted(user, aran.quest.returnOfTheHero) then
	user:warp(aran.field.coldForest2, "east00")
end
user:message("You must complete the quest before proceeding to the next map.", "notice")
