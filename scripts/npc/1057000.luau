--!strict
-- Shiba (1057000), Beginner Training Ground Entrance (103050910) and The Secret Garden Basement (103050300)
local dualBlade = require("lib/dual_blade")

if user.fieldId == dualBlade.field.trainingGroundEntrance
	and user:questState(dualBlade.quest.basicTraining3) == dualBlade.kCompleted
	and user:questState(dualBlade.quest.calmAndCollected) == dualBlade.kNotStarted
then
	npc:sayNext("Still here? Ryden wanted a word with you. RYDEN!")
	dualBlade.offerCalmAndCollected(npc:speaker(dualBlade.npc.ryden), user)
	return
end
npc:sayOk("I have pride and respect. That is especially important for people like us.")
