--!strict
-- Schiller (2159008): in 931000020 he blocks the road as the tutor00 portals, elsewhere a line
local resistance = require("lib/resistance")

if user.fieldId == resistance.field.roadOut then
	resistance.schillerCatches(npc, user)
	return
end
npc:sayOk("I say, I do hope no test subject is thinking of running away. Oh no, that would be very bad.")
