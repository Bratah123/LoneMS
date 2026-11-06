--!strict
-- Mirror Cave (140030000), every entry: points at the mirror while a vision test is open
local aran = require("lib/aran")

local blacksmith = aran.isStarted(user, aran.quest.mirrorOfDesire) and not aran.isCompleted(user, aran.quest.ultimateWeapon)
local cliff = aran.isStarted(user, aran.quest.makingRedJade) and not user:hasItem(aran.item.redJade)
if blacksmith or cliff then
	user:message("Stand at the portal in front of the mirror and press Up. The Mirror of Desire will show you what you truly desire.")
end
