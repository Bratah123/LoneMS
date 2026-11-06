--!strict
-- Cold Forest 2 (140090200) west00: to Cold Forest 3 once The Missing Weapon (21011) is done
local aran = require("lib/aran")

if aran.isCompleted(user, aran.quest.missingWeapon) then
	user:warp(aran.field.coldForest3, "east00")
end
user:message("You must complete the quest before proceeding to the next map.", "notice")
