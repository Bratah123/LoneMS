--!strict
-- Burke (9270084): Power Up (53253) and the 4th job, opened by the newpirate_core portal on the Steep Hill (240010300)
local jett = require("lib/jett")

local powerUp = user:quest(jett.quest.powerUp)
if powerUp.state == jett.kStarted then
	jett.finishPowerUp(npc, user, powerUp)
	return
end
if user.fieldId == jett.field.rendezvousCave then
	npc:sayOk("Hand over the device and get out of here, before I change my mind.")
	return
end
if user.fieldId == jett.field.barrierCave then
	npc:sayOk("Go! This barrier won't hold forever.")
	return
end
npc:sayOk("...")
