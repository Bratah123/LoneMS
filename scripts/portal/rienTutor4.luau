--!strict
-- Cold Forest 4 (140090400) west00: to Cold Forest 5 once A Gift for the Hero (21013) is done
local aran = require("lib/aran")

if aran.isCompleted(user, aran.quest.giftForTheHero) then
	user:warp(aran.field.coldForest5, "east00")
end
user:message("You must complete the quest before proceeding to the next map.", "notice")
