--!strict
-- Hideout copy (910350230), The Truth Cannot Be Hidden (2639): Ryden confronts the Dark Lord
local dualBlade = require("lib/dual_blade")

if not dualBlade.isStarted(user, dualBlade.quest.truthCannotBeHidden) then
	return
end
if user:quest(dualBlade.quest.confrontation).record == dualBlade.confrontationDone then
	return
end
user:openNpc(dualBlade.npc.ryden)
