--!strict
-- Gelimer (2159012) in the Suspicious Laboratory (931000011): replays the scene a closed dialog cut short
local resistance = require("lib/resistance")

if user.fieldId == resistance.field.laboratoryTalk then
	resistance.labTalk(user)
	return
end
npc:sayOk("Teeheehee... Every test subject is precious. Precious indeed. Now, where did that noise come from?")
